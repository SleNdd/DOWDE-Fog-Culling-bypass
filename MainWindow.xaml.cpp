#include "pch.h"
#include "MainWindow.xaml.h"
#include "resource.h"
#include "MainWindow.g.cpp"
#include <commctrl.h>
#pragma comment(lib, "Comctl32.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Input;
using namespace Microsoft::UI::Xaml::Media;
using namespace Windows::System;

namespace backend = ::DOWDEMaphack;

namespace
{
    constexpr int HotkeyId = 1;

    UINT CurrentModifierKeys()
    {
        UINT modifiers = 0;
        if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) modifiers |= MOD_CONTROL;
        if ((GetKeyState(VK_MENU) & 0x8000) != 0) modifiers |= MOD_ALT;
        if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) modifiers |= MOD_SHIFT;
        if ((GetKeyState(VK_LWIN) & 0x8000) != 0 || (GetKeyState(VK_RWIN) & 0x8000) != 0) modifiers |= MOD_WIN;
        return modifiers;
    }

    bool IsModifierKey(UINT vk)
    {
        return vk == VK_CONTROL ||
            vk == VK_LCONTROL ||
            vk == VK_RCONTROL ||
            vk == VK_MENU ||
            vk == VK_LMENU ||
            vk == VK_RMENU ||
            vk == VK_SHIFT ||
            vk == VK_LSHIFT ||
            vk == VK_RSHIFT ||
            vk == VK_LWIN ||
            vk == VK_RWIN;
    }

    InfoBarSeverity SeverityForResult(backend::PatcherResult const& result)
    {
        if (!result.success)
        {
            return InfoBarSeverity::Error;
        }
        return result.state == backend::PatchState::On ? InfoBarSeverity::Success : InfoBarSeverity::Informational;
    }
}

namespace winrt::DOWDEMaphack::implementation
{
    MainWindow::MainWindow()
    {
        InitializeComponent();
        ApplySystemBackdrop();
        InitializeNativeWindow();
        LoadConfiguration();
        RegisterConfiguredHotkey();
        UpdateHotkeyDisplay();
        UpdateAddressDisplay();
        SetToggleSilently(false);
        m_tray.Add(m_hwnd, TrayMessage);
    }

    MainWindow::~MainWindow()
    {
        m_hotkey.Unregister();
        m_tray.Remove();
        if (m_hwnd != nullptr)
        {
            RemoveWindowSubclass(m_hwnd, SubclassProc, 1);
            RemovePropW(m_hwnd, L"DOWDEMaphack_MainWindow");
        }
    }

    void MainWindow::ApplySystemBackdrop()
    {
        try
        {
            SystemBackdrop(MicaBackdrop());
        }
        catch (...)
        {
            try
            {
                SystemBackdrop(DesktopAcrylicBackdrop());
            }
            catch (...)
            {
            }
        }
    }

    void MainWindow::InitializeNativeWindow()
    {
        auto nativeWindow = this->try_as<IWindowNative>();
        if (nativeWindow)
        {
            check_hresult(nativeWindow->get_WindowHandle(&m_hwnd));
        }

        if (m_hwnd != nullptr)
        {
            // Store pointer safely without overwriting GWLP_USERDATA used by XAML
            SetPropW(m_hwnd, L"DOWDEMaphack_MainWindow", this);
            SetWindowSubclass(m_hwnd, SubclassProc, /*uIdSubclass*/ 1, reinterpret_cast<DWORD_PTR>(this));
            SetWindowTextW(m_hwnd, L"DOW Definitive Edition Patcher");
        }
    }

    void MainWindow::LoadConfiguration()
    {
        m_config = m_configStore.Load();
        m_cachedAddress.absolute = static_cast<std::uintptr_t>(m_config.absoluteAddress);
        m_cachedAddress.moduleRva = static_cast<std::uintptr_t>(m_config.moduleRva);
    }

    void MainWindow::SaveConfiguration()
    {
        m_configStore.Save(m_config);
    }

    void MainWindow::RegisterConfiguredHotkey()
    {
        if (m_hwnd == nullptr)
        {
            return;
        }

        if (!m_hotkey.Register(m_hwnd, HotkeyId, m_config.hotkey.vk, m_config.hotkey.modifiers))
        {
            SetStatus(L"Hotkey unavailable", L"Could not register the configured global hotkey.", InfoBarSeverity::Warning);
        }
    }

    void MainWindow::UpdateHotkeyDisplay()
    {
        HotkeyButton().Content(box_value(hstring(backend::HotkeyToString(m_config.hotkey.vk, m_config.hotkey.modifiers))));
    }

    void MainWindow::UpdateAddressDisplay()
    {
        AddressBox().Text(hstring(backend::FormatHexAddress(m_config.absoluteAddress)));
    }

    void MainWindow::SetToggleSilently(bool isOn)
    {
        m_updatingToggle = true;
        BypassToggle().IsOn(isOn);
        PatchStateText().Text(isOn ? L"ON" : L"OFF");
        m_updatingToggle = false;
    }

    void MainWindow::SetBusy(bool busy)
    {
        m_busy = busy;
        RescanButton().IsEnabled(!busy);
        SaveAddressButton().IsEnabled(!busy);
        HotkeyButton().IsEnabled(!busy);
    }

    void MainWindow::SetStatus(hstring const& title, hstring const& message, InfoBarSeverity severity)
    {
        StatusBar().Title(title);
        StatusBar().Message(message);
        StatusBar().Severity(severity);
        StatusBar().IsOpen(true);
    }

    void MainWindow::SaveResolvedAddress(backend::PatchAddress const& address)
    {
        m_cachedAddress = address;
        m_config.absoluteAddress = static_cast<std::uint64_t>(address.absolute);
        m_config.moduleRva = static_cast<std::uint64_t>(address.moduleRva);
        SaveConfiguration();
        UpdateAddressDisplay();
    }

    void MainWindow::BypassToggle_Toggled(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_updatingToggle)
        {
            return;
        }

        ToggleBypass(BypassToggle().IsOn());
    }

    void MainWindow::Rescan_Click(IInspectable const&, RoutedEventArgs const&)
    {
        RunRescanAsync();
    }

    fire_and_forget MainWindow::RunRescanAsync()
    {
        auto lifetime = get_strong();
        SetBusy(true);
        SetStatus(L"Scanning", L"Searching W40k.exe for the original or patched AOB signature.", InfoBarSeverity::Informational);

        co_await resume_background();
        backend::PatcherResult result = m_patcher.Scan();

        DispatcherQueue().TryEnqueue([this, lifetime, result]()
        {
            SetBusy(false);
            if (!result.success)
            {
                SetStatus(L"Rescan failed", hstring(result.message), InfoBarSeverity::Error);
                return;
            }

            SaveResolvedAddress(result.address);
            SetToggleSilently(result.state == backend::PatchState::On);
            SetStatus(L"Address cached", hstring(result.message), SeverityForResult(result));
        });
    }

    void MainWindow::SaveAddress_Click(IInspectable const&, RoutedEventArgs const&)
    {
        std::uint64_t absolute = 0;
        if (!backend::TryParseHexAddress(std::wstring(AddressBox().Text().c_str()), absolute))
        {
            SetStatus(L"Invalid address", L"Enter a 64-bit hex address such as 0x00007FF600001234.", InfoBarSeverity::Error);
            return;
        }

        backend::PatchAddress manual;
        manual.absolute = static_cast<std::uintptr_t>(absolute);

        auto validation = m_patcher.ResolveCachedAddress(manual);
        if (validation.success)
        {
            SaveResolvedAddress(validation.address);
            SetToggleSilently(validation.state == backend::PatchState::On);
            SetStatus(L"Address saved", L"Manual address validated and written to config.", InfoBarSeverity::Success);
            return;
        }

        if (validation.message.find(L"not found") != std::wstring::npos)
        {
            m_cachedAddress = manual;
            m_config.absoluteAddress = absolute;
            m_config.moduleRva = 0;
            SaveConfiguration();
            UpdateAddressDisplay();
            SetStatus(L"Address saved", L"Game is not running, so the manual address was saved without validation.", InfoBarSeverity::Warning);
            return;
        }

        SetStatus(L"Address rejected", hstring(validation.message), InfoBarSeverity::Error);
    }

    void MainWindow::HotkeyButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        HotkeyButton().Focus(FocusState::Keyboard);
        SetStatus(L"Hotkey capture", L"Press the key combination to use as the global toggle hotkey.", InfoBarSeverity::Informational);
    }

    void MainWindow::HotkeyButton_KeyDown(IInspectable const&, KeyRoutedEventArgs const& args)
    {
        UINT vk = static_cast<UINT>(args.Key());
        if (IsModifierKey(vk))
        {
            args.Handled(true);
            return;
        }

        UINT modifiers = CurrentModifierKeys();
        if (!m_hotkey.Register(m_hwnd, HotkeyId, vk, modifiers))
        {
            SetStatus(L"Hotkey unavailable", L"Windows rejected this global hotkey. Pick another combination.", InfoBarSeverity::Error);
            args.Handled(true);
            return;
        }

        m_config.hotkey.vk = vk;
        m_config.hotkey.modifiers = modifiers;
        SaveConfiguration();
        UpdateHotkeyDisplay();
        SetStatus(L"Hotkey saved", hstring(backend::HotkeyToString(vk, modifiers)), InfoBarSeverity::Success);
        args.Handled(true);
    }

    void MainWindow::ToggleBypass(bool enable)
    {
        auto result = m_patcher.SetBypass(m_cachedAddress, enable);
        if (!result.success)
        {
            SetToggleSilently(!enable);
            SetStatus(L"Toggle failed", hstring(result.message), InfoBarSeverity::Error);
            return;
        }

        SaveResolvedAddress(result.address);
        SetToggleSilently(result.state == backend::PatchState::On);
        SetStatus(L"Patch updated", hstring(result.message), SeverityForResult(result));
    }

    void MainWindow::ToggleFromHotkey()
    {
        ToggleBypass(!BypassToggle().IsOn());
    }

    void MainWindow::RestoreFromTray()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_SHOWNORMAL);
            SetForegroundWindow(m_hwnd);
            Activate();
        }
    }

    void MainWindow::HideToTray()
    {
        if (m_hwnd != nullptr)
        {
            ShowWindow(m_hwnd, SW_HIDE);
            SetStatus(L"Minimized to tray", L"The global hotkey and tray menu remain active.", InfoBarSeverity::Informational);
        }
    }

    void MainWindow::ExitApplication()
    {
        m_exitRequested = true;
        m_hotkey.Unregister();
        m_tray.Remove();
        Close();
        Application::Current().Exit();
    }

    void MainWindow::HandleTrayCommand(UINT command)
    {
        switch (command)
        {
        case ID_TRAY_RESTORE:
            RestoreFromTray();
            break;
        case ID_TRAY_TOGGLE:
            ToggleFromHotkey();
            break;
        case ID_TRAY_EXIT:
            ExitApplication();
            break;
        default:
            break;
        }
    }

    LRESULT CALLBACK MainWindow::SubclassProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR /*uIdSubclass*/, DWORD_PTR dwRefData)
    {
        auto self = reinterpret_cast<MainWindow*>(dwRefData ? reinterpret_cast<void*>(dwRefData) : GetPropW(hwnd, L"DOWDEMaphack_MainWindow"));
        if (self != nullptr)
        {
            if (message == WM_CLOSE && !self->m_exitRequested)
            {
                self->HideToTray();
                return 0;
            }

            if (message == WM_HOTKEY && static_cast<int>(wparam) == HotkeyId)
            {
                self->ToggleFromHotkey();
                return 0;
            }

            if (message == TrayMessage)
            {
                switch (LOWORD(lparam))
                {
                case NIN_SELECT:
                case WM_LBUTTONUP:
                    self->RestoreFromTray();
                    return 0;
                case WM_CONTEXTMENU:
                case WM_RBUTTONUP:
                    self->HandleTrayCommand(self->m_tray.ShowContextMenu(hwnd, self->BypassToggle().IsOn()));
                    return 0;
                default:
                    break;
                }
            }
        }

        return DefSubclassProc(hwnd, message, wparam, lparam);
    }
}

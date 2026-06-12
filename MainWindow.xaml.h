#pragma once

#include "MainWindow.g.h"
#include "ConfigStore.h"
#include "HotkeyManager.h"
#include "MemoryPatcher.h"
#include "TrayIcon.h"

namespace winrt::DOWDEMaphack::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();
        ~MainWindow();

        void BypassToggle_Toggled(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void Rescan_Click(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void SaveAddress_Click(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void HotkeyButton_Click(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void HotkeyButton_KeyDown(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);

    private:
        static constexpr UINT TrayMessage = WM_APP + 42;

        static LRESULT CALLBACK SubclassProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

        void InitializeNativeWindow();
        void ApplySystemBackdrop();
        void LoadConfiguration();
        void SaveConfiguration();
        void RegisterConfiguredHotkey();
        void UpdateHotkeyDisplay();
        void UpdateAddressDisplay();
        void SetToggleSilently(bool isOn);
        void SetBusy(bool busy);
        void SetStatus(
            winrt::hstring const& title,
            winrt::hstring const& message,
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        void RestoreFromTray();
        void HideToTray();
        void ExitApplication();
        void HandleTrayCommand(UINT command);
        void ToggleFromHotkey();
        void ToggleBypass(bool enable);
        void SaveResolvedAddress(::DOWDEMaphack::PatchAddress const& address);
        winrt::fire_and_forget RunRescanAsync();

        HWND m_hwnd{ nullptr };
        bool m_exitRequested{ false };
        bool m_updatingToggle{ false };
        bool m_busy{ false };

        ::DOWDEMaphack::ConfigStore m_configStore;
        ::DOWDEMaphack::AppConfig m_config;
        ::DOWDEMaphack::MemoryPatcher m_patcher;
        ::DOWDEMaphack::HotkeyManager m_hotkey;
        ::DOWDEMaphack::TrayIcon m_tray;
        ::DOWDEMaphack::PatchAddress m_cachedAddress;
    };
}

namespace winrt::DOWDEMaphack::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}

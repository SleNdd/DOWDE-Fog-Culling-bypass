#include "pch.h"
#include "HotkeyManager.h"

namespace
{
    bool IsFunctionKey(UINT vk)
    {
        return vk >= VK_F1 && vk <= VK_F24;
    }
}

namespace DOWDEMaphack
{
    HotkeyManager::~HotkeyManager()
    {
        Unregister();
    }

    bool HotkeyManager::Register(HWND hwnd, int id, UINT vk, UINT modifiers)
    {
        Unregister();
        if (!RegisterHotKey(hwnd, id, modifiers, vk))
        {
            return false;
        }

        m_hwnd = hwnd;
        m_id = id;
        m_vk = vk;
        m_modifiers = modifiers;
        return true;
    }

    void HotkeyManager::Unregister()
    {
        if (m_hwnd != nullptr && m_id != 0)
        {
            UnregisterHotKey(m_hwnd, m_id);
        }
        m_hwnd = nullptr;
        m_id = 0;
    }

    std::wstring HotkeyToString(UINT vk, UINT modifiers)
    {
        std::wstring result;
        auto append = [&](std::wstring_view text)
        {
            if (!result.empty())
            {
                result += L" + ";
            }
            result += text;
        };

        if ((modifiers & MOD_CONTROL) != 0) append(L"Ctrl");
        if ((modifiers & MOD_ALT) != 0) append(L"Alt");
        if ((modifiers & MOD_SHIFT) != 0) append(L"Shift");
        if ((modifiers & MOD_WIN) != 0) append(L"Win");

        if (IsFunctionKey(vk))
        {
            append(L"F" + std::to_wstring(vk - VK_F1 + 1));
        }
        else
        {
            wchar_t name[64]{};
            UINT scanCode = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16;
            if (GetKeyNameTextW(static_cast<LONG>(scanCode), name, static_cast<int>(std::size(name))) > 0)
            {
                append(name);
            }
            else
            {
                std::wstringstream stream;
                stream << L"VK 0x" << std::uppercase << std::hex << vk;
                append(stream.str());
            }
        }

        return result.empty() ? L"F9" : result;
    }
}

#pragma once

#include "pch.h"

namespace DOWDEMaphack
{
    class HotkeyManager final
    {
    public:
        ~HotkeyManager();

        [[nodiscard]] bool Register(HWND hwnd, int id, UINT vk, UINT modifiers);
        void Unregister();
        [[nodiscard]] UINT Vk() const noexcept { return m_vk; }
        [[nodiscard]] UINT Modifiers() const noexcept { return m_modifiers; }

    private:
        HWND m_hwnd{ nullptr };
        int m_id{ 0 };
        UINT m_vk{ VK_F9 };
        UINT m_modifiers{ 0 };
    };

    [[nodiscard]] std::wstring HotkeyToString(UINT vk, UINT modifiers);
}

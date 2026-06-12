#pragma once

#include "pch.h"

namespace DOWDEMaphack
{
    struct HotkeyConfig
    {
        UINT vk{ VK_F9 };
        UINT modifiers{ 0 };
    };

    struct AppConfig
    {
        std::uint64_t absoluteAddress{ 0 };
        std::uint64_t moduleRva{ 0 };
        std::wstring moduleName{ L"W40k.exe" };
        std::wstring signatureVersion{ L"fog-culling-v1" };
        HotkeyConfig hotkey;
    };

    class ConfigStore final
    {
    public:
        [[nodiscard]] AppConfig Load() const;
        bool Save(AppConfig const& config) const;
        [[nodiscard]] std::filesystem::path ConfigPath() const;

    private:
        [[nodiscard]] std::filesystem::path ConfigDirectory() const;
    };

    [[nodiscard]] std::wstring FormatHexAddress(std::uint64_t value);
    [[nodiscard]] bool TryParseHexAddress(std::wstring const& text, std::uint64_t& value);
}

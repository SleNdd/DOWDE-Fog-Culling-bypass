#include "pch.h"
#include "ConfigStore.h"

namespace
{
    std::string Narrow(std::wstring const& value)
    {
        if (value.empty())
        {
            return {};
        }

        int needed = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string result(static_cast<std::size_t>(needed - 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, result.data(), needed, nullptr, nullptr);
        return result;
    }

    std::wstring Widen(std::string const& value)
    {
        if (value.empty())
        {
            return {};
        }

        int needed = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
        std::wstring result(static_cast<std::size_t>(needed - 1), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, result.data(), needed);
        return result;
    }

    std::optional<std::string> ExtractString(std::string const& json, char const* key)
    {
        std::regex pattern(std::string("\"") + key + R"re("\s*:\s*"([^"]*)")re");
        std::smatch match;
        if (std::regex_search(json, match, pattern))
        {
            return match[1].str();
        }
        return std::nullopt;
    }

    std::optional<UINT> ExtractUint(std::string const& json, char const* key)
    {
        std::regex pattern(std::string("\"") + key + R"re("\s*:\s*(\d+))re");
        std::smatch match;
        if (!std::regex_search(json, match, pattern))
        {
            return std::nullopt;
        }

        UINT value = 0;
        auto text = match[1].str();
        auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc())
        {
            return std::nullopt;
        }

        return value;
    }

    std::optional<std::uint64_t> ExtractHexAddress(std::string const& json, char const* key)
    {
        auto raw = ExtractString(json, key);
        if (!raw)
        {
            return std::nullopt;
        }

        std::uint64_t value = 0;
        if (!DOWDEMaphack::TryParseHexAddress(Widen(*raw), value))
        {
            return std::nullopt;
        }

        return value;
    }
}

namespace DOWDEMaphack
{
    std::wstring FormatHexAddress(std::uint64_t value)
    {
        if (value == 0)
        {
            return {};
        }

        std::wstringstream stream;
        stream << L"0x" << std::uppercase << std::hex << std::setw(16) << std::setfill(L'0') << value;
        return stream.str();
    }

    bool TryParseHexAddress(std::wstring const& text, std::uint64_t& value)
    {
        std::wstring normalized;
        std::copy_if(text.begin(), text.end(), std::back_inserter(normalized), [](wchar_t ch)
        {
            return !std::iswspace(ch);
        });

        if (normalized.empty())
        {
            return false;
        }

        if (normalized.starts_with(L"0x") || normalized.starts_with(L"0X"))
        {
            normalized.erase(0, 2);
        }

        if (normalized.empty() || normalized.size() > 16)
        {
            return false;
        }

        std::string narrow = Narrow(normalized);
        auto [narrowPtr, narrowEc] = std::from_chars(narrow.data(), narrow.data() + narrow.size(), value, 16);
        return narrowEc == std::errc() && narrowPtr == narrow.data() + narrow.size();
    }

    std::filesystem::path ConfigStore::ConfigDirectory() const
    {
        PWSTR roamingPath = nullptr;
        winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &roamingPath));
        std::filesystem::path root{ roamingPath };
        CoTaskMemFree(roamingPath);
        return root / L"DOWDEPRIKOL";
    }

    std::filesystem::path ConfigStore::ConfigPath() const
    {
        return ConfigDirectory() / L"config.json";
    }

    AppConfig ConfigStore::Load() const
    {
        AppConfig config;
        auto path = ConfigPath();
        if (!std::filesystem::exists(path))
        {
            Save(config);
            return config;
        }

        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            return config;
        }

        std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (auto value = ExtractHexAddress(json, "absoluteAddress"))
        {
            config.absoluteAddress = *value;
        }
        if (auto value = ExtractHexAddress(json, "moduleRva"))
        {
            config.moduleRva = *value;
        }
        if (auto value = ExtractString(json, "moduleName"))
        {
            config.moduleName = Widen(*value);
        }
        if (auto value = ExtractString(json, "signatureVersion"))
        {
            config.signatureVersion = Widen(*value);
        }
        if (auto value = ExtractUint(json, "vk"))
        {
            config.hotkey.vk = *value;
        }
        if (auto value = ExtractUint(json, "modifiers"))
        {
            config.hotkey.modifiers = *value;
        }

        return config;
    }

    bool ConfigStore::Save(AppConfig const& config) const
    {
        auto directory = ConfigDirectory();
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec)
        {
            return false;
        }

        std::ofstream file(ConfigPath(), std::ios::binary | std::ios::trunc);
        if (!file)
        {
            return false;
        }

        file << "{\n"
            << "  \"absoluteAddress\": \"" << Narrow(FormatHexAddress(config.absoluteAddress)) << "\",\n"
            << "  \"moduleRva\": \"" << Narrow(FormatHexAddress(config.moduleRva)) << "\",\n"
            << "  \"moduleName\": \"" << Narrow(config.moduleName) << "\",\n"
            << "  \"signatureVersion\": \"" << Narrow(config.signatureVersion) << "\",\n"
            << "  \"hotkey\": {\n"
            << "    \"vk\": " << config.hotkey.vk << ",\n"
            << "    \"modifiers\": " << config.hotkey.modifiers << "\n"
            << "  }\n"
            << "}\n";

        return true;
    }
}

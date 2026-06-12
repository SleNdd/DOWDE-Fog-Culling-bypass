#pragma once

#include "pch.h"
#include "Win32Handle.h"

namespace DOWDEMaphack
{
    enum class PatchState
    {
        Unknown,
        Off,
        On
    };

    struct PatchAddress
    {
        std::uintptr_t absolute{ 0 };
        std::uintptr_t moduleRva{ 0 };
    };

    struct PatcherResult
    {
        bool success{ false };
        PatchState state{ PatchState::Unknown };
        PatchAddress address;
        std::wstring message;
    };

    class MemoryPatcher final
    {
    public:
        [[nodiscard]] PatcherResult Scan() const;
        [[nodiscard]] PatcherResult ResolveCachedAddress(PatchAddress address) const;
        [[nodiscard]] PatcherResult SetBypass(PatchAddress address, bool enable) const;

    private:
        struct ProcessContext
        {
            DWORD pid{ 0 };
            UniqueHandle process;
            std::uintptr_t moduleBase{ 0 };
            std::size_t moduleSize{ 0 };
        };

        [[nodiscard]] std::optional<DWORD> FindGamePid() const;
        [[nodiscard]] std::optional<ProcessContext> OpenGameProcess() const;
        [[nodiscard]] bool ReadBytes(HANDLE process, std::uintptr_t address, std::span<std::byte> buffer) const;
        [[nodiscard]] bool WritePatchBytes(HANDLE process, std::uintptr_t address, std::span<std::byte const> bytes) const;
        [[nodiscard]] PatchState ReadPatchState(HANDLE process, std::uintptr_t address) const;
        [[nodiscard]] PatcherResult MakeFailure(std::wstring message) const;
    };
}

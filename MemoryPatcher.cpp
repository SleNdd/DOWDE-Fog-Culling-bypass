#include "pch.h"
#include "MemoryPatcher.h"

namespace
{
    constexpr wchar_t GameWindowTitle[] = L"Warhammer 40,000: Dawn of War";
    constexpr wchar_t TargetModuleName[] = L"W40k.exe";

    constexpr std::array<std::byte, 9> OriginalSignature{
        std::byte{0x0F}, std::byte{0xB6}, std::byte{0x81}, std::byte{0x41}, std::byte{0x0C},
        std::byte{0x00}, std::byte{0x00}, std::byte{0xC3}, std::byte{0xCC}
    };

    constexpr std::array<std::byte, 9> PatchedSignature{
        std::byte{0x90}, std::byte{0x90}, std::byte{0x90}, std::byte{0x90}, std::byte{0x90},
        std::byte{0x90}, std::byte{0x90}, std::byte{0xC3}, std::byte{0xCC}
    };

    constexpr std::array<std::byte, 7> OriginalBytes{
        std::byte{0x0F}, std::byte{0xB6}, std::byte{0x81}, std::byte{0x41}, std::byte{0x0C},
        std::byte{0x00}, std::byte{0x00}
    };

    constexpr std::array<std::byte, 7> PatchBytes{
        std::byte{0x90}, std::byte{0x90}, std::byte{0x90}, std::byte{0x90}, std::byte{0x90},
        std::byte{0x90}, std::byte{0x90}
    };

    bool EqualsInsensitive(wchar_t const* left, wchar_t const* right)
    {
        return _wcsicmp(left, right) == 0;
    }

    bool IsReadableProtect(DWORD protect)
    {
        if ((protect & PAGE_GUARD) != 0 || (protect & PAGE_NOACCESS) != 0)
        {
            return false;
        }

        DWORD baseProtect = protect & 0xff;
        return baseProtect == PAGE_READONLY ||
            baseProtect == PAGE_READWRITE ||
            baseProtect == PAGE_WRITECOPY ||
            baseProtect == PAGE_EXECUTE_READ ||
            baseProtect == PAGE_EXECUTE_READWRITE ||
            baseProtect == PAGE_EXECUTE_WRITECOPY;
    }

    bool MatchesAt(std::vector<std::byte> const& data, std::size_t offset, std::span<std::byte const> signature)
    {
        if (offset + signature.size() > data.size())
        {
            return false;
        }

        return std::equal(signature.begin(), signature.end(), data.begin() + static_cast<std::ptrdiff_t>(offset));
    }

    std::wstring LastErrorMessage(wchar_t const* prefix)
    {
        DWORD error = GetLastError();
        std::wstringstream stream;
        stream << prefix << L" (Win32 error " << error << L")";
        return stream.str();
    }
}

namespace DOWDEMaphack
{
    PatcherResult MemoryPatcher::MakeFailure(std::wstring message) const
    {
        PatcherResult result;
        result.message = std::move(message);
        return result;
    }

    std::optional<DWORD> MemoryPatcher::FindGamePid() const
    {
        if (HWND hwnd = FindWindowW(nullptr, GameWindowTitle))
        {
            DWORD pid = 0;
            GetWindowThreadProcessId(hwnd, &pid);
            if (pid != 0)
            {
                return pid;
            }
        }

        UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        if (!snapshot)
        {
            return std::nullopt;
        }

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        if (!Process32FirstW(snapshot.get(), &entry))
        {
            return std::nullopt;
        }

        do
        {
            if (EqualsInsensitive(entry.szExeFile, TargetModuleName))
            {
                return entry.th32ProcessID;
            }
        }
        while (Process32NextW(snapshot.get(), &entry));

        return std::nullopt;
    }

    std::optional<MemoryPatcher::ProcessContext> MemoryPatcher::OpenGameProcess() const
    {
        auto pid = FindGamePid();
        if (!pid)
        {
            return std::nullopt;
        }

        UniqueHandle process(OpenProcess(
            PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE,
            FALSE,
            *pid));
        if (!process)
        {
            return std::nullopt;
        }

        UniqueHandle modules(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, *pid));
        if (!modules)
        {
            return std::nullopt;
        }

        MODULEENTRY32W module{};
        module.dwSize = sizeof(module);
        if (!Module32FirstW(modules.get(), &module))
        {
            return std::nullopt;
        }

        do
        {
            if (EqualsInsensitive(module.szModule, TargetModuleName))
            {
                ProcessContext context;
                context.pid = *pid;
                context.process = std::move(process);
                context.moduleBase = reinterpret_cast<std::uintptr_t>(module.modBaseAddr);
                context.moduleSize = static_cast<std::size_t>(module.modBaseSize);
                return context;
            }
        }
        while (Module32NextW(modules.get(), &module));

        return std::nullopt;
    }

    bool MemoryPatcher::ReadBytes(HANDLE process, std::uintptr_t address, std::span<std::byte> buffer) const
    {
        SIZE_T bytesRead = 0;
        return ReadProcessMemory(
            process,
            reinterpret_cast<LPCVOID>(address),
            buffer.data(),
            buffer.size(),
            &bytesRead) && bytesRead == buffer.size();
    }

    bool MemoryPatcher::WritePatchBytes(HANDLE process, std::uintptr_t address, std::span<std::byte const> bytes) const
    {
        DWORD oldProtect = 0;
        if (!VirtualProtectEx(process, reinterpret_cast<LPVOID>(address), bytes.size(), PAGE_EXECUTE_READWRITE, &oldProtect))
        {
            return false;
        }

        SIZE_T bytesWritten = 0;
        bool written = WriteProcessMemory(
            process,
            reinterpret_cast<LPVOID>(address),
            bytes.data(),
            bytes.size(),
            &bytesWritten) && bytesWritten == bytes.size();

        FlushInstructionCache(process, reinterpret_cast<LPCVOID>(address), bytes.size());

        DWORD ignored = 0;
        VirtualProtectEx(process, reinterpret_cast<LPVOID>(address), bytes.size(), oldProtect, &ignored);

        return written;
    }

    PatchState MemoryPatcher::ReadPatchState(HANDLE process, std::uintptr_t address) const
    {
        std::array<std::byte, OriginalSignature.size()> bytes{};
        if (!ReadBytes(process, address, bytes))
        {
            return PatchState::Unknown;
        }

        if (std::equal(OriginalSignature.begin(), OriginalSignature.end(), bytes.begin()))
        {
            return PatchState::Off;
        }
        if (std::equal(PatchedSignature.begin(), PatchedSignature.end(), bytes.begin()))
        {
            return PatchState::On;
        }
        return PatchState::Unknown;
    }

    PatcherResult MemoryPatcher::ResolveCachedAddress(PatchAddress address) const
    {
        auto context = OpenGameProcess();
        if (!context)
        {
            return MakeFailure(L"Game process or W40k.exe module was not found.");
        }

        if (address.moduleRva != 0)
        {
            address.absolute = context->moduleBase + address.moduleRva;
        }
        else if (address.absolute >= context->moduleBase)
        {
            address.moduleRva = address.absolute - context->moduleBase;
        }

        if (address.absolute == 0)
        {
            return MakeFailure(L"No cached address is available. Press Rescan.");
        }

        PatchState state = ReadPatchState(context->process.get(), address.absolute);
        if (state == PatchState::Unknown)
        {
            return MakeFailure(L"Cached address does not contain expected original or patched bytes. Press Rescan.");
        }

        return { true, state, address, L"Cached address validated." };
    }

    PatcherResult MemoryPatcher::SetBypass(PatchAddress address, bool enable) const
    {
        auto resolved = ResolveCachedAddress(address);
        if (!resolved.success)
        {
            return resolved;
        }

        PatchState current = resolved.state;
        if ((enable && current == PatchState::On) || (!enable && current == PatchState::Off))
        {
            resolved.message = enable ? L"Bypass is already enabled." : L"Bypass is already disabled.";
            return resolved;
        }

        auto bytes = enable
            ? std::span<std::byte const>(PatchBytes.data(), PatchBytes.size())
            : std::span<std::byte const>(OriginalBytes.data(), OriginalBytes.size());

        auto context = OpenGameProcess();
        if (!context)
        {
            return MakeFailure(L"Game process or W40k.exe module was not found.");
        }

        if (resolved.address.moduleRva != 0)
        {
            resolved.address.absolute = context->moduleBase + resolved.address.moduleRva;
        }

        if (!WritePatchBytes(context->process.get(), resolved.address.absolute, bytes))
        {
            return MakeFailure(LastErrorMessage(L"WriteProcessMemory failed"));
        }

        PatchState newState = ReadPatchState(context->process.get(), resolved.address.absolute);
        if (newState == PatchState::Unknown)
        {
            return MakeFailure(L"Patch bytes were written, but validation failed. Press Rescan.");
        }

        return {
            true,
            newState,
            resolved.address,
            enable ? L"Fog Culling Bypass enabled." : L"Fog Culling Bypass disabled."
        };
    }

    PatcherResult MemoryPatcher::Scan() const
    {
        auto context = OpenGameProcess();
        if (!context)
        {
            return MakeFailure(L"Game process or W40k.exe module was not found.");
        }

        std::vector<PatcherResult> matches;
        std::uintptr_t moduleStart = context->moduleBase;
        std::uintptr_t moduleEnd = context->moduleBase + context->moduleSize;
        std::uintptr_t cursor = moduleStart;

        while (cursor < moduleEnd)
        {
            MEMORY_BASIC_INFORMATION info{};
            if (VirtualQueryEx(context->process.get(), reinterpret_cast<LPCVOID>(cursor), &info, sizeof(info)) == 0)
            {
                cursor += 0x1000;
                continue;
            }

            std::uintptr_t regionBase = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
            std::uintptr_t regionEnd = regionBase + info.RegionSize;
            std::uintptr_t scanStart = std::max(regionBase, moduleStart);
            std::uintptr_t scanEnd = std::min(regionEnd, moduleEnd);

            if (info.State == MEM_COMMIT && IsReadableProtect(info.Protect) && scanStart < scanEnd)
            {
                constexpr std::size_t ChunkSize = 1024 * 1024;
                constexpr std::size_t Overlap = OriginalSignature.size() - 1;
                std::uintptr_t chunkStart = scanStart;

                while (chunkStart < scanEnd)
                {
                    std::size_t readSize = static_cast<std::size_t>(std::min<std::uintptr_t>(ChunkSize, scanEnd - chunkStart));
                    std::vector<std::byte> buffer(readSize);
                    SIZE_T bytesRead = 0;
                    if (ReadProcessMemory(
                        context->process.get(),
                        reinterpret_cast<LPCVOID>(chunkStart),
                        buffer.data(),
                        buffer.size(),
                        &bytesRead) && bytesRead >= OriginalSignature.size())
                    {
                        buffer.resize(bytesRead);
                        for (std::size_t i = 0; i + OriginalSignature.size() <= buffer.size(); ++i)
                        {
                            PatchState state = PatchState::Unknown;
                            if (MatchesAt(buffer, i, OriginalSignature))
                            {
                                state = PatchState::Off;
                            }
                            else if (MatchesAt(buffer, i, PatchedSignature))
                            {
                                state = PatchState::On;
                            }

                            if (state != PatchState::Unknown)
                            {
                                PatchAddress address;
                                address.absolute = chunkStart + i;
                                address.moduleRva = address.absolute - context->moduleBase;
                                matches.push_back({ true, state, address, L"Signature found." });
                            }
                        }
                    }

                    if (scanEnd - chunkStart <= ChunkSize)
                    {
                        break;
                    }
                    chunkStart += ChunkSize - Overlap;
                }
            }

            cursor = regionEnd > cursor ? regionEnd : cursor + 0x1000;
        }

        if (matches.empty())
        {
            return MakeFailure(L"No original or patched AOB signature was found in W40k.exe.");
        }
        if (matches.size() > 1)
        {
            std::wstringstream stream;
            stream << L"Ambiguous signature scan: " << matches.size() << L" matches found. No address was saved.";
            return MakeFailure(stream.str());
        }

        matches.front().message = L"Signature found and cached.";
        return matches.front();
    }
}

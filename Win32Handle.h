#pragma once

#include "pch.h"

namespace DOWDEMaphack
{
    class UniqueHandle final
    {
    public:
        UniqueHandle() = default;
        explicit UniqueHandle(HANDLE handle) noexcept : m_handle(handle) {}
        ~UniqueHandle() { reset(); }

        UniqueHandle(UniqueHandle const&) = delete;
        UniqueHandle& operator=(UniqueHandle const&) = delete;

        UniqueHandle(UniqueHandle&& other) noexcept : m_handle(std::exchange(other.m_handle, nullptr)) {}

        UniqueHandle& operator=(UniqueHandle&& other) noexcept
        {
            if (this != &other)
            {
                reset(std::exchange(other.m_handle, nullptr));
            }
            return *this;
        }

        [[nodiscard]] HANDLE get() const noexcept { return m_handle; }
        [[nodiscard]] explicit operator bool() const noexcept { return m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE; }

        void reset(HANDLE handle = nullptr) noexcept
        {
            if (m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE)
            {
                CloseHandle(m_handle);
            }
            m_handle = handle;
        }

    private:
        HANDLE m_handle{ nullptr };
    };
}

#pragma once

#include "pch.h"

namespace DOWDEMaphack
{
    class TrayIcon final
    {
    public:
        ~TrayIcon();

        bool Add(HWND hwnd, UINT callbackMessage);
        void Remove();
        UINT ShowContextMenu(HWND hwnd, bool bypassEnabled) const;

    private:
        NOTIFYICONDATAW m_data{};
        bool m_added{ false };
    };
}

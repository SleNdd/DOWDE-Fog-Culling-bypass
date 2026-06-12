#include "pch.h"
#include "TrayIcon.h"
#include "resource.h"

namespace DOWDEMaphack
{
    TrayIcon::~TrayIcon()
    {
        Remove();
    }

    bool TrayIcon::Add(HWND hwnd, UINT callbackMessage)
    {
        Remove();

        m_data = {};
        m_data.cbSize = sizeof(m_data);
        m_data.hWnd = hwnd;
        m_data.uID = 1;
        m_data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        m_data.uCallbackMessage = callbackMessage;
        m_data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wcscpy_s(m_data.szTip, L"DOWDEMaphack");

        m_added = Shell_NotifyIconW(NIM_ADD, &m_data) == TRUE;
        if (m_added)
        {
            m_data.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &m_data);
        }

        return m_added;
    }

    void TrayIcon::Remove()
    {
        if (m_added)
        {
            Shell_NotifyIconW(NIM_DELETE, &m_data);
            m_added = false;
        }
    }

    UINT TrayIcon::ShowContextMenu(HWND hwnd, bool bypassEnabled) const
    {
        HMENU menu = CreatePopupMenu();
        if (menu == nullptr)
        {
            return 0;
        }

        AppendMenuW(menu, MF_STRING, ID_TRAY_RESTORE, L"Развернуть");
        AppendMenuW(menu, MF_STRING, ID_TRAY_TOGGLE, bypassEnabled ? L"Выключить Bypass" : L"Включить Bypass");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Выход");

        POINT cursor{};
        GetCursorPos(&cursor);
        SetForegroundWindow(hwnd);
        UINT command = TrackPopupMenu(
            menu,
            TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
            cursor.x,
            cursor.y,
            0,
            hwnd,
            nullptr);
        DestroyMenu(menu);
        PostMessageW(hwnd, WM_NULL, 0, 0);
        return command;
    }
}

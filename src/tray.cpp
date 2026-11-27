#include "tray.h"
#include "config.h"
#include "resource.h"
#include <shellapi.h>

#pragma comment(lib, "shell32.lib")

static void Fill(NOTIFYICONDATAW& nid, HWND hwnd) {
    nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_HD_TRAY;
    nid.hIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                                  GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem()),
                                  GetSystemMetricsForDpi(SM_CYSMICON, GetDpiForSystem()), 0);
    wcscpy_s(nid.szTip, g_cfg.paused ? L"Hotline Directory (paused)" : L"Hotline Directory");
}

bool TrayAdd(HWND hwnd) {
    NOTIFYICONDATAW nid;
    Fill(nid, hwnd);
    bool ok = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
    if (nid.hIcon) DestroyIcon(nid.hIcon);
    return ok;
}

void TrayUpdate(HWND hwnd) {
    NOTIFYICONDATAW nid;
    Fill(nid, hwnd);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
    if (nid.hIcon) DestroyIcon(nid.hIcon);
}

void TrayRemove(HWND hwnd) {
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

void TrayShowMenu(HWND hwnd) {
    POINT pt;
    GetCursorPos(&pt);
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, IDM_SETTINGS, L"Settings...");
    AppendMenuW(m, MF_STRING | (g_cfg.paused ? MF_CHECKED : 0), IDM_PAUSE, L"Pause");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_EXIT, L"Exit");
    SetForegroundWindow(hwnd);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);   // WM_COMMAND is posted to hwnd
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(m);
}

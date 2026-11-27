#include <windows.h>
#include <commctrl.h>
#include "config.h"
#include "hook.h"
#include "menu.h"
#include "navigate.h"
#include "settings.h"
#include "tray.h"
#include "resource.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comctl32.lib")

static UINT g_taskbarCreated = 0;
static bool g_menuOpen = false;

static void TogglePause(HWND hwnd) {
    g_cfg.paused = !g_cfg.paused;
    HookSetPaused(g_cfg.paused);
    SaveConfig();
    TrayUpdate(hwnd);
}

static LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_taskbarCreated && msg != 0) {
        TrayAdd(hwnd);
        return 0;
    }
    switch (msg) {
    case WM_HD_TRIGGER: {
        if (g_menuOpen) return 0;
        HWND target = (HWND)wp;
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        TargetKind kind = ClassifyWindow(target);
        if (kind == TARGET_NONE) return 0;
        g_menuOpen = true;
        std::wstring path = ShowFolderMenu(hwnd, pt);
        g_menuOpen = false;
        if (!path.empty()) NavigateTo(target, kind, path);
        return 0;
    }
    case WM_HD_TRAY:
        if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) TrayShowMenu(hwnd);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDM_SETTINGS: SettingsShow(); break;
        case IDM_PAUSE: TogglePause(hwnd); break;
        case IDM_EXIT: DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\HotlineDirectory_SingleInstance");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    LoadConfig();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"HotlineDirectoryMain";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Hotline Directory", WS_POPUP,
                                0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;

    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    TrayAdd(hwnd);
    HookSetTrigger(g_cfg.mods, g_cfg.button);
    HookSetPaused(g_cfg.paused);
    HookStart(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        HWND sw = SettingsWindow();
        if (sw && IsDialogMessageW(sw, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    HookStop();
    TrayRemove(hwnd);
    CoUninitialize();
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return 0;
}

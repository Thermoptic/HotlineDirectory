#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include "app.h"
#include "config.h"
#include "hook.h"
#include "menu.h"
#include "navigate.h"
#include "settings.h"
#include "theme.h"
#include "tray.h"
#include "resource.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

static HWND g_main = nullptr;
static UINT g_taskbarCreated = 0;
static bool g_menuOpen = false;

static const int HOTKEY_ID = 1;
static const UINT_PTR TIMER_RELOAD = 1;

// ---------------------------------------------------------------- startup shortcut

static std::wstring ExePath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, ARRAYSIZE(buf));
    return std::wstring(buf, n);
}

static void UpdateStartupShortcut(bool on) {
    PWSTR dir = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &dir)) || !dir) return;
    std::wstring lnk = std::wstring(dir) + L"\\Hotline Directory.lnk";
    CoTaskMemFree(dir);
    if (!on) {
        DeleteFileW(lnk.c_str());
        return;
    }
    std::wstring exe = ExePath();
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) || !link) return;
    IPersistFile* pf = nullptr;
    link->QueryInterface(IID_PPV_ARGS(&pf));
    if (pf) {
        // Keep an existing shortcut that already points here.
        if (GetFileAttributesW(lnk.c_str()) != INVALID_FILE_ATTRIBUTES && SUCCEEDED(pf->Load(lnk.c_str(), STGM_READ))) {
            wchar_t cur[MAX_PATH * 2] = {};
            if (SUCCEEDED(link->GetPath(cur, ARRAYSIZE(cur), nullptr, 0)) && !_wcsicmp(cur, exe.c_str())) {
                pf->Release();
                link->Release();
                return;
            }
        }
        link->SetPath(exe.c_str());
        std::wstring wd = exe.substr(0, exe.find_last_of(L'\\'));
        link->SetWorkingDirectory(wd.c_str());
        link->SetDescription(L"Hotline Directory");
        pf->Save(lnk.c_str(), TRUE);
        pf->Release();
    }
    link->Release();
}

// ---------------------------------------------------------------- elevation

bool AppIsElevated() {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;
    TOKEN_ELEVATION e = {};
    DWORD n = 0;
    bool r = GetTokenInformation(tok, TokenElevation, &e, sizeof(e), &n) && e.TokenIsElevated;
    CloseHandle(tok);
    return r;
}

// The new instance gets "--restart" and waits a few seconds for this one to release the instance mutex.
bool AppRelaunchElevated() {
    std::wstring exe = ExePath();
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    sei.lpVerb = L"runas";
    sei.lpFile = exe.c_str();
    sei.lpParameters = L"--restart";
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) != FALSE;
}

void AppRequestExit() {
    if (g_main) PostMessageW(g_main, WM_COMMAND, IDM_EXIT, 0);
}

// ---------------------------------------------------------------- config apply

bool AppApplyConfig() {
    HookSetTrigger(g_cfg.mods, g_cfg.button);
    HookSetPaused(g_cfg.paused);
    HookSetFilters(g_cfg.enable, g_cfg.outside, g_cfg.pasteIntoText, g_cfg.excluded);

    bool ok = true;
    UnregisterHotKey(g_main, HOTKEY_ID);
    if (g_cfg.hkVk) {
        UINT mod = MOD_NOREPEAT;
        if (g_cfg.hkMods & MODF_CTRL) mod |= MOD_CONTROL;
        if (g_cfg.hkMods & MODF_ALT) mod |= MOD_ALT;
        if (g_cfg.hkMods & MODF_SHIFT) mod |= MOD_SHIFT;
        if (g_cfg.hkMods & MODF_WIN) mod |= MOD_WIN;
        ok = RegisterHotKey(g_main, HOTKEY_ID, mod, g_cfg.hkVk) != FALSE;
    }
    UpdateStartupShortcut(g_cfg.startWithWindows);
    TrayUpdate(g_main);
    return ok;
}

// ---------------------------------------------------------------- menu flow

static void CopyToClipboard(HWND hwnd, const std::wstring& text) {
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (g) {
        memcpy(GlobalLock(g), text.c_str(), bytes);
        GlobalUnlock(g);
        if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g);
    }
    CloseClipboard();
}

// target = window to navigate (null: tray click, folder opens in a new Explorer window).
// edit = text box to paste the chosen path into instead of navigating (null: navigate).
static void RunMenu(HWND hwnd, HWND target, TargetKind kind, POINT pt, HWND edit = nullptr) {
    if (g_menuOpen) return;
    g_menuOpen = true;
    std::wstring cur = (target && !edit) ? GetCurrentFolder(target, kind) : L"";
    MenuResult r = ShowFolderMenu(hwnd, pt, cur);
    switch (r.action) {
    case MA_NAVIGATE: {
        std::wstring path = ExpandPath(r.path);
        bool ok = edit ? PasteIntoTextBox(edit, path)
                : (target && kind != TARGET_NONE) ? NavigateTo(target, kind, path) : OpenInNewExplorer(path);
        if (ok) AddRecent(r.path);
        break;
    }
    case MA_COPY:
        CopyToClipboard(hwnd, ExpandPath(r.path));
        break;
    case MA_ADD:
        AddCurrentFolderDialog(cur);
        break;
    case MA_REMOVE:
        RemoveCurrentFolder(cur);
        break;
    case MA_CONFIGURE:
        SettingsShow();
        break;
    default:
        break;
    }
    g_menuOpen = false;
}

static void OnTrigger(HWND hwnd, HWND target, POINT pt) {
    TargetKind kind = ClassifyWindow(target);
    HWND edit = nullptr;
    if (g_cfg.pasteIntoText) {
        HWND h = WindowFromPoint(pt);
        if (IsTextBox(h)) edit = h;
    }
    RunMenu(hwnd, IsWindow(target) ? target : nullptr, kind, pt, edit);
}

static void OnHotkey(HWND hwnd) {
    HWND fg = GetForegroundWindow();
    HWND root = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
    if (!root || g_cfg.paused) return;
    TargetKind kind = ClassifyWindow(root);
    HWND edit = nullptr;
    if (g_cfg.pasteIntoText) {
        GUITHREADINFO gi = { sizeof(gi) };
        if (GetGUIThreadInfo(GetWindowThreadProcessId(root, nullptr), &gi) && IsTextBox(gi.hwndFocus))
            edit = gi.hwndFocus;
    }
    if (!edit) {
        if (kind == TARGET_NONE) {
            if (!g_cfg.outside) return;
        } else if (!HookKindEnabled(kind)) {
            return;
        }
    }
    if (HookIsExcluded(root)) return;

    POINT pt;
    GetCursorPos(&pt);
    RECT rc;
    GetWindowRect(root, &rc);
    if (!PtInRect(&rc, pt)) {
        pt.x = (rc.left + rc.right) / 2;
        pt.y = (rc.top + rc.bottom) / 2;
    }
    RunMenu(hwnd, root, kind, pt, edit);
}

static void TogglePause(HWND hwnd) {
    g_cfg.paused = !g_cfg.paused;
    HookSetPaused(g_cfg.paused);
    SaveConfig();
    TrayUpdate(hwnd);
}

// ---------------------------------------------------------------- window procedure

static LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_taskbarCreated && msg != 0) {
        TrayAdd(hwnd);
        return 0;
    }
    switch (msg) {
    case WM_HD_TRIGGER:
        OnTrigger(hwnd, (HWND)wp, POINT{ (short)LOWORD(lp), (short)HIWORD(lp) });
        return 0;
    case WM_HOTKEY:
        if (wp == HOTKEY_ID) OnHotkey(hwnd);
        return 0;
    case WM_MENUCHAR:
        return MenuOnMenuChar(wp, lp);
    case WM_HD_TRAY:
        if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) {
            TrayShowMenu(hwnd);
        } else if (LOWORD(lp) == WM_LBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            RunMenu(hwnd, nullptr, TARGET_NONE, pt);
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDM_SETTINGS: SettingsShow(); break;
        case IDM_PAUSE: TogglePause(hwnd); break;
        case IDM_EXIT: DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_TIMER:
        if (wp == TIMER_RELOAD) {
            KillTimer(hwnd, TIMER_RELOAD);
            if (IniStamp() != g_iniStamp) {      // changed by someone else, not by us
                LoadConfig();
                AppApplyConfig();
                SettingsRefresh();
            }
        }
        return 0;
    case WM_SETTINGCHANGE:
        if (lp && !wcscmp((const wchar_t*)lp, L"ImmersiveColorSet")) {
            ThemeRefreshApp();
            SettingsThemeChanged();
        }
        return 0;
    case WM_DESTROY:
        UnregisterHotKey(hwnd, HOTKEY_ID);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static const wchar_t* const MUTEX_NAME = L"Local\\HotlineDirectory_SingleInstance";

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, MUTEX_NAME);
    if (cmdLine && wcsstr(cmdLine, L"--restart")) {   // started by the previous instance: wait for it to quit
        for (int i = 0; i < 50 && mutex && GetLastError() == ERROR_ALREADY_EXISTS; i++) {
            CloseHandle(mutex);
            Sleep(200);
            mutex = CreateMutexW(nullptr, TRUE, MUTEX_NAME);
        }
    }
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_HOTKEY_CLASS };
    InitCommonControlsEx(&icc);
    ThemeInitApp();

    LoadConfig();

    if (g_cfg.runAsAdmin && !AppIsElevated()) {
        // Hand over to an elevated instance. If the UAC prompt is declined, carry on as a normal user.
        ReleaseMutex(mutex);
        CloseHandle(mutex);
        if (AppRelaunchElevated()) return 0;
        mutex = CreateMutexW(nullptr, TRUE, MUTEX_NAME);
        if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    }

    WNDCLASSW wc = {};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"HotlineDirectoryMain";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Hotline Directory", WS_POPUP,
                                0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    g_main = hwnd;

    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    TrayAdd(hwnd);
    HookStart(hwnd);
    AppApplyConfig();
    g_iniStamp = IniStamp();

    // Watch the exe folder so hand edits of the INI are picked up.
    std::wstring dir = IniPath();
    dir.resize(dir.find_last_of(L'\\'));
    HANDLE change = FindFirstChangeNotificationW(dir.c_str(), FALSE,
                                                 FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE);
    HANDLE handles[1] = { change };
    DWORD nh = change != INVALID_HANDLE_VALUE ? 1 : 0;

    bool quit = false;
    while (!quit) {
        DWORD w = MsgWaitForMultipleObjects(nh, handles, FALSE, INFINITE, QS_ALLINPUT);
        if (nh && w == WAIT_OBJECT_0) {
            FindNextChangeNotification(change);
            SetTimer(hwnd, TIMER_RELOAD, 300, nullptr);   // debounce
            continue;
        }
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { quit = true; break; }
            HWND sw = SettingsWindow();
            if (sw && IsDialogMessageW(sw, &msg)) continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (nh) FindCloseChangeNotification(change);
    HookStop();
    TrayRemove(hwnd);
    CoUninitialize();
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return 0;
}

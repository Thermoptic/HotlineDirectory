#include "hook.h"
#include "config.h"
#include "navigate.h"
#include <vector>

#pragma comment(lib, "user32.lib")

static HWND g_notify = nullptr;
static HANDLE g_thread = nullptr;
static DWORD g_threadId = 0;
static volatile LONG g_mods = MODF_CTRL;
static volatile LONG g_button = BTN_MIDDLE;
static volatile LONG g_paused = 0;
static volatile LONG g_enable = EN_EXPLORER | EN_TC | EN_DIALOGS;
static volatile LONG g_outside = 0;
static volatile LONG g_paste = 1;

static CRITICAL_SECTION g_cs;                 // guards g_excluded
static std::vector<std::wstring> g_excluded;  // lower-case process names
static bool g_csInit = false;

// Only touched by the hook thread.
static bool g_swallowUp = false;
static int g_swallowBtn = -1;

static unsigned CurrentMods() {
    unsigned m = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m |= MODF_CTRL;
    if (GetAsyncKeyState(VK_MENU) & 0x8000) m |= MODF_ALT;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) m |= MODF_SHIFT;
    if ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) m |= MODF_WIN;
    return m;
}

static std::wstring ProcessName(HWND h) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid) return L"";
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return L"";
    wchar_t buf[MAX_PATH * 2];
    DWORD n = ARRAYSIZE(buf);
    std::wstring r;
    if (QueryFullProcessImageNameW(p, 0, buf, &n)) {
        r.assign(buf, n);
        size_t s = r.find_last_of(L'\\');
        if (s != std::wstring::npos) r = r.substr(s + 1);
    }
    CloseHandle(p);
    return r;
}

static std::wstring Lower(std::wstring s) {
    for (wchar_t& c : s) c = (wchar_t)towlower(c);
    return s;
}

bool HookIsExcluded(HWND root) {
    if (!g_csInit) return false;
    std::wstring name = Lower(ProcessName(root));
    if (name.empty()) return false;
    bool hit = false;
    EnterCriticalSection(&g_cs);
    for (const std::wstring& e : g_excluded) {
        if (e == name || e + L".exe" == name) { hit = true; break; }
    }
    LeaveCriticalSection(&g_cs);
    return hit;
}

bool HookKindEnabled(TargetKind kind) {
    switch (kind) {
    case TARGET_EXPLORER: return (g_enable & EN_EXPLORER) != 0;
    case TARGET_TC: return (g_enable & EN_TC) != 0;
    case TARGET_DIALOG: return (g_enable & EN_DIALOGS) != 0;
    default: return false;
    }
}

static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        const MSLLHOOKSTRUCT* ms = (const MSLLHOOKSTRUCT*)lp;
        int btn = -1;
        bool down = false;
        switch (wp) {
        case WM_MBUTTONDOWN: btn = BTN_MIDDLE; down = true; break;
        case WM_MBUTTONUP:   btn = BTN_MIDDLE; break;
        case WM_XBUTTONDOWN: down = true; // fallthrough
        case WM_XBUTTONUP:
            btn = HIWORD(ms->mouseData) == XBUTTON1 ? BTN_X1 : BTN_X2;
            break;
        }
        if (btn >= 0 && !(ms->flags & LLMHF_INJECTED)) {
            if (!down) {
                if (g_swallowUp && btn == g_swallowBtn) {
                    g_swallowUp = false;
                    return 1;
                }
            } else if (!g_paused && btn == g_button && CurrentMods() == (unsigned)g_mods) {
                HWND h = WindowFromPoint(ms->pt);
                HWND root = h ? GetAncestor(h, GA_ROOT) : nullptr;
                DWORD pid = 0;
                if (root) GetWindowThreadProcessId(root, &pid);
                if (root && pid != GetCurrentProcessId() && !HookIsExcluded(root)) {
                    TargetKind kind = ClassifyWindow(root);
                    bool fire = kind != TARGET_NONE ? HookKindEnabled(kind) : g_outside != 0;
                    if (g_paste && IsTextBox(h)) fire = true;
                    if (fire) {
                        g_swallowUp = true;
                        g_swallowBtn = btn;
                        PostMessageW(g_notify, WM_HD_TRIGGER, (WPARAM)root,
                                     MAKELPARAM((WORD)(short)ms->pt.x, (WORD)(short)ms->pt.y));
                        return 1;
                    }
                }
            }
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

static DWORD WINAPI HookThread(LPVOID ev) {
    MSG msg;
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);   // create the message queue
    HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(nullptr), 0);
    SetEvent((HANDLE)ev);
    if (!hook) return 1;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    UnhookWindowsHookEx(hook);
    return 0;
}

bool HookStart(HWND notify) {
    if (!g_csInit) { InitializeCriticalSection(&g_cs); g_csInit = true; }
    g_notify = notify;
    HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, HookThread, ev, 0, &g_threadId);
    if (!g_thread) { CloseHandle(ev); return false; }
    WaitForSingleObject(ev, 5000);
    CloseHandle(ev);
    return true;
}

void HookStop() {
    if (!g_thread) return;
    PostThreadMessageW(g_threadId, WM_QUIT, 0, 0);
    WaitForSingleObject(g_thread, 2000);
    CloseHandle(g_thread);
    g_thread = nullptr;
}

void HookSetTrigger(unsigned mods, int button) {
    InterlockedExchange(&g_mods, (LONG)mods);
    InterlockedExchange(&g_button, (LONG)button);
}

void HookSetPaused(bool paused) {
    InterlockedExchange(&g_paused, paused ? 1 : 0);
}

void HookSetFilters(unsigned enableMask, bool outside, bool paste, const std::wstring& excluded) {
    if (!g_csInit) { InitializeCriticalSection(&g_cs); g_csInit = true; }
    InterlockedExchange(&g_enable, (LONG)enableMask);
    InterlockedExchange(&g_outside, outside ? 1 : 0);
    InterlockedExchange(&g_paste, paste ? 1 : 0);
    std::vector<std::wstring> list;
    size_t i = 0;
    while (i <= excluded.size()) {
        size_t j = excluded.find(L';', i);
        if (j == std::wstring::npos) j = excluded.size();
        std::wstring t = excluded.substr(i, j - i);
        size_t a = t.find_first_not_of(L" \t");
        size_t b = t.find_last_not_of(L" \t");
        if (a != std::wstring::npos) list.push_back(Lower(t.substr(a, b - a + 1)));
        i = j + 1;
    }
    EnterCriticalSection(&g_cs);
    g_excluded.swap(list);
    LeaveCriticalSection(&g_cs);
}

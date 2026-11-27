#include "hook.h"
#include "config.h"
#include "navigate.h"

#pragma comment(lib, "user32.lib")

static HWND g_notify = nullptr;
static HANDLE g_thread = nullptr;
static DWORD g_threadId = 0;
static volatile LONG g_mods = MODF_CTRL;
static volatile LONG g_button = BTN_MIDDLE;
static volatile LONG g_paused = 0;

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
                if (root && ClassifyWindow(root) != TARGET_NONE) {
                    g_swallowUp = true;
                    g_swallowBtn = btn;
                    PostMessageW(g_notify, WM_HD_TRIGGER, (WPARAM)root,
                                 MAKELPARAM((WORD)(short)ms->pt.x, (WORD)(short)ms->pt.y));
                    return 1;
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

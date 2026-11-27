#pragma once
#include <windows.h>

// Posted to the notify window when the trigger fires.
// wParam = top-level target HWND, lParam = MAKELPARAM(x, y) in screen coordinates (signed 16-bit).
#define WM_HD_TRIGGER (WM_APP + 1)

bool HookStart(HWND notify);
void HookStop();
void HookSetTrigger(unsigned mods, int button);
void HookSetPaused(bool paused);

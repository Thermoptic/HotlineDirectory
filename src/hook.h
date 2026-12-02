#pragma once
#include <windows.h>
#include <string>
#include "navigate.h"

// Posted to the notify window when the trigger fires.
// wParam = top-level HWND under the cursor, lParam = MAKELPARAM(x, y) in screen coordinates (signed 16-bit).
#define WM_HD_TRIGGER (WM_APP + 1)

bool HookStart(HWND notify);
void HookStop();
void HookSetTrigger(unsigned mods, int button);
void HookSetPaused(bool paused);
// enableMask: EN_* bits; outside: trigger also over non-folder windows; paste: trigger over text boxes;
// excluded: ";"-separated process names.
void HookSetFilters(unsigned enableMask, bool outside, bool paste, const std::wstring& excluded);

// True if the window belongs to an excluded process.
bool HookIsExcluded(HWND root);
// True if kind is enabled in the settings.
bool HookKindEnabled(TargetKind kind);

#pragma once
#include <windows.h>

#define WM_HD_TRAY (WM_APP + 2)

bool TrayAdd(HWND hwnd);
void TrayUpdate(HWND hwnd);      // refresh tooltip (paused state)
void TrayRemove(HWND hwnd);
void TrayShowMenu(HWND hwnd);    // right-click menu

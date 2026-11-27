#pragma once
#include <windows.h>

// Opens (or activates) the Settings window. Modeless.
void SettingsShow();
// Returns the Settings window handle, or null if not open (for IsDialogMessage).
HWND SettingsWindow();

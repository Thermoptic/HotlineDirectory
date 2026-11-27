#pragma once
#include <windows.h>

// Applies g_cfg to the running program (hook, hotkey, tray, startup shortcut).
// Returns false if the keyboard hotkey could not be registered (already in use).
bool AppApplyConfig();

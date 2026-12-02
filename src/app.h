#pragma once
#include <windows.h>

// Applies g_cfg to the running program (hook, hotkey, tray, startup shortcut).
// Returns false if the keyboard hotkey could not be registered (already in use).
bool AppApplyConfig();

// True if this process runs with an elevated (administrator) token.
bool AppIsElevated();
// Starts a new elevated instance (UAC prompt) that takes over once this one has exited.
// Returns false if the prompt was declined or failed; the caller then keeps running.
bool AppRelaunchElevated();
// Asks the running program to exit (posts the tray "Exit" command).
void AppRequestExit();

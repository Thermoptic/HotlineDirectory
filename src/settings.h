#pragma once
#include <windows.h>
#include <string>

// Opens (or activates) the Settings window. Modeless.
void SettingsShow();
// Returns the Settings window handle, or null if not open (for IsDialogMessage).
HWND SettingsWindow();
// Reloads the Settings window from g_cfg (after the INI changed or the menu was edited elsewhere).
void SettingsRefresh();
// Re-applies the Windows light/dark theme to the Settings window.
void SettingsThemeChanged();

// "Add current folder..." dialog; adds the folder to the menu and saves.
void AddCurrentFolderDialog(const std::wstring& folder);
// Removes the menu item for the given folder (first match) and saves.
void RemoveCurrentFolder(const std::wstring& folder);

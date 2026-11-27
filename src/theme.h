#pragma once
#include <windows.h>

// Dark mode support (follows the Windows "app mode" setting).
bool ThemeIsDark();                 // is Windows currently set to dark app mode?
void ThemeInitApp();                // lets popup menus follow the system theme
void ThemeRefreshApp();             // call on WM_SETTINGCHANGE("ImmersiveColorSet")
void ThemeApplyTitleBar(HWND hwnd); // dark/light title bar for a top-level window

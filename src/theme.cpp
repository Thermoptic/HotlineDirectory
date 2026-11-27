#include "theme.h"
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")

// Undocumented uxtheme ordinals (stable on Windows 10 1809+ and Windows 11).
typedef bool(WINAPI* ShouldAppsUseDarkModeFn)();                // 132
typedef int(WINAPI* SetPreferredAppModeFn)(int);                // 135 (1 = AllowDark)
typedef void(WINAPI* FlushMenuThemesFn)();                      // 136
typedef void(WINAPI* RefreshPolicyFn)();                        // 104

static HMODULE Ux() {
    static HMODULE m = LoadLibraryW(L"uxtheme.dll");
    return m;
}

template <class T> static T Ord(int n) { return (T)GetProcAddress(Ux(), MAKEINTRESOURCEA(n)); }

bool ThemeIsDark() {
    auto f = Ord<ShouldAppsUseDarkModeFn>(132);
    return f && f();
}

void ThemeInitApp() {
    if (auto f = Ord<SetPreferredAppModeFn>(135)) f(1);
    if (auto r = Ord<RefreshPolicyFn>(104)) r();
    if (auto fl = Ord<FlushMenuThemesFn>(136)) fl();
}

void ThemeRefreshApp() {
    if (auto r = Ord<RefreshPolicyFn>(104)) r();
    if (auto fl = Ord<FlushMenuThemesFn>(136)) fl();
}

void ThemeApplyTitleBar(HWND hwnd) {
    BOOL dark = ThemeIsDark();
    DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
}

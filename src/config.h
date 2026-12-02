#pragma once
#include <windows.h>
#include <string>
#include <vector>

// Trigger modifier bits
enum { MODF_CTRL = 1, MODF_ALT = 2, MODF_SHIFT = 4, MODF_WIN = 8 };
// Trigger buttons
enum { BTN_MIDDLE = 0, BTN_X1 = 1, BTN_X2 = 2 };
// Per-target enable bits
enum { EN_EXPLORER = 1, EN_TC = 2, EN_DIALOGS = 4 };

#define MAX_RECENT 10

struct Node {
    enum Kind { Folder, Submenu, Sep } kind = Folder;
    std::wstring name;
    std::wstring path;
    std::vector<Node> kids;   // Submenu only
};

struct Config {
    unsigned mods = MODF_CTRL;
    int button = BTN_MIDDLE;
    bool paused = false;
    unsigned hkMods = 0;      // MODF_* bits; hotkey is off when hkVk == 0
    unsigned hkVk = 0;
    unsigned enable = EN_EXPLORER | EN_TC | EN_DIALOGS;
    bool outside = false;     // open outside folder windows -> new Explorer window
    bool pasteIntoText = true;   // over a text box: paste the chosen path instead of navigating
    bool runAsAdmin = false;     // relaunch elevated at start (UAC prompt) to reach elevated windows
    bool startWithWindows = false;
    std::wstring excluded;    // semicolon-separated process names
    std::vector<Node> menu;
    std::vector<std::wstring> recent;
};

extern Config g_cfg;
extern ULONGLONG g_iniStamp;   // stamp of the INI as last read/written by us

std::wstring IniPath();
std::vector<Node> ReadMenuSection(const std::wstring& ini, const wchar_t* section, bool tc);
void LoadConfig();
void SaveConfig();
void SaveRecent();
void AddRecent(const std::wstring& rawPath);
ULONGLONG IniStamp();

// Path helpers: %HD_DRIVE%, environment variables and shell:Desktop/Personal/Downloads.
std::wstring ExeDrive();
std::wstring ExpandPath(const std::wstring& raw);
std::wstring NormalizePath(const std::wstring& raw);   // expanded, no trailing backslash

// Hotkey text, e.g. "Ctrl+Alt+J". Mods are MODF_* bits.
std::wstring FormatHotkey(unsigned mods, unsigned vk);
void ParseHotkey(const std::wstring& s, unsigned& mods, unsigned& vk);

#pragma once
#include <windows.h>
#include <string>
#include <vector>

// Trigger modifier bits
enum { MODF_CTRL = 1, MODF_ALT = 2, MODF_SHIFT = 4, MODF_WIN = 8 };
// Trigger buttons
enum { BTN_MIDDLE = 0, BTN_X1 = 1, BTN_X2 = 2 };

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
    std::vector<Node> menu;
};

extern Config g_cfg;

std::wstring IniPath();
std::vector<Node> ReadMenuSection(const std::wstring& ini, const wchar_t* section, bool tc);
void LoadConfig();
void SaveConfig();

#include "config.h"
#include <shlobj.h>
#include <wctype.h>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

Config g_cfg;
static void SaveRecentInternal(const std::wstring& ini);

std::wstring IniPath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, ARRAYSIZE(buf));
    std::wstring p(buf, n);
    size_t slash = p.find_last_of(L'\\');
    if (slash != std::wstring::npos) p.resize(slash + 1);
    return p + L"HotlineDirectory.ini";
}

// Creates an empty UTF-16 LE (BOM) file so that WritePrivateProfileString keeps Unicode.
static void EnsureIni(const std::wstring& path) {
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const wchar_t bom = 0xFEFF;   // BOM only; sections are added by WritePrivateProfile*
    DWORD w;
    WriteFile(h, &bom, sizeof(bom), &w, nullptr);
    CloseHandle(h);
}

static std::wstring GetStr(const std::wstring& ini, const wchar_t* sec, const std::wstring& key) {
    std::wstring buf(2048, L'\0');
    for (;;) {
        DWORD n = GetPrivateProfileStringW(sec, key.c_str(), L"", &buf[0], (DWORD)buf.size(), ini.c_str());
        if (n + 1 < buf.size()) { buf.resize(n); return buf; }
        buf.resize(buf.size() * 4);
    }
}

static std::wstring ModsToString(unsigned m) {
    std::wstring s;
    auto add = [&](const wchar_t* t) { if (!s.empty()) s += L"+"; s += t; };
    if (m & MODF_CTRL) add(L"Ctrl");
    if (m & MODF_ALT) add(L"Alt");
    if (m & MODF_SHIFT) add(L"Shift");
    if (m & MODF_WIN) add(L"Win");
    return s.empty() ? L"None" : s;
}

static unsigned ParseMods(const std::wstring& s) {
    unsigned m = 0;
    size_t i = 0;
    while (i <= s.size()) {
        size_t j = s.find(L'+', i);
        if (j == std::wstring::npos) j = s.size();
        std::wstring t = s.substr(i, j - i);
        if (!_wcsicmp(t.c_str(), L"Ctrl")) m |= MODF_CTRL;
        else if (!_wcsicmp(t.c_str(), L"Alt")) m |= MODF_ALT;
        else if (!_wcsicmp(t.c_str(), L"Shift")) m |= MODF_SHIFT;
        else if (!_wcsicmp(t.c_str(), L"Win")) m |= MODF_WIN;
        i = j + 1;
    }
    return m;
}

// TC menu names use '&' as accelerator marker ("&&" = literal '&').
static std::wstring StripTcAmp(const std::wstring& s) {
    std::wstring r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == L'&') {
            if (i + 1 < s.size() && s[i + 1] == L'&') { r.push_back(L'&'); i++; }
        } else {
            r.push_back(s[i]);
        }
    }
    return r;
}

// Extracts the folder from a TC command like "cd E:\Misc". Returns false for anything else.
static bool TcCmdToPath(const std::wstring& cmd, std::wstring& path) {
    if (cmd.size() < 3 || _wcsnicmp(cmd.c_str(), L"cd", 2) != 0 || (cmd[2] != L' ' && cmd[2] != L'\t')) return false;
    size_t i = cmd.find_first_not_of(L" \t", 2);
    if (i == std::wstring::npos) return false;
    path = cmd.substr(i);
    if (path.size() >= 2 && path[0] == L'"' && path.back() == L'"') path = path.substr(1, path.size() - 2);
    while (path.size() > 3 && path.back() == L'\\') path.pop_back();
    return !path.empty();
}

// menuN=Name, cmdN=Path, "-Name" starts a submenu, "--" ends it, "-" is a separator.
// tc=true: Total Commander [DirMenu] flavour ("cd path" commands, '&' accelerators, non-folder entries skipped).
std::vector<Node> ReadMenuSection(const std::wstring& ini, const wchar_t* section, bool tc) {
    std::vector<Node> root;
    std::vector<Node*> stack;   // open submenus
    for (int i = 1; i < 100000; i++) {
        std::wstring name = GetStr(ini, section, L"menu" + std::to_wstring(i));
        if (name.empty()) break;
        std::vector<Node>& dst = stack.empty() ? root : stack.back()->kids;
        if (name == L"--") {
            if (!stack.empty()) stack.pop_back();
            continue;
        }
        Node n;
        if (name == L"-") {
            n.kind = Node::Sep;
        } else if (name[0] == L'-') {
            n.kind = Node::Submenu;
            n.name = tc ? StripTcAmp(name.substr(1)) : name.substr(1);
        } else {
            n.kind = Node::Folder;
            std::wstring cmd = GetStr(ini, section, L"cmd" + std::to_wstring(i));
            if (tc) {
                if (!TcCmdToPath(cmd, n.path)) continue;   // label or non-folder command
                n.name = StripTcAmp(name);
            } else {
                n.name = name;
                n.path = cmd;
            }
        }
        dst.push_back(std::move(n));
        if (dst.back().kind == Node::Submenu) stack.push_back(&dst.back());
    }
    return root;
}

void LoadConfig() {
    std::wstring ini = IniPath();
    bool existed = GetFileAttributesW(ini.c_str()) != INVALID_FILE_ATTRIBUTES;
    EnsureIni(ini);

    Config c;
    std::wstring m = GetStr(ini, L"Settings", L"TriggerModifiers");
    c.mods = m.empty() ? MODF_CTRL : ParseMods(m);
    std::wstring b = GetStr(ini, L"Settings", L"TriggerButton");
    if (!_wcsicmp(b.c_str(), L"X1")) c.button = BTN_X1;
    else if (!_wcsicmp(b.c_str(), L"X2")) c.button = BTN_X2;
    else c.button = BTN_MIDDLE;
    c.paused = GetPrivateProfileIntW(L"Settings", L"Paused", 0, ini.c_str()) != 0;
    ParseHotkey(GetStr(ini, L"Settings", L"Hotkey"), c.hkMods, c.hkVk);
    c.enable = 0;
    if (GetPrivateProfileIntW(L"Settings", L"EnableExplorer", 1, ini.c_str())) c.enable |= EN_EXPLORER;
    if (GetPrivateProfileIntW(L"Settings", L"EnableTotalCommander", 1, ini.c_str())) c.enable |= EN_TC;
    if (GetPrivateProfileIntW(L"Settings", L"EnableDialogs", 1, ini.c_str())) c.enable |= EN_DIALOGS;
    c.outside = GetPrivateProfileIntW(L"Settings", L"OpenOutsideFolderWindows", 0, ini.c_str()) != 0;
    c.pasteIntoText = GetPrivateProfileIntW(L"Settings", L"PasteIntoTextFields", 1, ini.c_str()) != 0;
    c.runAsAdmin = GetPrivateProfileIntW(L"Settings", L"RunAsAdministrator", 0, ini.c_str()) != 0;
    c.startWithWindows = GetPrivateProfileIntW(L"Settings", L"StartWithWindows", 0, ini.c_str()) != 0;
    c.excluded = GetStr(ini, L"Settings", L"Excluded");

    c.menu = ReadMenuSection(ini, L"Menu", false);
    for (int i = 1; i <= MAX_RECENT; i++) {
        std::wstring r = GetStr(ini, L"Recent", std::to_wstring(i));
        if (r.empty()) break;
        c.recent.push_back(r);
    }
    if (!existed) {
        // First run: seed a few standard folders so the menu works out of the box.
        // shell: paths resolve per user and language, so the INI stays portable.
        static const wchar_t* const kSeed[][2] = {
            {L"Desktop", L"shell:Desktop"}, {L"Documents", L"shell:Personal"}, {L"Downloads", L"shell:Downloads"}};
        for (const auto& s : kSeed) {
            Node n;
            n.kind = Node::Folder;
            n.name = s[0];
            n.path = s[1];
            c.menu.push_back(std::move(n));
        }
    }
    g_cfg = std::move(c);
    if (!existed) SaveConfig();
    g_iniStamp = IniStamp();
}

static void FlattenMenu(const std::vector<Node>& v, std::wstring& sec, int& n) {
    auto put = [&](const std::wstring& s) { sec += s; sec.push_back(L'\0'); };
    for (const Node& nd : v) {
        n++;
        std::wstring idx = std::to_wstring(n);
        switch (nd.kind) {
        case Node::Sep:
            put(L"menu" + idx + L"=-");
            break;
        case Node::Folder:
            put(L"menu" + idx + L"=" + nd.name);
            if (!nd.path.empty()) put(L"cmd" + idx + L"=" + nd.path);
            break;
        case Node::Submenu:
            put(L"menu" + idx + L"=-" + nd.name);
            FlattenMenu(nd.kids, sec, n);
            n++;
            put(L"menu" + std::to_wstring(n) + L"=--");
            break;
        }
    }
}

void SaveConfig() {
    std::wstring ini = IniPath();
    EnsureIni(ini);
    WritePrivateProfileStringW(L"Settings", L"TriggerModifiers", ModsToString(g_cfg.mods).c_str(), ini.c_str());
    const wchar_t* b = g_cfg.button == BTN_X1 ? L"X1" : g_cfg.button == BTN_X2 ? L"X2" : L"Middle";
    WritePrivateProfileStringW(L"Settings", L"TriggerButton", b, ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"Paused", g_cfg.paused ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"Hotkey", FormatHotkey(g_cfg.hkMods, g_cfg.hkVk).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"EnableExplorer", (g_cfg.enable & EN_EXPLORER) ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"EnableTotalCommander", (g_cfg.enable & EN_TC) ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"EnableDialogs", (g_cfg.enable & EN_DIALOGS) ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"OpenOutsideFolderWindows", g_cfg.outside ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"PasteIntoTextFields", g_cfg.pasteIntoText ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"RunAsAdministrator", g_cfg.runAsAdmin ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"StartWithWindows", g_cfg.startWithWindows ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"Excluded", g_cfg.excluded.c_str(), ini.c_str());

    std::wstring sec;
    int n = 0;
    FlattenMenu(g_cfg.menu, sec, n);
    sec.push_back(L'\0');   // double terminator
    if (sec.size() == 1) sec.push_back(L'\0');
    WritePrivateProfileSectionW(L"Menu", sec.c_str(), ini.c_str());
    SaveRecentInternal(ini);
    g_iniStamp = IniStamp();
}

static void SaveRecentInternal(const std::wstring& ini) {
    std::wstring sec;
    for (size_t i = 0; i < g_cfg.recent.size() && i < (size_t)MAX_RECENT; i++) {
        sec += std::to_wstring(i + 1) + L"=" + g_cfg.recent[i];
        sec.push_back(L'\0');
    }
    sec.push_back(L'\0');
    if (sec.size() == 1) sec.push_back(L'\0');
    WritePrivateProfileSectionW(L"Recent", sec.c_str(), ini.c_str());
}

void SaveRecent() {
    std::wstring ini = IniPath();
    EnsureIni(ini);
    SaveRecentInternal(ini);
    g_iniStamp = IniStamp();
}

void AddRecent(const std::wstring& rawPath) {
    std::wstring norm = NormalizePath(rawPath);
    for (size_t i = 0; i < g_cfg.recent.size();) {
        if (!_wcsicmp(NormalizePath(g_cfg.recent[i]).c_str(), norm.c_str())) g_cfg.recent.erase(g_cfg.recent.begin() + i);
        else i++;
    }
    g_cfg.recent.insert(g_cfg.recent.begin(), rawPath);
    if (g_cfg.recent.size() > (size_t)MAX_RECENT) g_cfg.recent.resize(MAX_RECENT);
    SaveRecent();
}

// ---------------------------------------------------------------- paths

std::wstring ExeDrive() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, ARRAYSIZE(buf));
    std::wstring p(buf, n);
    if (p.size() >= 2 && p[1] == L':') return p.substr(0, 2);
    return L"";
}

static bool KnownFolder(const wchar_t* name, REFKNOWNFOLDERID id, const std::wstring& path, std::wstring& out) {
    if (_wcsicmp(path.c_str(), name) != 0) return false;
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) {
        out = p;
        CoTaskMemFree(p);
        return true;
    }
    return false;
}

std::wstring ExpandPath(const std::wstring& raw) {
    std::wstring s = raw;
    // %HD_DRIVE% -> drive of the exe
    const std::wstring tag = L"%HD_DRIVE%";
    std::wstring drive = ExeDrive();
    for (size_t i = 0; i + tag.size() <= s.size();) {
        if (!_wcsnicmp(s.c_str() + i, tag.c_str(), tag.size())) {
            s.replace(i, tag.size(), drive);
            i += drive.size();
        } else {
            i++;
        }
    }

    std::wstring out;
    if (KnownFolder(L"shell:Desktop", FOLDERID_Desktop, s, out) ||
        KnownFolder(L"shell:Personal", FOLDERID_Documents, s, out) ||
        KnownFolder(L"shell:Downloads", FOLDERID_Downloads, s, out))
        return out;

    if (s.find(L'%') != std::wstring::npos) {
        DWORD n = ExpandEnvironmentStringsW(s.c_str(), nullptr, 0);
        if (n > 1) {
            std::wstring e(n, L'\0');
            ExpandEnvironmentStringsW(s.c_str(), &e[0], n);
            e.resize(n - 1);
            s = e;
        }
    }
    return s;
}

std::wstring NormalizePath(const std::wstring& raw) {
    std::wstring s = ExpandPath(raw);
    while (s.size() > 3 && s.back() == L'\\') s.pop_back();
    return s;
}

// ---------------------------------------------------------------- hotkey text

std::wstring FormatHotkey(unsigned mods, unsigned vk) {
    if (!vk) return L"";
    std::wstring s = mods ? ModsToString(mods) + L"+" : L"";
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) s.push_back((wchar_t)vk);
    else if (vk >= VK_F1 && vk <= VK_F24) s += L"F" + std::to_wstring(vk - VK_F1 + 1);
    else {
        wchar_t b[16];
        swprintf_s(b, L"VK%02X", vk);
        s += b;
    }
    return s;
}

void ParseHotkey(const std::wstring& s, unsigned& mods, unsigned& vk) {
    mods = 0;
    vk = 0;
    if (s.empty()) return;
    size_t i = 0;
    std::wstring last;
    std::wstring modPart;
    while (i <= s.size()) {
        size_t j = s.find(L'+', i);
        if (j == std::wstring::npos) j = s.size();
        std::wstring t = s.substr(i, j - i);
        if (j == s.size()) last = t;
        else modPart += t + L"+";
        i = j + 1;
    }
    mods = ParseMods(modPart);
    if (last.empty()) {
        mods = 0;
        return;
    }
    if (last.size() == 1) {
        wchar_t c = (wchar_t)towupper(last[0]);
        if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) vk = c;
    } else if ((last[0] == L'F' || last[0] == L'f') && last.size() <= 3) {
        int n = _wtoi(last.c_str() + 1);
        if (n >= 1 && n <= 24) vk = VK_F1 + n - 1;
    } else if (last.size() == 4 && !_wcsnicmp(last.c_str(), L"VK", 2)) {
        vk = (unsigned)wcstoul(last.c_str() + 2, nullptr, 16);
    }
    if (!vk) mods = 0;
}

// ---------------------------------------------------------------- change detection

ULONGLONG g_iniStamp = 0;

ULONGLONG IniStamp() {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(IniPath().c_str(), GetFileExInfoStandard, &d)) return 0;
    return (((ULONGLONG)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime) ^
           ((ULONGLONG)d.nFileSizeLow << 1);
}

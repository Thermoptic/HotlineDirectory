#include "menu.h"
#include "config.h"
#include <map>
#include <vector>

#pragma comment(lib, "user32.lib")

static const UINT ID_ITEM = 10000;     // folder items: ID_ITEM + index
static const UINT ID_RECENT = 30000;   // recent items: ID_RECENT + index
static const UINT ID_ADD = 900, ID_REMOVE = 901, ID_CONFIG = 902;

// Menu handle -> positions (0-based, separators included) of the items reachable with digits 1-9.
static std::map<HMENU, std::vector<UINT>> g_digits;
static bool g_shiftDigit = false;

static std::wstring Escape(const std::wstring& s) {
    std::wstring r;
    for (wchar_t c : s) {
        r.push_back(c);
        if (c == L'&') r.push_back(L'&');
    }
    return r;
}

struct BuildCtx {
    std::vector<std::wstring> paths;   // raw paths by item id
    std::wstring cur;                  // normalized current folder
    bool curFound = false;
};

// "1  Name" for the first nine selectable items, a neutral marker afterwards.
static std::wstring Prefixed(int number, const std::wstring& name) {
    if (number <= 9) return std::to_wstring(number) + L"  " + Escape(name);
    return std::wstring(L"\x00B7") + L"  " + Escape(name);
}

static void AddFolderItem(HMENU menu, BuildCtx& c, UINT idBase, const std::wstring& rawPath,
                          const std::wstring& label, int& selectable, std::vector<UINT>& digitPos) {
    UINT pos = (UINT)GetMenuItemCount(menu);
    UINT flags = MF_STRING;
    if (!c.cur.empty() && !_wcsicmp(NormalizePath(rawPath).c_str(), c.cur.c_str())) {
        flags |= MF_CHECKED;
        c.curFound = true;
    }
    UINT id = idBase + (UINT)c.paths.size();
    c.paths.push_back(rawPath);
    selectable++;
    AppendMenuW(menu, flags, id, Prefixed(selectable, label).c_str());
    if (selectable <= 9) digitPos.push_back(pos);
}

static void Build(HMENU menu, const std::vector<Node>& items, BuildCtx& c) {
    std::vector<UINT> digitPos;
    int selectable = 0;
    if (items.empty()) {
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, L"(empty)");
        return;
    }
    for (const Node& n : items) {
        switch (n.kind) {
        case Node::Sep:
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            break;
        case Node::Submenu: {
            UINT pos = (UINT)GetMenuItemCount(menu);
            HMENU sub = CreatePopupMenu();
            Build(sub, n.kids, c);
            selectable++;
            AppendMenuW(menu, MF_POPUP | MF_STRING, (UINT_PTR)sub, Prefixed(selectable, n.name).c_str());
            if (selectable <= 9) digitPos.push_back(pos);
            break;
        }
        case Node::Folder:
            if (n.path.empty()) {
                UINT pos = (UINT)GetMenuItemCount(menu);
                selectable++;
                AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, Prefixed(selectable, n.name).c_str());
                if (selectable <= 9) digitPos.push_back(pos);
            } else {
                AddFolderItem(menu, c, ID_ITEM, n.path, n.name, selectable, digitPos);
            }
            break;
        }
    }
    g_digits[menu] = digitPos;
}

static HMENU BuildRecent(BuildCtx& c) {
    HMENU sub = CreatePopupMenu();
    std::vector<UINT> digitPos;
    int selectable = 0;
    for (const std::wstring& p : g_cfg.recent)
        AddFolderItem(sub, c, ID_RECENT, p, p, selectable, digitPos);
    g_digits[sub] = digitPos;
    return sub;
}

LRESULT MenuOnMenuChar(WPARAM wp, LPARAM lp) {
    wchar_t ch = (wchar_t)LOWORD(wp);
    int digit = -1;
    bool shifted = false;
    if (ch >= L'1' && ch <= L'9') digit = ch - L'1';
    else {
        // Shift+digit produces a symbol; support Swedish and US layouts.
        static const wchar_t sv[] = L"!\"#\x00A4%&/()";
        static const wchar_t us[] = L"!@#$%^&*(";
        for (int i = 0; i < 9; i++)
            if (ch == sv[i] || ch == us[i]) { digit = i; shifted = true; break; }
    }
    if (digit < 0) return MAKELRESULT(0, MNC_IGNORE);
    auto it = g_digits.find((HMENU)lp);
    if (it == g_digits.end() || (size_t)digit >= it->second.size()) return MAKELRESULT(0, MNC_IGNORE);
    if (shifted) g_shiftDigit = true;
    return MAKELRESULT(it->second[digit], MNC_EXECUTE);
}

MenuResult ShowFolderMenu(HWND owner, POINT pt, const std::wstring& current) {
    BuildCtx c;
    c.cur = current.empty() ? L"" : NormalizePath(current);
    g_digits.clear();
    g_shiftDigit = false;

    HMENU root = CreatePopupMenu();
    Build(root, g_cfg.menu, c);

    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    HMENU recent = BuildRecent(c);
    AppendMenuW(root, MF_POPUP | MF_STRING | (g_cfg.recent.empty() ? MF_GRAYED : 0), (UINT_PTR)recent, L"Recent");
    AppendMenuW(root, MF_STRING | (current.empty() ? MF_GRAYED : 0), ID_ADD, L"Add current folder...");
    AppendMenuW(root, MF_STRING | (c.curFound ? 0 : MF_GRAYED), ID_REMOVE, L"Remove current folder");
    AppendMenuW(root, MF_STRING, ID_CONFIG, L"Configure...");

    SetForegroundWindow(owner);
    UINT cmd = (UINT)TrackPopupMenu(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    bool shift = g_shiftDigit || (GetKeyState(VK_SHIFT) & 0x8000);
    PostMessageW(owner, WM_NULL, 0, 0);
    DestroyMenu(root);   // also destroys submenus
    g_digits.clear();

    MenuResult r;
    if (cmd == ID_ADD) r.action = MA_ADD;
    else if (cmd == ID_REMOVE) r.action = MA_REMOVE;
    else if (cmd == ID_CONFIG) r.action = MA_CONFIGURE;
    else if (cmd >= ID_RECENT && cmd - ID_RECENT < c.paths.size()) {
        r.action = shift ? MA_COPY : MA_NAVIGATE;
        r.path = c.paths[cmd - ID_RECENT];
    } else if (cmd >= ID_ITEM && cmd - ID_ITEM < c.paths.size()) {
        r.action = shift ? MA_COPY : MA_NAVIGATE;
        r.path = c.paths[cmd - ID_ITEM];
    }
    return r;
}

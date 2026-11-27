#include "menu.h"
#include "config.h"
#include <vector>

#pragma comment(lib, "user32.lib")

static const UINT ID_BASE = 1000;

static std::wstring Escape(const std::wstring& s) {
    std::wstring r;
    for (wchar_t c : s) {
        r.push_back(c);
        if (c == L'&') r.push_back(L'&');
    }
    return r;
}

static void Build(HMENU menu, const std::vector<Node>& items, std::vector<std::wstring>& paths) {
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
            HMENU sub = CreatePopupMenu();
            Build(sub, n.kids, paths);
            AppendMenuW(menu, MF_POPUP | MF_STRING, (UINT_PTR)sub, Escape(n.name).c_str());
            break;
        }
        case Node::Folder: {
            UINT flags = MF_STRING;
            UINT id = 0;
            if (n.path.empty()) {
                flags |= MF_GRAYED;
            } else {
                id = ID_BASE + (UINT)paths.size();
                paths.push_back(n.path);
            }
            AppendMenuW(menu, flags, id, Escape(n.name).c_str());
            break;
        }
        }
    }
}

std::wstring ShowFolderMenu(HWND owner, POINT pt) {
    std::vector<std::wstring> paths;
    HMENU root = CreatePopupMenu();
    Build(root, g_cfg.menu, paths);

    SetForegroundWindow(owner);
    UINT cmd = (UINT)TrackPopupMenu(root, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                    pt.x, pt.y, 0, owner, nullptr);
    PostMessageW(owner, WM_NULL, 0, 0);
    DestroyMenu(root);   // also destroys submenus

    if (cmd >= ID_BASE && cmd - ID_BASE < paths.size()) return paths[cmd - ID_BASE];
    return L"";
}

#include "settings.h"
#include "config.h"
#include "hook.h"
#include "app.h"
#include "theme.h"
#include "resource.h"
#include <commctrl.h>
#include <uxtheme.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

// ------------------------------------------------------------------ ids / state

enum {
    IDC_TREE = 100, IDC_ADDF, IDC_ADDS, IDC_ADDSEP, IDC_EDITB, IDC_REMOVE, IDC_UP, IDC_DOWN,
    IDC_IMPORT, IDC_GROUP, IDC_CTRL, IDC_ALT, IDC_SHIFT, IDC_WIN, IDC_BTNLBL, IDC_BTNCOMBO, IDC_APPLY,
    IDC_GROUP2, IDC_HKLBL, IDC_HOTKEY, IDC_HKCLEAR, IDC_HKHINT,
    IDC_GROUP3, IDC_EN_EXPL, IDC_EN_TC, IDC_EN_DLG, IDC_OUTSIDE, IDC_STARTUP, IDC_EXCLLBL, IDC_EXCL, IDC_PASTE, IDC_ADMIN
};

struct ND {   // payload of every tree item
    Node::Kind kind;
    std::wstring name, path;
};

static HWND g_hw = nullptr, g_tree = nullptr;
static HFONT g_font = nullptr;
static int g_dpi = 96;

static int S(int v) { return MulDiv(v, g_dpi, 96); }

// drag & drop
static bool g_drag = false;
static HTREEITEM g_dragItem = nullptr;
enum { DROP_NONE = -1, DROP_BEFORE, DROP_AFTER, DROP_INTO_LAST, DROP_INTO_FIRST, DROP_ROOT_END };

// ------------------------------------------------------------------ tree helpers

static std::wstring Label(const ND& n) {
    switch (n.kind) {
    case Node::Sep: return L"-------------  separator  -------------";
    case Node::Submenu: return n.name;
    default: return n.path.empty() ? n.name : n.name + L"    (" + n.path + L")";
    }
}

static ND* Data(HTREEITEM h) {
    TVITEMW it = {};
    it.mask = TVIF_PARAM;
    it.hItem = h;
    TreeView_GetItem(g_tree, &it);
    return (ND*)it.lParam;
}

static HTREEITEM Ins(HTREEITEM parent, HTREEITEM after, const ND& n) {
    std::wstring txt = Label(n);
    TVINSERTSTRUCTW t = {};
    t.hParent = parent ? parent : TVI_ROOT;
    t.hInsertAfter = after ? after : TVI_LAST;
    t.item.mask = TVIF_TEXT | TVIF_PARAM;
    t.item.pszText = &txt[0];
    t.item.lParam = (LPARAM) new ND(n);
    return TreeView_InsertItem(g_tree, &t);
}

static void Refresh(HTREEITEM h) {
    std::wstring txt = Label(*Data(h));
    TVITEMW it = {};
    it.mask = TVIF_TEXT;
    it.hItem = h;
    it.pszText = &txt[0];
    TreeView_SetItem(g_tree, &it);
}

static HTREEITEM FirstChild(HTREEITEM parent) {
    return parent ? TreeView_GetChild(g_tree, parent) : TreeView_GetRoot(g_tree);
}

static void FillTree(HTREEITEM parent, const std::vector<Node>& v) {
    for (const Node& n : v) {
        ND d{ n.kind, n.name, n.path };
        HTREEITEM h = Ins(parent, TVI_LAST, d);
        if (n.kind == Node::Submenu) FillTree(h, n.kids);
    }
    if (parent) TreeView_Expand(g_tree, parent, TVE_EXPAND);
}

static void ReadTree(HTREEITEM parent, std::vector<Node>& out) {
    for (HTREEITEM h = FirstChild(parent); h; h = TreeView_GetNextSibling(g_tree, h)) {
        ND* d = Data(h);
        Node n;
        n.kind = d->kind;
        n.name = d->name;
        n.path = d->path;
        if (d->kind == Node::Submenu) ReadTree(h, n.kids);
        out.push_back(std::move(n));
    }
}

static HTREEITEM CloneSubtree(HTREEITEM src, HTREEITEM parent, HTREEITEM after) {
    HTREEITEM n = Ins(parent, after, *Data(src));
    for (HTREEITEM c = TreeView_GetChild(g_tree, src); c; c = TreeView_GetNextSibling(g_tree, c))
        CloneSubtree(c, n, TVI_LAST);
    return n;
}

// Moves src (with children) to a new place. Returns the new item.
static HTREEITEM MoveItem(HTREEITEM src, HTREEITEM parent, HTREEITEM after) {
    HTREEITEM n = CloneSubtree(src, parent, after);
    TreeView_DeleteItem(g_tree, src);
    if (parent) TreeView_Expand(g_tree, parent, TVE_EXPAND);
    if (Data(n)->kind == Node::Submenu) TreeView_Expand(g_tree, n, TVE_EXPAND);
    TreeView_SelectItem(g_tree, n);
    return n;
}

static bool IsDescendant(HTREEITEM anc, HTREEITEM h) {
    for (; h; h = TreeView_GetParent(g_tree, h))
        if (h == anc) return true;
    return false;
}

// ------------------------------------------------------------------ edit dialog

struct EditParam {
    ND* nd;
    bool nameOnly;
    const wchar_t* title;
};

static bool BrowseFolder(HWND owner, std::wstring& out) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) return false;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    bool ok = false;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR p = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                out = p;
                CoTaskMemFree(p);
                ok = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return ok;
}

static std::wstring GetText(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring s(n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize(n);
    return s;
}

struct SpecialFolder { const wchar_t* name; const wchar_t* path; };
static const SpecialFolder kSpecial[] = {
    { L"Desktop", L"shell:Desktop" },
    { L"Documents", L"shell:Personal" },
    { L"Downloads", L"shell:Downloads" },
    { L"This PC", L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}" },
    { L"Recycle Bin", L"::{645FF040-5081-101B-9F08-00AA002F954E}" },
};

static INT_PTR CALLBACK EditProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        EditParam* p = (EditParam*)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        SetWindowTextW(dlg, p->title);
        SetDlgItemTextW(dlg, IDC_NAME, p->nd->name.c_str());
        SetDlgItemTextW(dlg, IDC_PATH, p->nd->path.c_str());
        HWND cb = GetDlgItem(dlg, IDC_SPECIAL);
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"(insert special folder...)");
        for (const SpecialFolder& s : kSpecial) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)s.name);
        SendMessageW(cb, CB_SETCURSEL, 0, 0);
        if (p->nameOnly) {
            for (int id : { IDC_LBL_PATH, IDC_PATH, IDC_BROWSE, IDC_LBL_SPECIAL, IDC_SPECIAL })
                ShowWindow(GetDlgItem(dlg, id), SW_HIDE);
        }
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_SPECIAL && HIWORD(wp) == CBN_SELCHANGE) {
            int i = (int)SendDlgItemMessageW(dlg, IDC_SPECIAL, CB_GETCURSEL, 0, 0) - 1;
            if (i >= 0 && i < (int)ARRAYSIZE(kSpecial)) {
                SetDlgItemTextW(dlg, IDC_PATH, kSpecial[i].path);
                if (GetText(GetDlgItem(dlg, IDC_NAME)).empty()) SetDlgItemTextW(dlg, IDC_NAME, kSpecial[i].name);
            }
            return TRUE;
        }
        switch (LOWORD(wp)) {
        case IDC_BROWSE: {
            std::wstring folder;
            if (BrowseFolder(dlg, folder)) {
                SetDlgItemTextW(dlg, IDC_PATH, folder.c_str());
                if (GetText(GetDlgItem(dlg, IDC_NAME)).empty()) {
                    size_t s = folder.find_last_of(L'\\');
                    std::wstring leaf = (s != std::wstring::npos && s + 1 < folder.size()) ? folder.substr(s + 1) : folder;
                    SetDlgItemTextW(dlg, IDC_NAME, leaf.c_str());
                }
            }
            return TRUE;
        }
        case IDOK: {
            EditParam* p = (EditParam*)GetWindowLongPtrW(dlg, DWLP_USER);
            std::wstring name = GetText(GetDlgItem(dlg, IDC_NAME));
            std::wstring path = GetText(GetDlgItem(dlg, IDC_PATH));
            if (name.empty()) {
                MessageBoxW(dlg, L"Please enter a name.", L"Hotline Directory", MB_ICONINFORMATION);
                return TRUE;
            }
            if (!p->nameOnly) {
                while (path.size() > 3 && path.back() == L'\\') path.pop_back();   // keep "C:\"
                if (path.empty()) {
                    MessageBoxW(dlg, L"Please enter a path.", L"Hotline Directory", MB_ICONINFORMATION);
                    return TRUE;
                }
            }
            if (name[0] == L'-') {
                MessageBoxW(dlg, L"The name cannot start with '-'.", L"Hotline Directory", MB_ICONINFORMATION);
                return TRUE;
            }
            p->nd->name = name;
            if (!p->nameOnly) p->nd->path = path;
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
    }
    return FALSE;
}

static bool RunEdit(ND& nd, bool nameOnly, const wchar_t* title) {
    EditParam p = { &nd, nameOnly, title };
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_EDIT), g_hw, EditProc, (LPARAM)&p) == IDOK;
}

// ------------------------------------------------------------------ actions

// Inserts a new node at a sensible position relative to the selection.
static void InsertNew(const ND& nd) {
    HTREEITEM sel = TreeView_GetSelection(g_tree);
    HTREEITEM parent = nullptr, after = TVI_LAST;
    if (sel) {
        if (Data(sel)->kind == Node::Submenu) { parent = sel; after = TVI_LAST; }
        else { parent = TreeView_GetParent(g_tree, sel); after = sel; }
    }
    HTREEITEM h = Ins(parent, after, nd);
    if (parent) TreeView_Expand(g_tree, parent, TVE_EXPAND);
    TreeView_SelectItem(g_tree, h);
}

static void DoAddFolder() {
    ND nd{ Node::Folder, L"", L"" };
    if (RunEdit(nd, false, L"Add folder")) InsertNew(nd);
}

static void DoAddSubmenu() {
    ND nd{ Node::Submenu, L"", L"" };
    if (RunEdit(nd, true, L"Add submenu")) InsertNew(nd);
}

static void DoAddSep() {
    InsertNew(ND{ Node::Sep, L"", L"" });
}

static void DoEdit() {
    HTREEITEM sel = TreeView_GetSelection(g_tree);
    if (!sel) return;
    ND* d = Data(sel);
    if (d->kind == Node::Sep) return;
    ND copy = *d;
    if (RunEdit(copy, d->kind == Node::Submenu, d->kind == Node::Submenu ? L"Edit submenu" : L"Edit folder")) {
        *d = copy;
        Refresh(sel);
    }
}

static void DoRemove() {
    HTREEITEM sel = TreeView_GetSelection(g_tree);
    if (!sel) return;
    if (Data(sel)->kind == Node::Submenu && TreeView_GetChild(g_tree, sel)) {
        if (MessageBoxW(g_hw, L"Remove this submenu and everything in it?", L"Hotline Directory",
                        MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    }
    TreeView_DeleteItem(g_tree, sel);
}

static void DoMoveUp() {
    HTREEITEM sel = TreeView_GetSelection(g_tree);
    if (!sel) return;
    HTREEITEM prev = TreeView_GetPrevSibling(g_tree, sel);
    if (!prev) return;
    HTREEITEM prev2 = TreeView_GetPrevSibling(g_tree, prev);
    MoveItem(sel, TreeView_GetParent(g_tree, sel), prev2 ? prev2 : TVI_FIRST);
}

static void DoMoveDown() {
    HTREEITEM sel = TreeView_GetSelection(g_tree);
    if (!sel) return;
    HTREEITEM next = TreeView_GetNextSibling(g_tree, sel);
    if (!next) return;
    MoveItem(sel, TreeView_GetParent(g_tree, sel), next);
}

static bool PickWincmd(std::wstring& out) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) return false;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    COMDLG_FILTERSPEC filters[] = { { L"Total Commander ini (*.ini)", L"*.ini" }, { L"All files", L"*.*" } };
    dlg->SetFileTypes(2, filters);
    dlg->SetTitle(L"Select wincmd.ini");
    wchar_t appdata[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata))) {
        std::wstring dir = std::wstring(appdata) + L"\\GHISLER";
        IShellItem* folder = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(dir.c_str(), nullptr, IID_PPV_ARGS(&folder))) && folder) {
            dlg->SetFolder(folder);
            folder->Release();
        }
    }
    dlg->SetFileName(L"wincmd.ini");
    bool ok = false;
    if (SUCCEEDED(dlg->Show(g_hw))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR p = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                out = p;
                CoTaskMemFree(p);
                ok = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return ok;
}

static int CountFolders(const std::vector<Node>& v) {
    int n = 0;
    for (const Node& x : v) n += x.kind == Node::Folder ? 1 : x.kind == Node::Submenu ? CountFolders(x.kids) : 0;
    return n;
}

static void DoImport() {
    std::wstring file;
    if (!PickWincmd(file)) return;
    std::vector<Node> items = ReadMenuSection(file, L"DirMenu", true);
    if (items.empty()) {
        MessageBoxW(g_hw, L"No folders found in the [DirMenu] section of that file.", L"Hotline Directory",
                    MB_ICONINFORMATION);
        return;
    }
    int cnt = CountFolders(items);
    std::wstring q = L"Found " + std::to_wstring(cnt) + L" folders.\n\nYes = add them to the end of the current menu\n"
                     L"No = replace the current menu\nCancel = do nothing";
    int r = MessageBoxW(g_hw, q.c_str(), L"Import from Total Commander", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDCANCEL) return;
    if (r == IDNO) TreeView_DeleteAllItems(g_tree);
    FillTree(nullptr, items);
}

// Hotkey control <-> config conversion (the control cannot hold the Win key).
static void ReadHotkeyControl(unsigned& mods, unsigned& vk) {
    LRESULT v = SendDlgItemMessageW(g_hw, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0);
    vk = LOBYTE(v);
    BYTE hm = HIBYTE(v);
    mods = 0;
    if (hm & HOTKEYF_CONTROL) mods |= MODF_CTRL;
    if (hm & HOTKEYF_ALT) mods |= MODF_ALT;
    if (hm & HOTKEYF_SHIFT) mods |= MODF_SHIFT;
    if (!vk) mods = 0;
}

static void WriteHotkeyControl(unsigned mods, unsigned vk) {
    BYTE hm = 0;
    if (mods & MODF_CTRL) hm |= HOTKEYF_CONTROL;
    if (mods & MODF_ALT) hm |= HOTKEYF_ALT;
    if (mods & MODF_SHIFT) hm |= HOTKEYF_SHIFT;
    SendDlgItemMessageW(g_hw, IDC_HOTKEY, HKM_SETHOTKEY, MAKEWORD(vk, hm), 0);
}

static bool Checked(int id) { return IsDlgButtonChecked(g_hw, id) == BST_CHECKED; }

static void LoadControls() {
    CheckDlgButton(g_hw, IDC_CTRL, (g_cfg.mods & MODF_CTRL) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_ALT, (g_cfg.mods & MODF_ALT) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_SHIFT, (g_cfg.mods & MODF_SHIFT) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_WIN, (g_cfg.mods & MODF_WIN) ? BST_CHECKED : BST_UNCHECKED);
    SendDlgItemMessageW(g_hw, IDC_BTNCOMBO, CB_SETCURSEL, g_cfg.button, 0);
    WriteHotkeyControl(g_cfg.hkMods, g_cfg.hkVk);
    CheckDlgButton(g_hw, IDC_EN_EXPL, (g_cfg.enable & EN_EXPLORER) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_EN_TC, (g_cfg.enable & EN_TC) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_EN_DLG, (g_cfg.enable & EN_DIALOGS) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_OUTSIDE, g_cfg.outside ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_PASTE, g_cfg.pasteIntoText ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_ADMIN, g_cfg.runAsAdmin ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(g_hw, IDC_STARTUP, g_cfg.startWithWindows ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemTextW(g_hw, IDC_EXCL, g_cfg.excluded.c_str());
}

static bool DoApply() {
    unsigned mods = 0;
    if (Checked(IDC_CTRL)) mods |= MODF_CTRL;
    if (Checked(IDC_ALT)) mods |= MODF_ALT;
    if (Checked(IDC_SHIFT)) mods |= MODF_SHIFT;
    if (Checked(IDC_WIN)) mods |= MODF_WIN;
    int sel = (int)SendDlgItemMessageW(g_hw, IDC_BTNCOMBO, CB_GETCURSEL, 0, 0);

    unsigned hkMods, hkVk;
    ReadHotkeyControl(hkMods, hkVk);
    if (hkVk == 'D' && hkMods == MODF_CTRL) {
        if (MessageBoxW(g_hw, L"Ctrl+D is used by File Explorer for \"delete\". Use it as hotkey anyway?",
                        L"Hotline Directory", MB_YESNO | MB_ICONWARNING) != IDYES)
            return false;
    }

    Config& c = g_cfg;
    c.mods = mods;
    c.button = sel < 0 ? BTN_MIDDLE : sel;
    c.hkMods = hkMods;
    c.hkVk = hkVk;
    c.enable = (Checked(IDC_EN_EXPL) ? EN_EXPLORER : 0) | (Checked(IDC_EN_TC) ? EN_TC : 0) |
               (Checked(IDC_EN_DLG) ? EN_DIALOGS : 0);
    c.outside = Checked(IDC_OUTSIDE);
    c.pasteIntoText = Checked(IDC_PASTE);
    bool adminTurnedOn = Checked(IDC_ADMIN) && !c.runAsAdmin;
    c.runAsAdmin = Checked(IDC_ADMIN);
    c.startWithWindows = Checked(IDC_STARTUP);
    c.excluded = GetText(GetDlgItem(g_hw, IDC_EXCL));
    c.menu.clear();
    ReadTree(nullptr, c.menu);
    SaveConfig();
    if (!AppApplyConfig())
        MessageBoxW(g_hw, L"The keyboard hotkey could not be registered. It is probably used by another program.",
                    L"Hotline Directory", MB_ICONWARNING);
    if (adminTurnedOn && !AppIsElevated() &&
        MessageBoxW(g_hw, L"Restart now as administrator?", L"Hotline Directory", MB_YESNO | MB_ICONQUESTION) == IDYES) {
        if (AppRelaunchElevated()) AppRequestExit();   // if UAC is declined, keep running as before
    }
    return true;
}

// ------------------------------------------------------------------ drag & drop

static void ClearDropFeedback() {
    TreeView_SetInsertMark(g_tree, nullptr, FALSE);
    TreeView_SelectDropTarget(g_tree, nullptr);
}

static void CalcDrop(POINT pt, HTREEITEM& tgt, int& mode) {
    TVHITTESTINFO h = {};
    h.pt = pt;
    TreeView_HitTest(g_tree, &h);
    tgt = h.hItem;
    mode = DROP_NONE;
    if (!tgt) {
        RECT rc;
        GetClientRect(g_tree, &rc);
        if (pt.x >= 0 && pt.x < rc.right && pt.y >= 0 && pt.y < rc.bottom) {
            tgt = (HTREEITEM)SendMessageW(g_tree, TVM_GETNEXTITEM, TVGN_LASTVISIBLE, 0);
            mode = DROP_ROOT_END;
        }
        return;
    }
    if (tgt == g_dragItem || IsDescendant(g_dragItem, tgt)) { tgt = nullptr; return; }
    RECT r;
    TreeView_GetItemRect(g_tree, tgt, &r, FALSE);
    int rel = (pt.y - r.top) * 100 / max(1, (int)(r.bottom - r.top));
    ND* d = Data(tgt);
    if (d->kind == Node::Submenu) {
        if (rel < 25) mode = DROP_BEFORE;
        else if (rel > 75) mode = (TreeView_GetChild(g_tree, tgt) && (TreeView_GetItemState(g_tree, tgt, TVIS_EXPANDED) & TVIS_EXPANDED))
                                    ? DROP_INTO_FIRST : DROP_AFTER;
        else mode = DROP_INTO_LAST;
    } else {
        mode = rel < 50 ? DROP_BEFORE : DROP_AFTER;
    }
}

static void UpdateDropFeedback(POINT ptTree) {
    HTREEITEM tgt;
    int mode;
    CalcDrop(ptTree, tgt, mode);
    switch (mode) {
    case DROP_BEFORE:
        TreeView_SelectDropTarget(g_tree, nullptr);
        TreeView_SetInsertMark(g_tree, tgt, FALSE);
        break;
    case DROP_AFTER:
    case DROP_INTO_FIRST:
    case DROP_ROOT_END:
        TreeView_SelectDropTarget(g_tree, nullptr);
        TreeView_SetInsertMark(g_tree, tgt, TRUE);
        break;
    case DROP_INTO_LAST:
        TreeView_SetInsertMark(g_tree, nullptr, FALSE);
        TreeView_SelectDropTarget(g_tree, tgt);
        break;
    default:
        ClearDropFeedback();
    }
}

static void EndDrag(bool commit, POINT ptTree) {
    if (!g_drag) return;
    g_drag = false;
    ClearDropFeedback();
    if (GetCapture() == g_hw) ReleaseCapture();
    if (!commit) return;

    HTREEITEM tgt;
    int mode;
    CalcDrop(ptTree, tgt, mode);
    if (mode == DROP_NONE) return;
    HTREEITEM parent = nullptr, after = TVI_LAST;
    switch (mode) {
    case DROP_BEFORE: {
        parent = TreeView_GetParent(g_tree, tgt);
        HTREEITEM prev = TreeView_GetPrevSibling(g_tree, tgt);
        after = prev ? prev : TVI_FIRST;
        break;
    }
    case DROP_AFTER:
        parent = TreeView_GetParent(g_tree, tgt);
        after = tgt;
        break;
    case DROP_INTO_LAST:  parent = tgt; after = TVI_LAST; break;
    case DROP_INTO_FIRST: parent = tgt; after = TVI_FIRST; break;
    case DROP_ROOT_END:   parent = nullptr; after = TVI_LAST; break;
    }
    MoveItem(g_dragItem, parent, after);
}

static POINT ToTree(LPARAM lp) {
    POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
    MapWindowPoints(g_hw, g_tree, &p, 1);
    return p;
}

// ------------------------------------------------------------------ window

static void ApplyFont() {
    if (g_font) DeleteObject(g_font);
    NONCLIENTMETRICSW ncm = { sizeof(ncm) };
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, g_dpi);
    g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    EnumChildWindows(g_hw, [](HWND c, LPARAM) -> BOOL {
        SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
        return TRUE;
    }, 0);
}

static void Layout() {
    RECT rc;
    GetClientRect(g_hw, &rc);
    int W = rc.right, H = rc.bottom;
    int m = S(10), bw = S(130), bh = S(26), gap = S(6);
    int okw = S(80);

    // bottom row
    int by = H - m - bh;
    int x = W - m - okw;
    HDWP dwp = BeginDeferWindowPos(24);
    auto place = [&](int id, int px, int py, int pw, int ph) {
        HWND c = GetDlgItem(g_hw, id);
        dwp = DeferWindowPos(dwp, c, nullptr, px, py, pw, ph, SWP_NOZORDER | SWP_NOACTIVATE);
    };
    place(IDC_APPLY, x, by, okw, bh); x -= okw + gap;
    place(IDCANCEL, x, by, okw, bh); x -= okw + gap;
    place(IDOK, x, by, okw, bh);

    // behavior group
    int g3h = S(190);
    int g3y = by - m - g3h;
    place(IDC_GROUP3, m, g3y, W - 2 * m, g3h);
    int rx = m + S(12), ry = g3y + S(24), rh = S(22), gw = W - 2 * m - S(24);
    place(IDC_EN_EXPL, rx, ry, S(150), rh);
    place(IDC_EN_TC, rx + S(160), ry, S(150), rh);
    place(IDC_EN_DLG, rx + S(320), ry, S(170), rh);
    ry += S(26);
    place(IDC_OUTSIDE, rx, ry, gw, rh);
    ry += S(26);
    place(IDC_PASTE, rx, ry, gw, rh);
    ry += S(26);
    place(IDC_ADMIN, rx, ry, gw, rh);
    ry += S(26);
    place(IDC_STARTUP, rx, ry, gw, rh);
    ry += S(28);
    place(IDC_EXCLLBL, rx, ry + S(3), S(190), rh);
    place(IDC_EXCL, rx + S(195), ry, gw - S(195), S(23));

    // hotkey group
    int g2h = S(60);
    int g2y = g3y - m - g2h;
    place(IDC_GROUP2, m, g2y, W - 2 * m, g2h);
    int hy = g2y + S(25);
    place(IDC_HKLBL, rx, hy + S(3), S(120), rh);
    place(IDC_HOTKEY, rx + S(125), hy, S(200), S(23));
    place(IDC_HKCLEAR, rx + S(335), hy - S(1), S(70), S(25));
    place(IDC_HKHINT, rx + S(415), hy + S(3), gw - S(415), rh);

    // trigger group
    int gh = S(62);
    int gy = g2y - m - gh;
    place(IDC_GROUP, m, gy, W - 2 * m, gh);
    int cy = gy + S(26), cw = S(58), ch = S(22);
    int cx = m + S(12);
    for (int id : { IDC_CTRL, IDC_ALT, IDC_SHIFT, IDC_WIN }) { place(id, cx, cy, cw, ch); cx += cw + S(4); }
    cx += S(20);
    place(IDC_BTNLBL, cx, cy + S(3), S(50), ch);
    cx += S(52);
    place(IDC_BTNCOMBO, cx, cy - S(1), S(100), S(200));

    // tree and buttons
    place(IDC_TREE, m, m, W - 3 * m - bw, gy - 2 * m);
    int bx = W - m - bw, y = m;
    for (int id : { IDC_ADDF, IDC_ADDS, IDC_ADDSEP, IDC_EDITB, IDC_REMOVE, IDC_UP, IDC_DOWN }) {
        place(id, bx, y, bw, bh);
        y += bh + gap;
    }
    place(IDC_IMPORT, bx, y + gap, bw, bh);
    EndDeferWindowPos(dwp);
}

static HWND Child(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD ex = 0) {
    return CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, g_hw,
                           (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
}

static void CreateControls() {
    const DWORD tab = WS_TABSTOP;
    g_tree = Child(WC_TREEVIEWW, L"", tab | WS_BORDER | TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT |
                                         TVS_SHOWSELALWAYS | TVS_INFOTIP, IDC_TREE, WS_EX_CLIENTEDGE);
    SetWindowTheme(g_tree, L"Explorer", nullptr);
    Child(L"BUTTON", L"Add folder...", tab | BS_PUSHBUTTON, IDC_ADDF);
    Child(L"BUTTON", L"Add submenu...", tab | BS_PUSHBUTTON, IDC_ADDS);
    Child(L"BUTTON", L"Add separator", tab | BS_PUSHBUTTON, IDC_ADDSEP);
    Child(L"BUTTON", L"Edit...", tab | BS_PUSHBUTTON, IDC_EDITB);
    Child(L"BUTTON", L"Remove", tab | BS_PUSHBUTTON, IDC_REMOVE);
    Child(L"BUTTON", L"Move up", tab | BS_PUSHBUTTON, IDC_UP);
    Child(L"BUTTON", L"Move down", tab | BS_PUSHBUTTON, IDC_DOWN);
    Child(L"BUTTON", L"Import from TC...", tab | BS_PUSHBUTTON, IDC_IMPORT);

    Child(L"BUTTON", L"Mouse trigger", BS_GROUPBOX, IDC_GROUP);
    Child(L"BUTTON", L"Ctrl", tab | BS_AUTOCHECKBOX, IDC_CTRL);
    Child(L"BUTTON", L"Alt", tab | BS_AUTOCHECKBOX, IDC_ALT);
    Child(L"BUTTON", L"Shift", tab | BS_AUTOCHECKBOX, IDC_SHIFT);
    Child(L"BUTTON", L"Win", tab | BS_AUTOCHECKBOX, IDC_WIN);
    Child(L"STATIC", L"Button:", SS_LEFT, IDC_BTNLBL);
    HWND cb = Child(L"COMBOBOX", L"", tab | CBS_DROPDOWNLIST, IDC_BTNCOMBO);
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"Middle");
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"X1 (back)");
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"X2 (forward)");

    Child(L"BUTTON", L"Keyboard hotkey (optional, off by default)", BS_GROUPBOX, IDC_GROUP2);
    Child(L"STATIC", L"Hotkey:", SS_LEFT, IDC_HKLBL);
    HWND hk = Child(HOTKEY_CLASSW, L"", tab, IDC_HOTKEY, WS_EX_CLIENTEDGE);
    SendMessageW(hk, HKM_SETRULES, HKCOMB_NONE | HKCOMB_S, MAKELPARAM(HOTKEYF_CONTROL | HOTKEYF_ALT, 0));
    Child(L"BUTTON", L"Clear", tab | BS_PUSHBUTTON, IDC_HKCLEAR);
    Child(L"STATIC", L"Acts on the active window.", SS_LEFT, IDC_HKHINT);

    Child(L"BUTTON", L"Behavior", BS_GROUPBOX, IDC_GROUP3);
    Child(L"BUTTON", L"File Explorer", tab | BS_AUTOCHECKBOX, IDC_EN_EXPL);
    Child(L"BUTTON", L"Total Commander", tab | BS_AUTOCHECKBOX, IDC_EN_TC);
    Child(L"BUTTON", L"Open/Save dialogs", tab | BS_AUTOCHECKBOX, IDC_EN_DLG);
    Child(L"BUTTON", L"When not over a folder window, open the chosen folder in a new Explorer window",
          tab | BS_AUTOCHECKBOX, IDC_OUTSIDE);
    Child(L"BUTTON", L"Over a text box, paste the chosen path into it instead of navigating",
          tab | BS_AUTOCHECKBOX, IDC_PASTE);
    Child(L"BUTTON", L"Run as administrator (needed for elevated programs; asks for UAC approval at each start)",
          tab | BS_AUTOCHECKBOX, IDC_ADMIN);
    Child(L"BUTTON", L"Start with Windows", tab | BS_AUTOCHECKBOX, IDC_STARTUP);
    Child(L"STATIC", L"Excluded processes (name.exe; ...):", SS_LEFT, IDC_EXCLLBL);
    Child(L"EDIT", L"", tab | ES_AUTOHSCROLL, IDC_EXCL, WS_EX_CLIENTEDGE);

    Child(L"BUTTON", L"OK", tab | BS_DEFPUSHBUTTON, IDOK);
    Child(L"BUTTON", L"Cancel", tab | BS_PUSHBUTTON, IDCANCEL);
    Child(L"BUTTON", L"Apply", tab | BS_PUSHBUTTON, IDC_APPLY);

    // load model into the controls
    FillTree(nullptr, g_cfg.menu);
    LoadControls();
}

// ------------------------------------------------------------------ dark mode

static bool g_dark = false;
static HBRUSH g_brBack = nullptr, g_brEdit = nullptr;
static const COLORREF DARK_BACK = RGB(32, 32, 32), DARK_EDIT = RGB(48, 48, 48), DARK_TEXT = RGB(235, 235, 235);

static void ApplyTheme() {
    if (!g_hw) return;
    g_dark = ThemeIsDark();
    ThemeApplyTitleBar(g_hw);
    if (g_brBack) DeleteObject(g_brBack);
    if (g_brEdit) DeleteObject(g_brEdit);
    g_brBack = CreateSolidBrush(DARK_BACK);
    g_brEdit = CreateSolidBrush(DARK_EDIT);

    const wchar_t* push = g_dark ? L"DarkMode_Explorer" : nullptr;
    const wchar_t* field = g_dark ? L"DarkMode_CFD" : nullptr;
    for (int id : std::initializer_list<int>{ IDC_ADDF, IDC_ADDS, IDC_ADDSEP, IDC_EDITB, IDC_REMOVE, IDC_UP, IDC_DOWN,
                                              IDC_IMPORT, IDC_APPLY, IDOK, IDCANCEL, IDC_HKCLEAR })
        SetWindowTheme(GetDlgItem(g_hw, id), push, nullptr);
    // Check boxes and group boxes: classic drawing in dark mode, so WM_CTLCOLORSTATIC can set the text color.
    for (int id : { IDC_GROUP, IDC_GROUP2, IDC_GROUP3, IDC_CTRL, IDC_ALT, IDC_SHIFT, IDC_WIN, IDC_EN_EXPL, IDC_EN_TC,
                    IDC_EN_DLG, IDC_OUTSIDE, IDC_PASTE, IDC_ADMIN, IDC_STARTUP }) {
        if (g_dark) SetWindowTheme(GetDlgItem(g_hw, id), L"", L"");
        else SetWindowTheme(GetDlgItem(g_hw, id), nullptr, nullptr);
    }
    for (int id : { IDC_BTNCOMBO, IDC_EXCL, IDC_HOTKEY })
        SetWindowTheme(GetDlgItem(g_hw, id), field, nullptr);
    SetWindowTheme(g_tree, g_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
    TreeView_SetBkColor(g_tree, g_dark ? DARK_EDIT : (COLORREF)-1);
    TreeView_SetTextColor(g_tree, g_dark ? DARK_TEXT : (COLORREF)-1);
    TreeView_SetLineColor(g_tree, g_dark ? RGB(110, 110, 110) : (COLORREF)-1);
    RedrawWindow(g_hw, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void SettingsThemeChanged() { ApplyTheme(); }

void SettingsRefresh() {
    if (!g_hw) return;
    TreeView_DeleteAllItems(g_tree);
    FillTree(nullptr, g_cfg.menu);
    LoadControls();
}

// ------------------------------------------------------------------ "Add current folder" / "Remove current folder"

struct AddParam {
    std::wstring folder, name;
    std::vector<std::wstring> labels;
    std::vector<std::vector<int>> idx;   // index path to each submenu; empty = top level
    int sel = 0;
};

static void CollectSubmenus(const std::vector<Node>& v, std::vector<int>& cur, const std::wstring& prefix, AddParam& p) {
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i].kind != Node::Submenu) continue;
        cur.push_back((int)i);
        std::wstring label = prefix.empty() ? v[i].name : prefix + L" > " + v[i].name;
        p.labels.push_back(label);
        p.idx.push_back(cur);
        CollectSubmenus(v[i].kids, cur, label, p);
        cur.pop_back();
    }
}

static INT_PTR CALLBACK AddProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        AddParam* p = (AddParam*)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        SetDlgItemTextW(dlg, IDC_NAME, p->name.c_str());
        HWND cb = GetDlgItem(dlg, IDC_SUBMENU);
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"(top level)");
        for (const std::wstring& l : p->labels) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)l.c_str());
        SendMessageW(cb, CB_SETCURSEL, 0, 0);
        SendDlgItemMessageW(dlg, IDC_NAME, EM_SETSEL, 0, -1);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            AddParam* p = (AddParam*)GetWindowLongPtrW(dlg, DWLP_USER);
            std::wstring name = GetText(GetDlgItem(dlg, IDC_NAME));
            if (name.empty() || name[0] == L'-') {
                MessageBoxW(dlg, L"Please enter a name (it cannot start with '-').", L"Hotline Directory",
                            MB_ICONINFORMATION);
                return TRUE;
            }
            p->name = name;
            p->sel = (int)SendDlgItemMessageW(dlg, IDC_SUBMENU, CB_GETCURSEL, 0, 0);
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
    }
    return FALSE;
}

void AddCurrentFolderDialog(const std::wstring& folder) {
    if (folder.empty()) return;
    AddParam p;
    p.folder = folder;
    std::wstring leaf = folder;
    while (leaf.size() > 3 && leaf.back() == L'\\') leaf.pop_back();
    size_t s = leaf.find_last_of(L'\\');
    p.name = (s != std::wstring::npos && s + 1 < leaf.size()) ? leaf.substr(s + 1) : leaf;
    std::vector<int> cur;
    CollectSubmenus(g_cfg.menu, cur, L"", p);
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_ADD), nullptr, AddProc, (LPARAM)&p) != IDOK)
        return;

    std::vector<Node>* dst = &g_cfg.menu;
    if (p.sel > 0 && (size_t)p.sel <= p.idx.size()) {
        for (int i : p.idx[p.sel - 1]) dst = &(*dst)[i].kids;
    }
    Node n;
    n.kind = Node::Folder;
    n.name = p.name;
    n.path = folder;
    dst->push_back(std::move(n));
    SaveConfig();
    SettingsRefresh();
}

static bool RemoveFrom(std::vector<Node>& v, const std::wstring& norm) {
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i].kind == Node::Folder && !v[i].path.empty() &&
            !_wcsicmp(NormalizePath(v[i].path).c_str(), norm.c_str())) {
            v.erase(v.begin() + i);
            return true;
        }
        if (v[i].kind == Node::Submenu && RemoveFrom(v[i].kids, norm)) return true;
    }
    return false;
}

void RemoveCurrentFolder(const std::wstring& folder) {
    if (folder.empty()) return;
    if (RemoveFrom(g_cfg.menu, NormalizePath(folder))) {
        SaveConfig();
        SettingsRefresh();
    }
}

static LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_hw = hwnd;
        g_dpi = GetDpiForWindow(hwnd);
        CreateControls();
        ApplyFont();
        Layout();
        ApplyTheme();
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) Layout();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = (MINMAXINFO*)lp;
        mm->ptMinTrackSize.x = S(620);
        mm->ptMinTrackSize.y = S(640);
        return 0;
    }
    case WM_ERASEBKGND:
        if (g_dark) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect((HDC)wp, &rc, g_brBack);
            return 1;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        if (g_dark) {
            HDC dc = (HDC)wp;
            bool field = msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX;
            SetTextColor(dc, DARK_TEXT);
            SetBkColor(dc, field ? DARK_EDIT : DARK_BACK);
            return (LRESULT)(field ? g_brEdit : g_brBack);
        }
        break;
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wp);
        const RECT* r = (const RECT*)lp;
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        ApplyFont();
        Layout();
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_ADDF: DoAddFolder(); break;
        case IDC_ADDS: DoAddSubmenu(); break;
        case IDC_ADDSEP: DoAddSep(); break;
        case IDC_EDITB: DoEdit(); break;
        case IDC_REMOVE: DoRemove(); break;
        case IDC_UP: DoMoveUp(); break;
        case IDC_DOWN: DoMoveDown(); break;
        case IDC_IMPORT: DoImport(); break;
        case IDC_HKCLEAR: SendDlgItemMessageW(hwnd, IDC_HOTKEY, HKM_SETHOTKEY, 0, 0); break;
        case IDC_APPLY: DoApply(); break;
        case IDOK:
            if (DoApply()) DestroyWindow(hwnd);
            break;
        case IDCANCEL:
            if (g_drag) { POINT p = {}; EndDrag(false, p); }   // Esc cancels a drag first
            else DestroyWindow(hwnd);
            break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* nh = (NMHDR*)lp;
        if (nh->idFrom != IDC_TREE) break;
        switch (nh->code) {
        case TVN_BEGINDRAGW: {
            NMTREEVIEWW* tv = (NMTREEVIEWW*)lp;
            g_drag = true;
            g_dragItem = tv->itemNew.hItem;
            TreeView_SelectItem(g_tree, g_dragItem);
            SetCapture(hwnd);
            break;
        }
        case TVN_DELETEITEMW:
            delete (ND*)((NMTREEVIEWW*)lp)->itemOld.lParam;
            break;
        case NM_DBLCLK: {
            HTREEITEM sel = TreeView_GetSelection(g_tree);
            if (sel && Data(sel)->kind == Node::Folder) { DoEdit(); return TRUE; }
            break;
        }
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g_drag) {
            POINT p = ToTree(lp);
            RECT rc;
            GetClientRect(g_tree, &rc);
            if (p.y < S(16)) SendMessageW(g_tree, WM_VSCROLL, SB_LINEUP, 0);
            else if (p.y > rc.bottom - S(16)) SendMessageW(g_tree, WM_VSCROLL, SB_LINEDOWN, 0);
            UpdateDropFeedback(p);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_drag) EndDrag(true, ToTree(lp));
        return 0;
    case WM_CAPTURECHANGED:
        if (g_drag) { POINT p = {}; EndDrag(false, p); }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_font) { DeleteObject(g_font); g_font = nullptr; }
        if (g_brBack) { DeleteObject(g_brBack); g_brBack = nullptr; }
        if (g_brEdit) { DeleteObject(g_brEdit); g_brEdit = nullptr; }
        g_hw = g_tree = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND SettingsWindow() { return g_hw; }

void SettingsShow() {
    if (g_hw) {
        if (IsIconic(g_hw)) ShowWindow(g_hw, SW_RESTORE);
        SetForegroundWindow(g_hw);
        return;
    }
    HINSTANCE hi = GetModuleHandleW(nullptr);
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = SettingsProc;
        wc.hInstance = hi;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"HotlineDirectorySettings";
        wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APP));
        wc.hIconSm = wc.hIcon;
        RegisterClassExW(&wc);
        reg = true;
    }
    int dpi = GetDpiForSystem();
    int w = MulDiv(700, dpi, 96), h = MulDiv(760, dpi, 96);
    HWND hw = CreateWindowExW(WS_EX_CONTROLPARENT, L"HotlineDirectorySettings", L"Hotline Directory - Settings",
                              WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, w, h,
                              nullptr, nullptr, hi, nullptr);
    if (hw) SetForegroundWindow(hw);
}

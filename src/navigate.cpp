#include "navigate.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <exdisp.h>
#include <servprov.h>
#include <shlguid.h>
#include <shlwapi.h>
#include <vector>

#pragma comment(lib, "shlwapi.lib")

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")

// ---------------------------------------------------------------- classify

static bool ClassIs(HWND h, const wchar_t* cls) {
    wchar_t buf[64];
    return GetClassNameW(h, buf, ARRAYSIZE(buf)) && !wcscmp(buf, cls);
}

static BOOL CALLBACK FindDefViewProc(HWND h, LPARAM lp) {
    if (ClassIs(h, L"SHELLDLL_DefView") || ClassIs(h, L"DUIViewWndClassName")) {
        *(bool*)lp = true;
        return FALSE;
    }
    return TRUE;
}

struct IdSearch { int id; HWND found; };

static BOOL CALLBACK FindIdProc(HWND h, LPARAM lp) {
    IdSearch* s = (IdSearch*)lp;
    if (GetDlgCtrlID(h) == s->id) { s->found = h; return FALSE; }
    return TRUE;
}

// Finds a control by ID at any depth (Vista+ dialogs nest most controls).
static HWND FindById(HWND root, int id) {
    IdSearch s = { id, nullptr };
    EnumChildWindows(root, FindIdProc, (LPARAM)&s);
    return s.found;
}

struct EditSearch { HWND edit = nullptr; };

static BOOL CALLBACK FindEditProc(HWND h, LPARAM lp) {
    if (ClassIs(h, L"Edit")) {
        ((EditSearch*)lp)->edit = h;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK FindNamedEditProc(HWND h, LPARAM lp) {
    // Vista+ dialogs: the filename Edit has ID 0x3E9 (the address bar's Edit has 0xA205).
    if (GetDlgCtrlID(h) == 0x3E9 && ClassIs(h, L"Edit")) {
        ((EditSearch*)lp)->edit = h;
        return FALSE;
    }
    return TRUE;
}

// Finds the filename edit box of a standard Open/Save dialog (old or Vista+ style), or null.
static HWND FindFilenameEdit(HWND root) {
    if (HWND combo = FindById(root, 0x47C)) {          // classic: cmb13
        EditSearch es;
        if (ClassIs(combo, L"Edit")) es.edit = combo;
        else EnumChildWindows(combo, FindEditProc, (LPARAM)&es);
        if (es.edit) return es.edit;
    }
    if (HWND e = FindById(root, 0x480)) return e;      // classic: edt1
    EditSearch es;
    EnumChildWindows(root, FindNamedEditProc, (LPARAM)&es);
    return es.edit;
}

static bool IsFileDialog(HWND root) {
    bool found = false;
    EnumChildWindows(root, FindDefViewProc, (LPARAM)&found);
    return found && FindFilenameEdit(root) != nullptr;
}

TargetKind ClassifyWindow(HWND root) {
    wchar_t cls[64];
    if (!GetClassNameW(root, cls, ARRAYSIZE(cls))) return TARGET_NONE;
    if (!wcscmp(cls, L"CabinetWClass") || !wcscmp(cls, L"ExploreWClass")) return TARGET_EXPLORER;
    if (!wcscmp(cls, L"TTOTAL_CMD")) return TARGET_TC;
    if (!wcscmp(cls, L"#32770") && IsFileDialog(root)) return TARGET_DIALOG;
    return TARGET_NONE;
}

// ---------------------------------------------------------------- Explorer

template <class T> static void SafeRelease(T*& p) { if (p) { p->Release(); p = nullptr; } }

// Finds the browser object of the active tab of an Explorer window.
// On success returns wb (AddRef'd) and, if available, sb (AddRef'd, may be null).
static bool FindBrowser(HWND root, IWebBrowser2** wbOut, IShellBrowser** sbOut) {
    IShellWindows* sw = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&sw))) || !sw)
        return false;

    IWebBrowser2* best = nullptr;      // browser of the active (visible) tab
    IShellBrowser* bestSb = nullptr;
    IWebBrowser2* first = nullptr;     // fallback: first browser in this window

    long count = 0;
    sw->get_Count(&count);
    for (long i = 0; i < count; i++) {
        VARIANT v;
        VariantInit(&v);
        v.vt = VT_I4;
        v.lVal = i;
        IDispatch* disp = nullptr;
        if (FAILED(sw->Item(v, &disp)) || !disp) continue;
        IWebBrowser2* wb = nullptr;
        disp->QueryInterface(IID_PPV_ARGS(&wb));
        disp->Release();
        if (!wb) continue;

        SHANDLE_PTR h = 0;
        if (FAILED(wb->get_HWND(&h)) || (HWND)h != root) { wb->Release(); continue; }

        if (!first) { first = wb; first->AddRef(); }

        IServiceProvider* sp = nullptr;
        IShellBrowser* sb = nullptr;
        if (SUCCEEDED(wb->QueryInterface(IID_PPV_ARGS(&sp))) && sp) {
            sp->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&sb));
            sp->Release();
        }
        bool active = false;
        if (sb) {
            HWND tab = nullptr;
            if (SUCCEEDED(sb->GetWindow(&tab)) && tab && IsWindowVisible(tab)) active = true;
        }
        if (active && !best) { best = wb; bestSb = sb; }
        else { SafeRelease(sb); wb->Release(); }
    }
    sw->Release();

    if (best) {
        SafeRelease(first);
        *wbOut = best;
        *sbOut = bestSb;
        return true;
    }
    if (first) {
        *wbOut = first;
        *sbOut = nullptr;
        return true;
    }
    return false;
}

static bool NavExplorer(HWND root, const std::wstring& path) {
    IWebBrowser2* wb = nullptr;
    IShellBrowser* bestSb = nullptr;
    if (!FindBrowser(root, &wb, &bestSb)) return false;
    bool ok = false;
    {
        PIDLIST_ABSOLUTE pidl = nullptr;
        if (bestSb && SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr)) && pidl) {
            ok = SUCCEEDED(bestSb->BrowseObject(pidl, SBSP_SAMEBROWSER | SBSP_ABSOLUTE));
            CoTaskMemFree(pidl);
        }
        if (!ok) {
            VARIANT url;
            VariantInit(&url);
            url.vt = VT_BSTR;
            url.bstrVal = SysAllocString(path.c_str());
            VARIANT empty;
            VariantInit(&empty);
            ok = SUCCEEDED(wb->Navigate2(&url, &empty, &empty, &empty, &empty));
            VariantClear(&url);
        }
    }
    SafeRelease(bestSb);
    SafeRelease(wb);
    return ok;
}

static std::wstring FolderExplorer(HWND root) {
    IWebBrowser2* wb = nullptr;
    IShellBrowser* sb = nullptr;
    if (!FindBrowser(root, &wb, &sb)) return L"";
    std::wstring out;
    BSTR url = nullptr;
    if (SUCCEEDED(wb->get_LocationURL(&url)) && url) {
        wchar_t path[MAX_PATH * 2];
        DWORD n = ARRAYSIZE(path);
        if (SUCCEEDED(PathCreateFromUrlW(url, path, &n, 0))) out = path;
        SysFreeString(url);
    }
    SafeRelease(sb);
    SafeRelease(wb);
    return out;
}

// ---------------------------------------------------------------- Total Commander

static bool NavTotalCommander(HWND root, const std::wstring& path) {
    // WM_COPYDATA, dwData = 'C' + 256*'D'. lpData = "path\r\0flags\0" (ANSI): "left\rright\0flags\0".
    // Flag "S": the first path goes to the source (= active) panel. Verified against TC 7.50.
    BOOL usedDefault = FALSE;
    int len = WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return false;
    std::string a(len - 1, '\0');
    WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1, &a[0], len, "?", &usedDefault);
    if (usedDefault) return false;   // path not representable in the ANSI code page
    a.push_back('\r');   // the CR separator is required, even with a single path
    a.push_back('\0');
    a += "S";
    a.push_back('\0');

    COPYDATASTRUCT cds;
    cds.dwData = 'C' + 256 * 'D';
    cds.cbData = (DWORD)a.size();
    cds.lpData = (PVOID)a.data();
    DWORD_PTR res = 0;
    return SendMessageTimeoutW(root, WM_COPYDATA, 0, (LPARAM)&cds, SMTO_ABORTIFHUNG, 2000, &res) != 0;
}

// ---------------------------------------------------------------- Open/Save dialog

// Vista+ dialogs: type the folder into the address bar's (hidden) Edit and press Enter there.
// This only navigates; the filename box and the Save/Open button are never touched.
static bool NavDialogAddressBar(HWND root, const std::wstring& path) {
    IdSearch s = { 0xA205, nullptr };
    struct Local {
        static BOOL CALLBACK Proc(HWND h, LPARAM lp) {
            IdSearch* s = (IdSearch*)lp;
            if (GetDlgCtrlID(h) == s->id && ClassIs(h, L"Edit")) { s->found = h; return FALSE; }
            return TRUE;
        }
    };
    EnumChildWindows(root, Local::Proc, (LPARAM)&s);
    HWND addr = s.found;
    if (!addr) return false;

    DWORD_PTR r = 0;
    DWORD tid = GetWindowThreadProcessId(root, nullptr);
    DWORD me = GetCurrentThreadId();
    bool attached = AttachThreadInput(me, tid, TRUE) != FALSE;
    if (attached) SetFocus(addr);
    bool ok = SendMessageTimeoutW(addr, WM_SETTEXT, 0, (LPARAM)path.c_str(), SMTO_ABORTIFHUNG, 2000, &r) != 0;
    if (ok) {
        SendMessageTimeoutW(addr, WM_KEYDOWN, VK_RETURN, 0, SMTO_ABORTIFHUNG, 2000, &r);
        SendMessageTimeoutW(addr, WM_KEYUP, VK_RETURN, 0xC0000001, SMTO_ABORTIFHUNG, 2000, &r);
    }
    if (attached) AttachThreadInput(me, tid, FALSE);
    return ok;
}

static bool NavDialog(HWND root, const std::wstring& path) {
    if (NavDialogAddressBar(root, path)) return true;

    // Classic dialogs: put the folder in the filename box and press OK.
    HWND edit = FindFilenameEdit(root);
    HWND ok = GetDlgItem(root, IDOK);
    if (!ok) ok = FindById(root, IDOK);
    if (!edit || !ok) return false;

    // Remember what the user typed so it can be put back afterwards.
    DWORD_PTR r = 0;
    std::wstring saved(1024, L'\0');
    if (SendMessageTimeoutW(edit, WM_GETTEXT, (WPARAM)saved.size(), (LPARAM)&saved[0], SMTO_ABORTIFHUNG, 2000, &r))
        saved.resize(wcslen(saved.c_str()));
    else
        saved.clear();

    // A trailing backslash makes the text unambiguously a folder, so the dialog only navigates
    // and never accepts it as a file name.
    std::wstring target = path;
    if (target.back() != L'\\') target.push_back(L'\\');
    if (!SendMessageTimeoutW(edit, WM_SETTEXT, 0, (LPARAM)target.c_str(), SMTO_ABORTIFHUNG, 2000, &r))
        return false;
    bool sent = SendMessageTimeoutW(root, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), (LPARAM)ok,
                                    SMTO_ABORTIFHUNG, 2000, &r) != 0;

    // Wait (briefly) until the dialog has navigated and cleared the box, then restore the old name.
    for (int i = 0; i < 20 && IsWindow(root); i++) {
        wchar_t cur[8] = {};
        SendMessageTimeoutW(edit, WM_GETTEXT, ARRAYSIZE(cur), (LPARAM)cur, SMTO_ABORTIFHUNG, 200, &r);
        if (cur[0] == L'\0') break;
        Sleep(50);
    }
    if (IsWindow(edit))
        SendMessageTimeoutW(edit, WM_SETTEXT, 0, (LPARAM)saved.c_str(), SMTO_ABORTIFHUNG, 2000, &r);
    return sent;
}

// ---------------------------------------------------------------- current folder

static std::wstring WndText(HWND h) {
    wchar_t b[1024] = {};
    DWORD_PTR r = 0;
    SendMessageTimeoutW(h, WM_GETTEXT, ARRAYSIZE(b), (LPARAM)b, SMTO_ABORTIFHUNG, 300, &r);
    return b;
}

struct TcPanels { std::vector<HWND> paths; };

static BOOL CALLBACK TcPanelProc(HWND h, LPARAM lp) {
    if (ClassIs(h, L"TPathPanel") && IsWindowVisible(h)) ((TcPanels*)lp)->paths.push_back(h);
    return TRUE;
}

static std::wstring FolderTotalCommander(HWND root) {
    // The active panel is the one whose path bar is nearest to the focused list.
    DWORD tid = GetWindowThreadProcessId(root, nullptr);
    GUITHREADINFO gi = { sizeof(gi) };
    if (!GetGUIThreadInfo(tid, &gi) || !gi.hwndFocus) return L"";
    RECT fr;
    GetWindowRect(gi.hwndFocus, &fr);
    int fx = (fr.left + fr.right) / 2, fy = (fr.top + fr.bottom) / 2;
    TcPanels tp;
    EnumChildWindows(root, TcPanelProc, (LPARAM)&tp);
    HWND best = nullptr;
    long bestD = 0x7fffffff;
    for (HWND h : tp.paths) {
        RECT r;
        GetWindowRect(h, &r);
        long dx = fx < r.left ? r.left - fx : fx > r.right ? fx - r.right : 0;
        long dy = fy - r.bottom;
        if (dy < 0) dy = -dy;
        long d = dx * 4 + dy;   // prefer horizontal overlap
        if (d < bestD) { bestD = d; best = h; }
    }
    if (!best) return L"";
    std::wstring t = WndText(best);
    // "e:\Misc\*.*" -> "e:\Misc"
    size_t star = t.rfind(L"\\*");
    if (star != std::wstring::npos) t.resize(star);
    if (t.size() >= 2 && t[1] == L':') return t;
    return L"";
}

struct TbSearch { HWND found = nullptr; };

static BOOL CALLBACK BreadcrumbProc(HWND h, LPARAM lp) {
    if (GetDlgCtrlID(h) == 0x3E9 && ClassIs(h, L"ToolbarWindow32")) {
        ((TbSearch*)lp)->found = h;
        return FALSE;
    }
    return TRUE;
}

static std::wstring FolderDialog(HWND root) {
    TbSearch s;
    EnumChildWindows(root, BreadcrumbProc, (LPARAM)&s);
    if (!s.found) return L"";
    std::wstring t = WndText(s.found);   // e.g. "Address: E:\Misc"
    size_t c = t.find(L": ");
    if (c != std::wstring::npos) t = t.substr(c + 2);
    if (t.size() >= 2 && t[1] == L':') return t;
    return L"";
}

std::wstring GetCurrentFolder(HWND root, TargetKind kind) {
    if (!root || !IsWindow(root)) return L"";
    switch (kind) {
    case TARGET_EXPLORER: return FolderExplorer(root);
    case TARGET_TC:       return FolderTotalCommander(root);
    case TARGET_DIALOG:   return FolderDialog(root);
    default:              return L"";
    }
}

bool OpenInNewExplorer(const std::wstring& path) {
    std::wstring arg = L"\"" + path + L"\"";
    return (INT_PTR)ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL) > 32;
}

// ---------------------------------------------------------------- entry point

bool NavigateTo(HWND root, TargetKind kind, const std::wstring& path) {
    if (!root || !IsWindow(root) || path.empty()) return false;
    switch (kind) {
    case TARGET_EXPLORER: return NavExplorer(root, path);
    case TARGET_TC:       return NavTotalCommander(root, path);
    case TARGET_DIALOG:   return NavDialog(root, path);
    default:              return false;
    }
}

// ---------------------------------------------------------------- text boxes

bool IsTextBox(HWND h) {
    if (!h) return false;
    wchar_t cls[64];
    if (!GetClassNameW(h, cls, ARRAYSIZE(cls))) return false;
    if (_wcsicmp(cls, L"Edit") != 0 && _wcsnicmp(cls, L"RichEdit", 8) != 0) return false;
    LONG_PTR st = GetWindowLongPtrW(h, GWL_STYLE);
    return !(st & (WS_DISABLED | ES_READONLY | ES_PASSWORD));
}

bool PasteIntoTextBox(HWND edit, const std::wstring& text) {
    if (!IsWindow(edit) || text.empty()) return false;
    DWORD_PTR res = 0;
    if (!(GetWindowLongPtrW(edit, GWL_STYLE) & ES_MULTILINE)) {
        // WM_SETTEXT is marshalled across processes and fires EN_CHANGE like typing would.
        if (!SendMessageTimeoutW(edit, WM_SETTEXT, 0, (LPARAM)text.c_str(), SMTO_ABORTIFHUNG, 1000, &res)) return false;
        SendMessageTimeoutW(edit, EM_SETSEL, text.size(), text.size(), SMTO_ABORTIFHUNG, 1000, &res);
        return true;
    }
    // Multi-line box: focus it and type the path at the caret.
    HWND root = GetAncestor(edit, GA_ROOT);
    DWORD tid = GetWindowThreadProcessId(edit, nullptr), me = GetCurrentThreadId();
    SetForegroundWindow(root);
    AttachThreadInput(me, tid, TRUE);
    SetFocus(edit);
    AttachThreadInput(me, tid, FALSE);
    for (int i = 0; i < 25; i++) {   // let go of any modifier still held from the trigger
        if (!((GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_SHIFT) |
               GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000)) break;
        Sleep(20);
    }
    std::vector<INPUT> in;
    for (wchar_t c : text) {
        INPUT k = {};
        k.type = INPUT_KEYBOARD;
        k.ki.wScan = c;
        k.ki.dwFlags = KEYEVENTF_UNICODE;
        in.push_back(k);
        k.ki.dwFlags |= KEYEVENTF_KEYUP;
        in.push_back(k);
    }
    return SendInput((UINT)in.size(), in.data(), sizeof(INPUT)) == in.size();
}

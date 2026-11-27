# Hotline Directory — Specification

A tiny, portable Windows tray utility that brings Total Commander's **Ctrl+D directory hotlist** to every folder window. Press a trigger (default **Ctrl + middle-click**) inside File Explorer, Total Commander or a standard Open/Save dialog. A menu of your own folder shortcuts pops up, and picking one switches *that window* to the chosen folder.

- Working name: **Hotline Directory**. The icon is a pixel-art desktop-monitor icon (64/32/16 px) that the owner will supply later. Use a placeholder `.ico` until then.
- UI language: **English only**.

---

## 1. Hard requirements

| Requirement | Detail |
|---|---|
| Language | **C++ with plain Win32 API.** No MFC, ATL-heavy code, Qt, .NET or other frameworks. COM via raw interfaces is fine. |
| Size and speed | A single small `.exe` (target: under 300 KB), instant start and very low idle CPU/RAM. |
| No dependencies | Statically link the CRT (`/MT` or MinGW `-static`). No installer, no DLLs and no runtime to install. |
| Portable | All settings live in **`HotlineDirectory.ini` in the same folder as the exe**. No registry use, no AppData. |
| Target | Windows 10 and 11, x64. Build as Unicode (`UNICODE`, `_UNICODE`). |
| Single instance | Use a named mutex. If the exe is started again while running, the new copy exits quietly. |
| Paths | **Local folders only.** No network or UNC path support (`\\server\share` is out of scope). |

---

## 2. Build phases

### Phase 1 — Settings window and the basics

Build only what is needed to test that the program works end to end. Stop after Phase 1 so the owner can test.

1. Project skeleton and build: a `CMakeLists.txt` or `build.bat` (MSVC preferred, MinGW-w64 also OK), a resource file, the placeholder icon, and an app manifest with **PerMonitorV2 DPI awareness** and **Common Controls v6**.
2. Single-instance mutex.
3. Tray icon with a right-click menu containing **Settings…**, **Pause** (toggle with checkmark) and **Exit**.
4. INI load and save next to the exe (see §5).
5. Global trigger: **Ctrl + middle-click** through a low-level mouse hook (see §4.1).
6. Popup folder menu: plain text, multi-level submenus and separators (see §3).
7. Folder switching in:
   - File Explorer (including Windows 11 tabs: switch the *active* tab)
   - Total Commander
   - Standard Open/Save dialogs
8. **Settings window** (see §6), with at minimum:
   - a tree view of the menu with **drag-and-drop** reordering, including moving items into and out of submenus
   - Add folder / Add submenu / Add separator / Edit / Remove
   - a trigger setting (change the mouse trigger)
   - OK / Cancel / Apply, which save to the INI

### Phase 2 — Everything else

Build these after the owner has approved Phase 1, in roughly this order:

1. Number keys 1–9 in the menu (§3.2)
2. Checkmark on the current folder (§3.3)
3. Bottom menu items: Add current folder… / Remove current folder / Configure… (§3.4)
4. Recent folders submenu (§3.5)
5. Shift+click copies the path (§3.6)
6. Keep the typed filename in Save dialogs (§4.4)
7. Path variables: environment variables and the exe drive (§5.3)
8. Special folders available in Settings (§6)
9. Per-target enable checkboxes and the exclusion list (§4.5)
10. Optional keyboard hotkey trigger (§4.2)
11. "Open outside folder windows" option (§4.6)
12. Left-click on the tray icon shows the folder menu (§7)
13. Start with Windows (§7)
14. Auto-reload of the INI when it is edited by hand (§5.4)
15. Import from Total Commander's `wincmd.ini` (§6)
16. Light/dark theme following Windows (§8)
17. Full high-DPI polish (§8)

---

## 3. The folder menu

### 3.1 Look

- Native Win32 popup menu (`TrackPopupMenu`), shown at the mouse cursor.
- **Plain text only. No icons.**
- **No underlined accelerator letters.** Escape any `&` in user names as `&&`.
- Multi-level submenus and separators, in the same style as Total Commander's Ctrl+D menu.

### 3.2 Number keys 1–9 (Phase 2)

- The first 9 items at each menu level show a number prefix: `1  Downloads`, `2  Music`, … `9  …`.
- Items from position 10 onward show a small neutral marker instead of a number (for example `·`), so the text stays aligned. These items have **no keyboard shortcut**.
- Pressing a digit **1–9** while the menu is open activates that item immediately:
  - a folder item → navigate to it
  - a submenu item → open the submenu, which has its **own** 1–9 numbering
  - Example: trigger → `1` opens the "Cloud" submenu → `2` opens the second folder inside it.
- Separators are not counted. Only selectable items get numbers.
- Do **not** use `&` mnemonics for this, because that underlines the digit. Handle `WM_MENUCHAR` in the owner window and return `MAKELRESULT(index, MNC_EXECUTE)`. Map the digit to the item's position among the selectable items.
- To give a folder a particular number, the user drags it to that position in Settings.

### 3.3 Current-folder checkmark (Phase 2)

The item whose path equals the folder of the target window gets a checkmark, like "Torrents" in the TC menu. Compare normalised paths case-insensitively, after expanding variables and removing any trailing backslash.

### 3.4 Fixed items at the bottom (Phase 2)

These come after a separator:

- **Add current folder…** opens a small dialog that asks for a name (prefilled with the folder name) and which submenu to put it in. The new item is saved to the INI.
- **Remove current folder** is enabled only if the current folder exists in the menu. It removes that item.
- **Configure…** opens the Settings window.

### 3.5 Recent folders (Phase 2)

An automatic submenu **Recent** that lists the last 10 folders jumped to with Hotline Directory. The newest is on top and there are no duplicates. It is stored in the INI `[Recent]` section.

### 3.6 Modifier clicks on items (Phase 2)

- **Shift + click** (or Shift + Enter, or Shift + digit) on a folder item copies its expanded path to the clipboard instead of navigating.
- Ctrl+click to open in a new window is **not** wanted for now.

---

## 4. Triggering and navigation

### 4.1 Mouse trigger

- A low-level mouse hook (`WH_MOUSE_LL`) runs on a dedicated thread with its own message loop.
- The default trigger is **Ctrl + middle button**. It can be changed in Settings to a combination of modifiers (Ctrl, Alt, Shift, Win or none) plus a button (Middle, X1 or X2).
- When the trigger fires and the window under the cursor (`WindowFromPoint` → `GetAncestor(GA_ROOT)`) is a supported, enabled and non-excluded target:
  - **swallow** both the button-down and button-up events, so the target app never sees the click
  - post a message to the main thread and return immediately
- **Never** do slow work inside the hook callback, because Windows removes hooks that time out.
- In every other case, pass the event through untouched.
- When the program is paused, the hook passes everything through.

### 4.2 Keyboard hotkey (Phase 2)

- Optional extra trigger through `RegisterHotKey`. **Off by default.** The user picks the key combination in Settings with a hotkey control.
- Warn in Settings if the user picks Ctrl+D, because Explorer uses it for "delete".
- The hotkey acts on the foreground window. The menu opens at the cursor position, or at the window's centre if the cursor is outside the window.

### 4.3 Detecting the target window

| Target | How to recognise it |
|---|---|
| File Explorer | Root window class `CabinetWClass` (also `ExploreWClass`) |
| Total Commander | Root window class `TTOTAL_CMD` |
| Open/Save dialog | Root window class `#32770` that contains a `DirectUIHWND` / `SHELLDLL_DefView`, or the classic file-dialog controls. Make sure it is a file dialog and not just any dialog. |

### 4.4 Switching folders

- **File Explorer**
  - Enumerate `IShellWindows` and find the `IWebBrowser2` whose `HWND` matches.
  - On Windows 11 with tabs, several tabs share one top-level HWND. Pick the **active tab** by getting `IShellBrowser` through `IServiceProvider` (`SID_STopLevelBrowser`), calling `IShellBrowser::GetWindow`, and choosing the visible `ShellTabWindowClass` child.
  - Navigate with `IShellBrowser::BrowseObject` (preferred) or `IWebBrowser2::Navigate2`.
- **Total Commander**
  - Send `WM_COPYDATA` with the documented "CD" command so the **active panel** changes.
  - Verify the exact `dwData` value and string format (ANSI vs. Unicode/UTF-8 variant, the `\r` separator and the source/target flags) against Total Commander's own help or the Ghisler forum before you implement it.
- **Open/Save dialog**
  - Save the current text of the filename edit box (`cmb13` / `edt1`, ID `0x47C`).
  - Put the target folder path in it and press Enter (`IDOK`). The dialog then changes folder.
  - **Phase 2:** restore the saved filename afterwards, so a typed Save name survives.
  - Make the folder change itself work in Phase 1.

### 4.5 Enable/disable and exclusions (Phase 2)

- Settings has checkboxes for **File Explorer**, **Total Commander** and **Open/Save dialogs**. All three are on by default.
- An **exclusion list** of process names (for example `game.exe`). The trigger is ignored entirely over windows of those processes, and the click passes through normally.

### 4.6 Trigger outside folder windows (Phase 2)

- Setting **"When not over a folder window, open the chosen folder in a new Explorer window"**. **Off by default.**
- When it is off and the trigger is used over a non-supported window, nothing happens and the click passes through.

### 4.7 Elevation

Windows UIPI blocks a normal-integrity process from hooking or driving an elevated window, for example Total Commander run as admin. Document this in the README. Do not auto-elevate.

---

## 5. INI file — `HotlineDirectory.ini`

### 5.1 General

- Located next to the exe. Find it with `GetModuleFileNameW`.
- Read and write it with `GetPrivateProfileStringW` / `WritePrivateProfileStringW`.
- Create the file as **UTF-16 LE with a BOM** so non-ASCII folder names (å, ä, ö) work.
- If the file is missing, create it with defaults and an empty menu.

### 5.2 Format

Use the same layout as Total Commander's `[DirMenu]`, which makes import trivial.

```ini
[Settings]
TriggerModifiers=Ctrl          ; Ctrl, Alt, Shift, Win, combined with + ; or None
TriggerButton=Middle           ; Middle, X1, X2
Hotkey=                        ; empty = off, e.g. Ctrl+Alt+J
EnableExplorer=1
EnableTotalCommander=1
EnableDialogs=1
OpenOutsideFolderWindows=0
Excluded=                      ; semicolon-separated process names
StartWithWindows=0
Paused=0

[Menu]
menu1=Misc
cmd1=E:\Misc
menu2=-Cloud                   ; "-Name" starts a submenu
menu3=Dropbox
cmd3=%USERPROFILE%\Dropbox
menu4=--                       ; "--" ends the current submenu
menu5=-                        ; "-" alone is a separator
menu6=Music
cmd6=%HD_DRIVE%\Music

[Recent]
1=E:\Download
2=...
```

### 5.3 Path variables (Phase 2)

- Expand environment variables with `ExpandEnvironmentStringsW`, for example `%USERPROFILE%` or `%APPDATA%`.
- `%HD_DRIVE%` expands to the drive the exe runs from (for example `E:`). Shortcuts then keep working from a USB stick even if the drive letter changes.
- Special shell folders are stored as `::{CLSID}` or `shell:` names and handled by the navigation code. Examples: This PC, Recycle Bin, Desktop, Documents, Downloads.

### 5.4 Auto-reload (Phase 2)

- Watch the exe folder with `ReadDirectoryChangesW` or `FindFirstChangeNotificationW`.
- When the INI is changed by hand, reload it after a short debounce of about 300 ms.
- Ignore changes that the program itself just wrote.

---

## 6. Settings window

- Opened from the tray menu **Settings…**, and from the folder menu **Configure…** in Phase 2.
- A plain Win32 dialog using Common Controls v6.
- **Menu tree:** a TreeView that shows submenus, folders and separators, with full **drag-and-drop**:
  - reorder items
  - move items into and out of submenus
  - show a clear insertion mark
- Buttons: **Add folder…** (with a Browse button using `IFileOpenDialog` and `FOS_PICKFOLDERS`), **Add submenu**, **Add separator**, **Edit**, **Remove**, **Move up/down**.
- Edit fields: the name, and the path (variables allowed).
- Phase 2 additions:
  - an "Insert special folder" dropdown with Desktop, Documents, Downloads, This PC and Recycle Bin. These are **not** added to the menu by default.
  - **Import from Total Commander…**: browse to `wincmd.ini` (try `%APPDATA%\GHISLER\wincmd.ini` first), read `[DirMenu]` and append its items, or replace the menu after asking.
- Options area (Phase 1 needs only the trigger part):
  - mouse trigger: modifier checkboxes + button dropdown
  - keyboard hotkey: hotkey control, off by default (Phase 2)
  - enable checkboxes for Explorer, TC and dialogs (Phase 2)
  - exclusion list (Phase 2)
  - "Open outside folder windows" (Phase 2)
  - "Start with Windows" (Phase 2)
- OK / Cancel / Apply. Changes take effect immediately after Apply/OK, without a restart.
- The window must be resizable and DPI-aware.

---

## 7. Tray icon

- **Right-click** opens a menu with **Settings…**, **Pause** (checkmark when paused), a separator and **Exit**.
- **Left-click** (Phase 2) shows the folder menu at the cursor. The chosen folder opens in a **new Explorer window**.
- The tooltip reads "Hotline Directory", or "Hotline Directory (paused)" when paused.
- Survive Explorer restarts by re-adding the icon on the `TaskbarCreated` message.
- **Start with Windows** (Phase 2):
  - a checkbox that creates or removes a `.lnk` to the exe in the user's Startup folder (`FOLDERID_Startup`), using `IShellLinkW`
  - no registry use
  - if the exe has moved, update the shortcut on startup when the option is on

---

## 8. Look and feel (Phase 2)

- **Light/dark theme:** follow the Windows app theme.
  - Menus: use the uxtheme `SetPreferredAppMode` / `AllowDarkModeForWindow` approach.
  - Settings window: use `DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE)`.
  - Re-apply when `WM_SETTINGCHANGE` reports an `ImmersiveColorSet` change.
- **High DPI:** PerMonitorV2 awareness, icons loaded for the current DPI, and the Settings layout scaled on `WM_DPICHANGED`.

---

## 9. Code guidelines

- Keep it small and readable, split into a few focused source files. A suggested layout:

```
src/
  main.cpp          WinMain, single instance, message loop
  tray.cpp/.h       tray icon and tray menu
  hook.cpp/.h       mouse hook thread, trigger detection
  menu.cpp/.h       building/showing the folder menu, WM_MENUCHAR numbering
  navigate.cpp/.h   Explorer / Total Commander / dialog navigation
  config.cpp/.h     INI model, load/save, path expansion
  settings.cpp/.h   Settings dialog, tree view drag-and-drop
res/
  app.rc, app.manifest, app.ico, resource.h
```

- Error handling: never crash the target app. If navigation fails, fail silently, or show a short tray balloon in debug builds.
- No telemetry and no network access.
- Write a short `README.md` covering how to build, how to use the program, the INI format and the elevation caveat.

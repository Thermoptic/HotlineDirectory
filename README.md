# Hotline Directory

A tiny portable tray utility that brings Total Commander's Ctrl+D directory hotlist to File Explorer,
Total Commander and standard Open/Save dialogs. Press **Ctrl + middle-click** inside one of them, pick a
folder, and that window switches to it.

Status: Phases 1 and 2 of SPEC.md are implemented.

## Build

Requires MSVC (Build Tools 2022 or Visual Studio), x64.

```
build.bat
```

Output: `build\HotlineDirectory.exe` (static CRT, no dependencies).

## Use

- Run the exe. A tray icon appears. Right-click it for **Settings...**, **Pause** and **Exit**.
  Left-click shows the folder menu; the chosen folder opens in a new Explorer window.
- Ctrl + middle-click over a supported window shows your folder menu at the cursor.
  - Keys **1-9** pick the first nine items of a menu level (submenus have their own numbering).
  - **Shift + click / Enter / digit** copies the folder path to the clipboard instead of navigating.
  - The current folder has a checkmark. **Add current folder...** / **Remove current folder** edit the menu,
    **Recent** lists the last 10 jumps, **Configure...** opens Settings.
- **Settings**: tree of the menu with drag-and-drop (drop on the top/bottom edge of an item to place it
  before/after, in the middle of a submenu to move it inside). *Add* inserts after the selected item, or
  at the end of the selected submenu. The folder dialog has an "insert special folder" list (Desktop,
  Documents, Downloads, This PC, Recycle Bin). *Import from TC...* reads `[DirMenu]` from `wincmd.ini`.
  Other options: mouse trigger (modifiers + Middle/X1/X2), optional keyboard hotkey, which targets are enabled,
  excluded processes, "open outside folder windows" and "Start with Windows" (a shortcut in the Startup folder).
- Editing `HotlineDirectory.ini` by hand is picked up automatically.
- The look follows the Windows light/dark app setting.

## Paths

`%HD_DRIVE%` (drive of the exe), environment variables like `%USERPROFILE%`, `shell:Desktop`,
`shell:Personal`, `shell:Downloads` and `::{CLSID}` special folders can be used in paths.

## INI (`HotlineDirectory.ini`, next to the exe, UTF-16 LE)

```ini
[Settings]
TriggerModifiers=Ctrl
TriggerButton=Middle
Hotkey=
EnableExplorer=1
EnableTotalCommander=1
EnableDialogs=1
OpenOutsideFolderWindows=0
Excluded=
StartWithWindows=0
Paused=0

[Menu]
menu1=Misc
cmd1=E:\Misc
menu2=-Cloud
menu3=Dropbox
cmd3=%USERPROFILE%\Dropbox
menu4=--
menu5=-
menu6=Music
cmd6=%HD_DRIVE%\Music

[Recent]
1=E:\Download
```

`-Name` starts a submenu, `--` ends it, `-` alone is a separator. `Excluded` is a semicolon-separated
list of process names. `Hotkey` looks like `Ctrl+Alt+J`.

## Elevation caveat

Windows UIPI stops a normal-integrity process from hooking or driving elevated windows (for example Total
Commander run as administrator). Hotline Directory does not auto-elevate; run it elevated too if you need that.

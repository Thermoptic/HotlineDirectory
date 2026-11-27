# Hotline Directory

A tiny portable tray utility that brings Total Commander's Ctrl+D directory hotlist to File Explorer,
Total Commander and standard Open/Save dialogs. Press **Ctrl + middle-click** inside one of them, pick a
folder, and that window switches to it.

Status: **Phase 1** (see SPEC.md).

## Build

Requires MSVC (Build Tools 2022 or Visual Studio), x64.

```
build.bat
```

Output: `build\HotlineDirectory.exe` (static CRT, no dependencies).

## Use

- Run the exe. A tray icon appears. Right-click it for **Settings...**, **Pause** and **Exit**.
- Ctrl + middle-click over a supported window shows your folder menu at the cursor.
- **Settings**: tree of the menu with drag-and-drop (drop on the top/bottom edge of an item to place it
  before/after, in the middle of a submenu to move it inside). *Add* inserts after the selected item, or
  at the end of the selected submenu. Trigger = modifiers + button (Middle, X1, X2).

## INI (`HotlineDirectory.ini`, next to the exe, UTF-16 LE)

```ini
[Settings]
TriggerModifiers=Ctrl
TriggerButton=Middle
Paused=0

[Menu]
menu1=Misc
cmd1=E:\Misc
menu2=-Cloud
menu3=Dropbox
cmd3=C:\Users\me\Dropbox
menu4=--
menu5=-
```

`-Name` starts a submenu, `--` ends it, `-` alone is a separator.

## Elevation caveat

Windows UIPI stops a normal-integrity process from hooking or driving elevated windows (for example Total
Commander run as administrator). Hotline Directory does not auto-elevate; run it elevated too if you need that.

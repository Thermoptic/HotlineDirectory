<p align="center">
  <img src="Icons/bubblegum_ikoner/bubblegum_64x64_4x.png" alt="Hotline Directory icon" width="192" style="image-rendering: pixelated;">
</p>

<h1 align="center">Hotline Directory</h1>

<p align="center"><em>Your folder shortcuts, one middle-click away. In every folder window you own.</em></p>

---

## What is this?

Hotline Directory is a tiny, portable Windows tray utility that takes Total Commander's beloved
**Ctrl+D directory hotlist** and makes it available everywhere else.

Hold **Ctrl**, middle-click inside File Explorer, Total Commander or a standard Open/Save dialog, and a menu
of *your own* folders appears under the cursor. Pick one and *that window* jumps there. No new window, no
extra dialog, no ceremony. The menu is plain native Win32, so it feels like Windows, only faster.

It is a single `.exe` of roughly 260 KB. No installer, no runtime, no registry, no AppData, no telemetry, no
network access. It keeps one INI file next to itself and otherwise minds its own business. Delete the
folder and it is gone. Revolutionary, we know.

## Who is it for?

- **Total Commander refugees** who have to spend part of the day in Explorer and still press Ctrl+D out of
  habit (and delete something instead).
- **Keyboard-and-mouse power users** with a mental map of fifty project folders and zero patience for
  clicking through `D:\Stuff\Old\Stuff (2)\Final\Final_v3`.
- **Anyone who lives in Save As dialogs.** You know the one. You have opened it eleven times today and
  navigated to the same folder eleven times.
- **People who run from a USB stick** and want shortcuts that survive a drive letter changing its mind.
- **Minimalists** who read "tiny, portable, no dependencies" and felt something.

If you already navigate flawlessly with the address bar and never touch the mouse, you are the exception,
and we respect you from a safe distance.

## Features

### The folder menu
- Native popup menu at the cursor, plain text, **multi-level submenus** and separators, in the style of
  Total Commander's Ctrl+D menu. No icons, no underlined mnemonics, no opinions.
- **Number keys 1-9** pick the first nine items of any menu level. Submenus have their own numbering, so
  trigger, `3`, `2` takes you to the second folder inside the third entry, all without touching the mouse
  again. Items beyond nine get a neutral marker instead of a number, because there is no key `10`.
- **Checkmark on the current folder**, so you can see where you already are (a surprisingly useful hint).
- **Recent** submenu with the last 10 folders you jumped to, newest first, no duplicates.
- **Add current folder...** (name and target submenu) and **Remove current folder** straight from the menu,
  plus **Configure...** to open Settings.
- **Shift + click / Enter / digit** copies the folder path to the clipboard instead of navigating.

### Where it works
- **File Explorer**, including **Windows 11 tabs**: it switches the *active* tab, not whichever one it
  happened to like better.
- **Total Commander**: changes the **active panel**.
- **Open/Save dialogs**: jumps to the folder through the dialog's address bar. It never presses Save or
  Open, and whatever filename you typed stays exactly where you left it.
- Optionally over *any* window: the chosen folder opens in a new Explorer window.
- Per-target on/off switches and an **exclusion list** of process names (for the game that really, really
  wants your middle button).

### Triggers
- **Mouse trigger**: Ctrl + middle button by default. Configurable to any combination of Ctrl, Alt, Shift
  and Win with Middle, X1 or X2. The click is swallowed, so the target application never sees it.
- **Optional keyboard hotkey** (off by default) for the active window. Settings warns you if you pick Ctrl+D,
  because Explorer would like to delete things with it.
- **Tray icon**: left-click shows the menu (the folder opens in a new Explorer window), right-click gives
  Settings, Pause and Exit. Survives Explorer restarts.

### Settings
- **Tree editor** with full **drag-and-drop**: reorder, move items in and out of submenus, with a clear
  insertion mark. Add folder (with a proper folder browser), add submenu, add separator, edit, remove, move
  up/down.
- **Special folders** on tap: Desktop, Documents, Downloads, This PC and Recycle Bin.
- **Import from Total Commander**: reads the `[DirMenu]` section of your `wincmd.ini`, strips the `cd`
  commands and accelerator markers, and appends or replaces your menu. Years of curated folders, forty
  seconds of effort.
- Resizable, **per-monitor DPI aware**, and **light/dark** according to your Windows setting.
- OK / Cancel / Apply. Changes take effect immediately, no restart.

### Portability and housekeeping
- **Fully portable**: everything lives in `HotlineDirectory.ini` next to the exe (UTF-16, so å, ä and ö
  are welcome). Single instance via a named mutex.
- **Path variables**: environment variables such as `%USERPROFILE%`, and `%HD_DRIVE%` for the drive the exe
  runs from.
- **Auto-reload**: edit the INI by hand and the changes are picked up after a short debounce.
- **Start with Windows** via a shortcut in your Startup folder. No registry involved.
- Local folders only. Network paths are deliberately out of scope.

## Build

Requires MSVC (Build Tools 2022 or Visual Studio), x64. Plain C++ and the Win32 API, statically linked CRT,
zero third-party code.

```
build.bat
```

Output: `build\HotlineDirectory.exe`.

## Usage in 30 seconds

1. Run the exe. A tray icon appears.
2. Right-click it, choose **Settings...**, add a few folders (or **Import from TC...**), press OK.
3. Ctrl + middle-click inside Explorer, Total Commander or a Save As dialog. Pick a folder.
4. Enjoy having ten fewer clicks per day. Spend them wisely.

In Settings, *Add* inserts after the selected item, or at the end of the selected submenu. Drop an item on
the top or bottom edge of another to place it before or after, or in the middle of a submenu to move it
inside.

## INI file

`HotlineDirectory.ini`, next to the exe. The `[Menu]` section uses the same layout as Total Commander's
`[DirMenu]`.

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

- `-Name` starts a submenu, `--` ends it, `-` on its own is a separator.
- `TriggerModifiers`: `Ctrl`, `Alt`, `Shift`, `Win`, combined with `+`, or `None`.
- `Hotkey`: for example `Ctrl+Alt+J`. Empty means off.
- `Excluded`: semicolon-separated process names, for example `game.exe;other.exe`.
- Paths may use `%HD_DRIVE%`, environment variables, `shell:Desktop`, `shell:Personal`,
  `shell:Downloads` and `::{CLSID}` special folders.

## Known limitations

- **Elevation.** Windows UIPI stops a normal-integrity process from hooking or driving elevated windows,
  for example a Total Commander started as administrator. Hotline Directory does not auto-elevate. Run it
  elevated too if you need that, and accept the consequences of your choices.
- **Total Commander** is driven through its `WM_COPYDATA` "CD" command, which is not officially documented.
  It has been verified against Total Commander 7.50; newer versions should behave, but no promises are made
  on behalf of Mr. Ghisler.
- Some applications draw their own non-standard file dialogs. Those are not recognised, and the program
  leaves them alone rather than guessing.
- Windows themes are followed on a best-effort basis. Dark mode relies on undocumented Windows hooks, and
  the small edit dialogs stay light.

## License

[MIT](LICENSE). Do what you like with it, just keep the copyright notice.

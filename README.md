<p align="center">
  <img src="Icons/bubblegum_ikoner/bubblegum_64x64_4x.png" alt="Hotline Directory icon" width="192" style="image-rendering: pixelated;">
</p>

<h1 align="center">Hotline Directory</h1>

<p align="center">
  <a href="https://github.com/Thermoptic/HotlineDirectory/releases/latest"><img src="https://img.shields.io/github/v/release/Thermoptic/HotlineDirectory?label=Latest%20Version&labelColor=2B2A5A&color=F290C4&style=flat-square" alt="Latest Version"></a>
  <a href="https://github.com/Thermoptic/HotlineDirectory/releases"><img src="https://img.shields.io/github/downloads/Thermoptic/HotlineDirectory/total?label=Downloads&labelColor=2B2A5A&color=F290C4&style=flat-square" alt="Downloads"></a>
</p>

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

- **Folder hotlist menu**: A native popup menu appears at the cursor with your own folders. Plain text, no icons, no opinions.
- **Multi-level submenus and separators**: Organise folders into nested submenus, Total Commander style. Group them any way your brain prefers.
- **Number keys 1-9**: Pick one of the first nine items on any menu level with a single keypress. Submenus are numbered separately, so trigger, `3`, `2` reaches the second folder in the third entry.
- **Current folder checkmark**: The folder you are already in is marked in the menu. A small hint that saves a surprising number of pointless jumps.
- **Recent folders**: A submenu lists the last 10 folders you jumped to, newest first and without duplicates.
- **Add and remove current folder**: Add the folder you are standing in (with a name and target submenu), or remove it, straight from the menu. No trip to Settings required.
- **Copy path to clipboard**: Shift + click, Enter or a digit copies the folder path instead of navigating there.
- **File Explorer support**: Switches the folder of the Explorer window you clicked in. On Windows 11 it changes the active tab, not a random one.
- **Total Commander support**: Changes the active panel of Total Commander.
- **Open/Save dialog support**: Jumps to the folder through the dialog's address bar. It never presses Save or Open, and the filename you typed stays untouched.
- **Paste into text boxes**: Ctrl + middle-click over a text box (an installer's "Destination folder" field, say) and the chosen path is pasted into it instead of navigating. It replaces the contents of single-line boxes and inserts at the caret in multi-line ones. Switch it off in Settings if you prefer.
- **Open outside folder windows**: Optionally works over any window and opens the chosen folder in a new Explorer window.
- **Per-target switches**: Enable or disable Explorer, Total Commander and dialog support individually.
- **Exclusion list**: Name processes that should never trigger the menu, such as the game that really wants your middle button.
- **Configurable mouse trigger**: Ctrl + middle button by default, or any mix of Ctrl, Alt, Shift and Win with Middle, X1 or X2. The click is swallowed, so the target application never sees it.
- **Optional keyboard hotkey**: A global hotkey that shows the menu for the active window, off by default. Settings warns you if you pick Ctrl+D, which Explorer uses to delete things.
- **Tray icon**: Left-click shows the menu, right-click offers Settings, Pause and Exit. It reappears by itself after Explorer restarts.
- **Pause**: Switch the trigger off temporarily without quitting the program.
- **Tabbed Settings**: A light, tidy window with Menu, Trigger and Behavior tabs. On the Menu tab you select an item and edit its name and path in an inspector panel, while a live preview shows what the real menu will look like.
- **Tree editor**: Edit the whole menu as a tree in a resizable Settings window. Add folders, submenus and separators, edit, remove, and move items up or down.
- **Drag and drop reordering**: Drag items to reorder them or move them in and out of submenus, with a clear insertion mark.
- **Folder browser**: Pick folders with the standard Windows folder dialog instead of typing paths by hand.
- **Special folders**: Add Desktop, Documents, Downloads, This PC and Recycle Bin from a drop-down list.
- **Import from Total Commander**: Reads the `[DirMenu]` section of your `wincmd.ini`, cleans up `cd` commands and accelerator markers, and appends or replaces your menu.
- **Per-monitor DPI awareness**: Stays sharp on mixed-DPI multi-monitor setups.
- **Light and dark mode**: Follows your Windows theme setting.
- **Instant apply**: OK, Cancel and Apply work as expected, and changes take effect without a restart.
- **Fully portable**: Everything lives in `HotlineDirectory.ini` next to the exe. No registry, no AppData, no installer.
- **Unicode INI file**: The settings are stored as UTF-16, so å, ä, ö and friends are welcome in folder names.
- **Path variables**: Use environment variables like `%USERPROFILE%`, or `%HD_DRIVE%` for the drive the exe runs from. Ideal for USB sticks whose drive letters change their mind.
- **Auto-reload**: Edit the INI file by hand and the changes are picked up after a short debounce.
- **Run as administrator**: Optional setting that restarts the program elevated, so it also works over elevated windows such as installers or programs started as administrator. Windows asks for UAC approval at each start, and if you decline, the program simply keeps running as a normal user.
- **Start with Windows**: Optional startup shortcut in your Startup folder, no registry involved.
- **Single instance**: A second launch does not create a second tray icon.
- **Tiny footprint**: One exe of roughly 260 KB, plain Win32 and a static CRT. No runtime, no telemetry, no network access.
- **Local folders only**: Network paths are deliberately out of scope.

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
PasteIntoTextFields=1
RunAsAdministrator=0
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
  for example a Total Commander started as administrator. Hotline Directory runs as a normal user unless
  you tick **Run as administrator** in Settings (or start it elevated yourself). Then it works over elevated
  windows too, at the price of a UAC prompt at each start.
- **Total Commander** is driven through its `WM_COPYDATA` "CD" command, which is not officially documented.
  It has been verified against Total Commander 7.50; newer versions should behave, but no promises are made
  on behalf of Mr. Ghisler.
- Pasting works with standard Win32 Edit and RichEdit boxes, which covers most installers and classic dialogs.
  Text fields drawn by browsers, WPF, WinForms-style custom controls and the like are not recognised.
- Some applications draw their own non-standard file dialogs. Those are not recognised, and the program
  leaves them alone rather than guessing.
- Windows themes are followed on a best-effort basis. Dark mode relies on undocumented Windows hooks, and
  the small edit dialogs stay light.

## License

[MIT](LICENSE). Do what you like with it, just keep the copyright notice.

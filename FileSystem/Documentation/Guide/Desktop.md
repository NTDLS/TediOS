# Desktop

`desktop` starts the desktop: icons on the background, and a taskbar with the Task button, a button for each form,
shortcuts and a clock. Its settings are files in `AppData\Desktop`, next to the directory `Apps` it was started from (`C:\AppData\Desktop`
for `C:\Apps\Desktop.bxe`), otherwise on `C:`. The directory `AppData` of the source goes to the CD and the USB stick, and
`install` copies it, only the files that are not there yet: once installed they are yours to change.

| | |
|---|---|
| `AppData\Desktop\Contents` | Everything in it is an icon on the desktop. |
| `AppData\Desktop\Menu` | Everything in it is an item of the Task menu, a directory is a submenu, also in directories (8 deep). |
| `AppData\Desktop\Taskbar` | Everything in it is an icon on the taskbar, beside the clock. |
| `AppData\Desktop\Layout.yaml` | Where each icon is. Desktop writes it. |
| `AppData\Desktop\Settings.yaml` | The color and the size of the desktop, and the [volume](#volume). |

The color is red, green and blue, each from `00` to `FF`, in quotes because `#` starts a comment. Desktop sees a change within two seconds:

```yaml
color: "#306080"
```

Shortcuts are displayed without `.lnk`, on the desktop and in [Explore](Applications.md#explore), which can change it in its View menu. With this
they have the whole name of their file, and not the one that they say:

```yaml
showShortcutExtensions: true
```

The [Preferences](#preferences) form changes the color, and the size of the screen.

The size is in the same file, as the width and the height in pixels. A change that you make in the file counts the next time that Desktop starts:
*End Session*, *Exit* in the Task menu, then `desktop`.

```yaml
resolution: 1600x1200
```

When the screen does not have this size, the desktop gets the largest one that fits in it, and says so in the console. `vidtest modes` lists the sizes
that the screen has. Without the setting, or when it can not be read, it is 1024 x 768. A size with 16 bits per pixel is a lot slower than one with 32.
An installed system keeps its own `Settings.yaml`, so add the line there.

## Preferences

*Preferences...* is in the Task menu, and in the menu of the right button where the desktop is empty. *Apply* and *OK* change everything at once, in all open forms.

| Tab | What is on it |
|---|---|
| Appearance | The [theme](Themes.md), a color of your own for title bars and what is selected, the color of the desktop, and the [font](../Libraries/Fonts.md) of all forms with its size |
| Display | The sizes that the screen has |
| Mouse | The time between the clicks of a double click, with a place to try it, and the lines that a step of the wheel scrolls |
| Clock | How the time and the date are displayed, with 9:05 on March 25 as the example, the time zone, and the summer time |

A color is one of the squares, or typed like `#306080`.

After another size of the screen, a question asks whether to keep it: without a click on *Keep* in 15 seconds the old one comes back, for when the new one can not be seen.
The applications keep running. Forms that would be off the screen move back onto it, and so do icons. `Layout.yaml` keeps the old places of the icons, for when the
larger size comes back.

The color and the size of the desktop are in `AppData\Desktop\Settings.yaml`, and the rest is in `System\Preferences.yaml`, for [all applications](../API/Preferences.md). Only the lines
that change are written, so your comments in them stay. On the CD nothing can be saved.

## Shortcuts

A shortcut is a text file with the extension `.lnk`, in YAML or JSON, that Desktop and Explore open (with
the library [FileTools](../Libraries/FileTools.md)):

```yaml
name: Computer          # What is displayed. Without it: the name of the file, without .lnk.
application: explore    # Needed. A name found like the shell finds it (PATH, .bxe added), or a complete path.
arguments: C:\Files     # For the application.
directory: C:\Files     # Its current directory. Without it: the one of Desktop.
icon: Computer          # An icon of System\Icons by its name, or the path of a PNG file.
```

`icon: Computer` is `System\Icons\Computer_32.png` on the desktop and `Computer_16.png` in the menu: the name is
without the size. On the taskbar it is the one of 24 pixels, or the one of 32 made smaller. An icon in a directory of `System\Icons` has that directory before it: `icon: Games\Dice`. The path of a PNG file, complete or next to the shortcut like `icon: Mine.png`, is one picture, made as large
as needed. Without an icon, or when it is not there, a shortcut displays `Form`.

A shortcut can also be for a file or a directory, which opens like it was double-clicked itself:

```yaml
file: C:\Files\Notes.txt
```

To make one, drag something with the right button to the desktop or in Explore, and choose *Create shortcut here*.

A shortcut is read again each time it is opened, so a change works at once. One that can not be read, or names nothing to open,
still displays, and says what is wrong when it is opened.

## What else can be there

These directories can have more than shortcuts:

| | Icon | Opens |
|---|---|---|
| A directory | `Folder` | Explore, in that directory. In the menu it is a submenu. |
| An application, `*.bxe` | `Form` | The application. |
| Any other file | `Document` | The application for its extension, see [Associations](../Libraries/Associations.md). |

Directories come first, then everything by the name that is displayed.

The right button on an icon of the desktop displays the same menu as in Explore: *Open* does the same as a double click, *Open with* has the applications for the
file, and *Open with...* any other one, see [Associations](../Libraries/Associations.md). For a shortcut that is the `.lnk` file itself, so Notepad edits it.
The menu also cuts, copies, pastes, renames, deletes and zips, and *Copy name* and *Copy path* put the name of the file or its complete path on the clipboard as text. F2, Del, Ctrl+X, Ctrl+C, Ctrl+V and
Ctrl+Shift+C work without it. Where there is no icon, the menu has *Paste* and *New directory*, for that place.

## The desktop

The icons are on a grid of cells of 88 by 84 pixels, in columns from the top left. A double click or Enter opens one.
An icon dragged with the mouse goes to the cell under its middle when it is released; an icon that was there swaps
with it. Escape while dragging puts it back.

Files can be dragged between the desktop and Explore. That moves them, with Ctrl it copies, and with the right button a menu asks. On a directory they go into it. A new
icon gets the place where it was dropped. `Layout.yaml` keeps the cell of each icon by the name of its file:

```yaml
icons:
  - file: "Computer.lnk"
    column: 2
    row: 3
```

A file that is not in it gets the first free cell, down the first column and then the next, and is added. A cell that
is off the screen at a smaller resolution is given again. Desktop looks at Contents twice a second, so a file that is
copied there, renamed or deleted displays at once; F5 reads everything again.

## The Task menu

Pressing Task opens the shortcuts of Menu, then `Run...` to start an application by its name, `Preferences...`, and
[`End Session`](#ending-the-session). One click on an item opens it. A directory opens its submenu when the mouse is on it,
on a click, or with the right arrow; the left arrow or Escape closes it again.
Pressing Task again closes the menu. Desktop reads the files of Menu when it starts, so that the menu opens at once, and looks every 2 seconds whether they
have changed.

The Windows key opens the menu from any form, with its first item selected for the arrow keys and Enter. Pressed again, it closes the menu.
It works when it is released, and not together with another key.

The taskbar has a button for each form of the applications that Desktop started, and of those that they started, like from
the command line of Cmd. A click activates the form, minimizes it when it is active, and displays it again when it is minimized.
A button is as wide as its title, up to 180 pixels. Without room for all of them the widest ones get smaller first.

The clock displays the time like `shortTime` in [`System\Preferences.yaml`](../API/Preferences.md), and follows a change within a second.

At the left of the clock is the [volume](#volume), and then the shortcuts of `AppData\Desktop\Taskbar`, up to 16, in the order of their names. One click opens one. Desktop looks at the
directory every second, so a shortcut that is copied there or deleted displays at once. Task Manager comes with TediOS.

### Ending the session

*End Session* in the Task menu opens a form with three buttons. Each asks *Yes* or *No* first, and Esc closes the form.

| Button | What it does |
|---|---|
| *Exit* | Ends Desktop and goes back to the shell. The applications on it are closed at once: changes that are not saved are lost |
| *Restart* | Restarts the system |
| *Shutdown* | Turns the system off |

Before *Restart* and *Shutdown*, every form is asked to close, so Notepad asks about changes that are not saved. After 15 seconds, the system
[goes on anyway](../Kernel/HyperV.md#shutting-down).

### Volume

The loudspeaker on the taskbar has more waves when it is louder, and a cross when the sound is off. The wheel over it changes the volume. A click opens a slider and
*Mute*, and another one, Esc or a click elsewhere closes them. Moving the slider turns the sound on again.

This is the volume of the whole system, the one that `play volume` changes too. Desktop writes it to `Settings.yaml` when it has changed, as `volume` and `muted`, and sets it when
it starts. Where the sound goes is in [Sound](../API/Sound.md).

Ctrl+C does not end Desktop. Alt+F1 goes to the shell, and `switch` there comes back.

What ships in `AppData\Desktop\Menu`, from `FileSystem\AppData` of the source: Cmd, Explore and Notepad, Task Manager, `Accessories` with Calculator, Clock, ImageView, [MarkDown](Applications.md#markdown), ModelView, Paint and [Player](Applications.md#player), `Games` with
all the [games](Applications.md#games) and Cube, `Tools` with [SQL Studio](Applications.md#sqlstudio), [Startup](Applications.md#startup) and [Visual Dev](VisualDev.md), and `Tests` with the form test and the 3D demo.

## The code

`Source/Apps/Desktop/Source`: `Shortcut.cpp` reads the directories and the settings,
`Background.cpp` has the icons (`IconView`), `Taskbar.cpp` the taskbar and its menu, `Volume.cpp` the volume, `EndSession.cpp` the form that exits, restarts or shuts down, `Display.cpp` the form for the size of the screen. Shortcuts, the menu for files and dragging them
are in the library [FileTools](../Libraries/FileTools.md). The submenus and the pictures of
menu items are in the Forms library: `ContextMenu::AddSubMenu()` and `MenuItem::SetImage()`.

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `CELL_WIDTH`, `CELL_HEIGHT` | `Background.cpp` | 88, 84 | The size of the place of an icon |
| `CHECK_INTERVAL` | `Background.cpp` | 500 | Milliseconds between looking at Contents |
| `TASKBAR_HEIGHT` | `Desktop.h` | 34 | Pixels |
| `KEEP_SECONDS` | `Display.cpp` | 15 | Seconds until the old size comes back |
| `MAX_TASK_BUTTONS` | `Desktop.h` | 32 | Buttons of forms |
| `MAX_BUTTON_WIDTH`, `BUTTON_PADDING` | `Taskbar.cpp` | 180, 10 | Pixels of the widest button of a form, and beside its title |
| `MENU_INTERVAL` | `Taskbar.cpp` | 2000 | Milliseconds between looking at Menu |
| `MAX_SHORTCUTS` | `Desktop.h` | 16 | Shortcuts on the taskbar |
| `TASKBAR_ICON_SIZE`, `SHORTCUT_WIDTH` | `Taskbar.cpp` | 24, 32 | Pixels of an icon on the taskbar, and of its button |
| `MAX_MENU_DEPTH` | `Desktop.h` | 8 | Directories in directories in the Task menu |
| `MAX_PROCESSES` | `Desktop.h` | 32 | Applications that Desktop started and that still run |

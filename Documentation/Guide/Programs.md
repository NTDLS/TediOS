# Programs

Every program that comes with TediOS. The source of each is in `Source\Apps\<Name>`, and is also an example.

## On the desktop

These need the desktop: start them from its Task menu, with *Run...*, or from *Cmd*.

| Program | What it is | Its source shows |
|---|---|---|
| `desktop` | [The desktop](Desktop.md) itself, started from the shell | A taskbar, icons on a grid, `YAML` settings |
| `explore [folder]` | File manager | Tree and list, drag and drop, associations, zip files |
| `notepad [file]` | Text editor | `TextEditor`, menus with shortcuts, saving safely |
| `imageview [file]` | Shows PNG and BMP pictures | `ImageBox`, full screen views |
| `modelview [file]` | Shows 3D models, from OBJ files | Loading a [Mesh](../Libraries/Game3D.md#mesh), dragging it around |
| `paint [file]` | Picture editor | Drawing in an `Image`, custom controls, undo |
| `cmd` | The shell in a window | `ConsoleView` |
| `calc` | Calculator for whole numbers | Many buttons with one handler, keys of the form |
| `clock` | Clock with hands | A small custom control, a timer |
| `taskman` | [Task Manager](#taskman) | `ListView`, `LineChart`, programs and CPUs |
| `racer` | [Car race](#racer) | 3D with SSE2 on all CPUs, pictures made by the program |
| `minesweeper [number]` | [Game](#games) | Rules apart from the drawing, a control that draws cells |
| `solitaire [number]` | [Game](#games) | Dragging with the mouse, a sprite sheet, undo |
| `snake` | [Game](#games) | Smooth movement with a [GameView](../Libraries/Game.md) |
| `maze [number]` | [Game](#games) | Drawing with rays, held keys, mouse look, several CPUs |
| `freecell`, `cruel`, `spider`, `tripeaks`, `tutstomb` `[number]` | [Card games](#games) | The [Cards library](../Libraries/Cards.md) |
| `blackjack` | [Game](#games) | Cards without the library |
| `chess` | [Game](#games) | An opponent that thinks in a thread of its own |
| `lifegenesis` | [Game](#games) | A board game for two or against the computer |
| `rattlerrace` | [Game](#games) | Snakes that the computer moves |
| `cube` | A cube that turns | The smallest [Game3D](../Libraries/Game3D.md) program |
| `demo3d` | Objects that turn, to walk around in | [Game3D](../Libraries/Game3D.md) |
| `formtest [picture]` | Tests the Forms library | Every control and dialog |

### explore

The disks and folders in a tree, the selected folder in a list.

| Input | What it does |
|---|---|
| Enter, a double click | Opens. Programs start next to it, other files open in the program that [Associations.yaml](../Libraries/Associations.md) has for them |
| Backspace | Goes up |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy and paste |
| Del, F2, F5 | Delete, rename, refresh |
| Ctrl+click, Shift+click, Ctrl+A | Select more than one, in the list and in the tree |
| Dragging | Moves on the same disk, copies to another one. Ctrl copies, Shift moves, the right button asks. The status bar says what a drop does |

*Extract here* unpacks the selected zip files into the folder they are in, and *Add to zip* makes one of what is selected. *Open with* has
the other programs for a file.

### notepad

The keys are those of [TextEditor](../Controls/TextEditor.md), and F1 lists them. Ctrl+N, Ctrl+O and Ctrl+S for files, Ctrl+F and F3 to
find, Ctrl+H to replace all, Ctrl+G to go to a line, Ctrl+L for line numbers. Files keep their line breaks, CR LF or LF. A file can be
up to 8 MB (`NOTEPAD_MAX_FILE_SIZE`).

### imageview

The picture is fitted to the window. Left and Right go through the other pictures of the folder, `+`, `-` and the wheel zoom, `1` is the
actual size, `F` fits it again, and the mouse drags it. Ctrl+E edits it in Paint, and ImageView shows the new picture when you come back.

### modelview

Shows OBJ files, which nearly every 3D program can save. Without a file it starts with the models in `AppData\ModelView`: a duck, a knot, a
rocket and a teapot. A picture next to the model with the same name, like `Rocket.png` for `Rocket.obj`, is drawn on it.

| Input | What it does |
|---|---|
| Dragging | Turns the model |
| The wheel, Up, Down | Zooms |
| Left, Right | The other models of the folder |
| Space | Starts and stops the turning |
| P | The picture on it, or one color. *View* has four colors |
| Home | From the front again |
| Ctrl+O | Opens another file |

### paint

Pencil, eraser, line, rectangle, ellipse, fill and a color picker, five line widths, undo and redo. The left button draws with the first
color and the right button with the second, which is also the one of the eraser. The palette and the picker set the first color with the
left button and the second with the right one. The last color of the palette is transparent. Shift makes squares, circles and straight
lines, and Esc stops what is being drawn. *Edit*, *Picture size* makes the picture larger or cuts it off. It saves PNG and BMP files.

It keeps up to 100 steps to undo (`DRAWING_MAX_STEPS`), in at most 32 MB (`DRAWING_UNDO_SIZE`).

### taskman

The programs that run, with their CPU time and memory, and charts of the CPU and the memory. A click on the head of a column sorts by it.

| Input | What it does |
|---|---|
| *Bring to front*, a double click, Enter | Shows the window of the program, also when it is minimized |
| *End task*, Del | Ends the program, after a question. What it did not save is lost |
| *View* | One chart for each CPU instead of one for all, programs without a window, and how often it looks |

The kernel, the shell and the desktop can not be ended. The settings are in `AppData\TaskMan\Settings.yaml`.

### racer

A race against up to seven cars, on three tracks: Lakeside in the morning, Red Canyon at sunset, and Midnight City with headlights. The title has the track, how good the others are, the laps and the
number of cars. It needs a CPU with SSE2, and is best with four CPUs.

| Input | What it does |
|---|---|
| Up, W | Faster |
| Down, S | Brakes, and goes back when the car stands |
| Left, Right, A, D | Steer |
| Space | The hand brake, to slide around a curve |
| R | Back on the road |
| C | The next of four cameras |
| M | The mirror on or off |
| F | Frames per second, and how long a picture takes |
| P, Esc | Pause |

Close behind another car there is less wind, and that helps to pass it. *View* has four sizes of the picture, for slower computers. There are no picture files: the program makes the cars, the tracks and everything on them when it
starts. The best lap of each track is in `AppData\Racer\Settings.yaml`.

### Games

F2 starts a new game in all of them. With a number, Minesweeper, Maze and the card games always start with the same game. High scores and settings are
in `AppData\<game>\Settings.yaml`.

| Game | How to play |
|---|---|
| Minesweeper | The left button opens a cell, the right one sets a flag, and a click on a number opens the cells around it when it has all its flags. The arrows, Space and F do the same. The first cell is never a mine |
| Solitaire | Klondike, with one or three cards. Drag the cards, double click one to put it on its suit, and click the stock or press Space for the next. Ctrl+Z takes back any number of moves, up to 1000 |
| Snake | The arrows or W A S D. Space makes a pause. A star after every fifth apple gives more points, but goes away. Three speeds, with or without walls |
| Maze | Find the key, then the exit. W A S D walk, the mouse or the arrows turn, a click or Space shoots, M is the map. Esc makes a pause and gives the pointer back. Every level is larger and has more monsters |
| FreeCell | All cards are open. Four free cells hold one card each. The numbers 1 to 32000 are the games of the FreeCell of Windows |
| Cruel | Put cards on the next higher one of the same suit. *Deal again* gathers the columns when nothing fits |
| Spider | Ten columns with two decks, in one, two or four suits. A whole suit from the king to the ace leaves the table |
| TriPeaks | Take cards that are one higher or lower than the open one. A long row of them gives more points |
| Tut's Tomb | Take two cards of the pyramid that make 13. A king goes alone |
| Blackjack | Up to 21 against the dealer. Split, double, and a coach that says what is best |
| Chess | Against the computer or for two. All rules, with taking moves back |
| Life Genesis | The game of life for two: each turn, add a cell of yours and take one of the other away. Who has none left loses |
| Rattler Race | Eat all apples of the room and leave through the door, between the other snakes and the balls. Three lives |

### cmd

All commands of [the shell](Shell.md) work, and so do the programs that it starts. A program with windows opens next to it, and the
prompt comes back at once. A program that uses graphics, like `edit`, gets the whole screen, and the desktop comes back when it ends.
Alt+F1 comes back before that, and Enter in Cmd shows the program again. The scroll bar, the wheel and Shift+Page Up show the last 500
lines that scrolled off. `exit` closes the window.

## The whole screen

They draw the screen themselves, with the [UI library](../Libraries/UI.md), and run from the shell. On the desktop they run from *Cmd*.

| Program | What it is | Its source shows |
|---|---|---|
| `fileman [folder]` | File manager, laid out like Explorer | `Canvas`, `Dialogs` |
| `edit [file]` | Text editor in the spirit of the Edit of MS-DOS | A large program without forms |
| `vidtest [width height]`, `vidtest modes` | Test picture, what keyboard and mouse do, speed with `S` | [Graphics](../API/Graphics.md) and [Mouse](../API/Mouse.md) |
| `wintest` | Tests the desktops of the kernel with plain windows | [Windows without the library](../API/Desktop.md) |

### fileman

Click, Ctrl+click and Shift+click select, a double click opens. Drag files onto a folder: on the same disk that moves them, to another
disk it copies them. Ctrl copies, Shift moves, and the right button asks. Enter opens, Backspace goes up, Tab switches between the tree
and the list, Ctrl+C, Ctrl+X and Ctrl+V copy, cut and paste, Del deletes, F2 renames, F7 makes a folder, F5 reads everything again, and
Esc exits. A letter goes to the next name that starts with it. Other files than programs open in `edit`.

### edit

Alt with the underlined letter, or F10, opens the menus. The keys to select, cut, copy, paste and undo are those of `notepad`. Ctrl+F
finds, F3 finds the next, Ctrl+H replaces, Ctrl+G goes to a line. Ctrl+N, Ctrl+O and Ctrl+S for files. Alt+X exits, and asks first if
there are changes. F1 lists the keys.

## Files and disks

| Program | What it is | Its source shows |
|---|---|---|
| `diskman` | Formats disks. **Erases them** | [Physical disks](../API/Disks.md) |
| `install [disk]` | Puts TediOS on a disk, see [Installing](Installing.md#on-a-hard-disk) | Copying folders, the boot loader |
| `zip [-y] <zip file> <file or folder>...` | Makes a zip file, with everything in the folders. `-y` replaces an existing one | [The Zip library](../Libraries/Zip.md) |
| `unzip [-l] [-t] [-y] <zip file> [folder]` | Extracts one. `-l` only lists, `-t` only tests, `-y` replaces files | The Zip library |
| `sha1 <text>` | The SHA1 hash of a text | A very small program |
| `hashcol [-t threads] <text>` | Searches for a text with the same SHA1 hash, on every CPU | [Threads](../API/Threads.md) |
| `datatest [file] [path]` | Tests the JSON, YAML and XML readers, or shows what is in a file | [The Data library](../Libraries/Data.md) |

## The network

| Program | What it is | Its source shows |
|---|---|---|
| `ipconfig` | Shows the card and the addresses | [Network](../API/Network.md) |
| `ipconfig /renew` | Asks DHCP for an address | |
| `ipconfig /static ip [mask [gateway [dns]]]` | Sets a fixed address, until TediOS starts again. Put it in `AUTOEXEC.BAT` to keep it | |
| `ping <name> [count]` | Sends pings, 4 if not given. 0 goes on until Ctrl+C | `Network::Ping()` |
| `fetch http://name[:port]/path [file]` | Gets a page over HTTP, and shows or saves it. No HTTPS | `TcpConnection` |
| `ntptime [server]` | Asks a time server for the time, `pool.ntp.org` if not given | `UdpSocket` |
| `fileserv [port] [password]` | Lets other computers manage the files, up to 8 at once. Port 2424 if not given | [Packets](../Libraries/Packets.md), see the [protocol](../Protocols/FileServ-Protocol.md) |
| `comrecv [name]` | Receives a file over a serial port | [Serial ports](../API/SerialPort.md), see the [protocol](../Protocols/Serial-Transfer.md) |

## Names

A program has the name of its folder. `.BXE` (binary executable) is the extension of TediOS programs. Only the kernel is `KERNEL.BIN`,
since the boot loader loads it and it is not a program.

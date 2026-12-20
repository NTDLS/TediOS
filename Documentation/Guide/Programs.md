# Programs

Every program that comes with TediOS. The source of each is in `Source\Apps\<Name>`, and is also an example.

## On the desktop

These need the desktop: start them from its Task menu, with *Run...*, or from *Cmd*. *About* in the *Help* menu has the version.

| Program | What it is | Its source shows |
|---|---|---|
| `desktop` | [The desktop](Desktop.md) itself, started from the shell | A taskbar, icons on a grid, `YAML` settings |
| `explore [folder]` | File manager | Tree and list, drag and drop, associations, zip files |
| `browser [address or file]` | [Web browser](#browser), HTTP only | Threads that load, a layout of its own, forms inside a page |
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
| A click on a folder in the tree | Shows it in the list. The `+`, or a double click, opens it in the tree |
| Backspace | Goes up |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy and paste |
| Del, F2, F5 | Delete, rename, refresh |
| Ctrl+click, Shift+click, Ctrl+A | Select more than one, in the list and in the tree |
| Dragging | Moves on the same disk, copies to another one. Ctrl copies, Shift moves, the right button asks. The status bar says what a drop does |

*Extract here* unpacks the selected zip files into the folder they are in, and *Add to zip* makes one of what is selected. *Open with* has
the other programs for a file.

### browser

Shows web pages over HTTP, and `html` files from the disk. Type an address, or words to search for. **There is no HTTPS yet**: most large sites
need it, and the browser says so when one does.

It shows headings, lists, tables, links, forms (`GET` and `POST`), PNG and BMP pictures, and simple style sheets: colors, sizes, margins,
borders and alignment. There are no scripts, no cookies, no JPEG or GIF pictures, and only the one font of TediOS. Other files are saved, in
`AppData\Browser\Downloads` unless you choose another place.

| Keys | |
|---|---|
| Ctrl+L | To the address |
| Alt+Left, Alt+Right, Backspace | Back, forward, back |
| F5, Esc | Load the page again, stop |
| Alt+Home | The home page |
| Ctrl+D, Ctrl+B, Ctrl+H | Add a bookmark, show them all, the history |
| Ctrl+O, Ctrl+S, Ctrl+U | Open a file, save the page, show its source |

Everything is in `AppData\Browser`: `Settings.yaml`, `Bookmarks.yaml`, `History.yaml` and `Start.html`, the home page.

| Setting | Default | Meaning |
|---|---|---|
| `home` | `Start.html` | A file in that folder, or an address |
| `search` | `http://frogfind.com/?q=%s` | Where words are looked up. `%s` is replaced by them, `""` turns it off |
| `pictures`, `styles` | `true` | What it loads. The *View* menu changes it until the browser is closed |
| `history` | 200 | How many pages it remembers, 0 for none |
| `downloads` | `Downloads` | A folder in that folder, or a complete path |

A page of the web can not link to files of this computer or load them.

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
number of cars. It is best with four CPUs.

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
| `vidtest [width height]`, `vidtest modes` | Test picture, what keyboard and mouse do, speed with `S`, about with `A` | [Graphics](../API/Graphics.md) and [Mouse](../API/Mouse.md) |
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
| `scandisk [-t] [drive]` | [Checks a disk](#scandisk) for problems | A full screen in text mode, reading the [blocks of a disk](../Kernel/SFS-Format.md) |
| `defrag [-t] [drive]` | [Puts the pieces of files together](#defrag) | Moving blocks [without risk](../Kernel/SFS-Format.md#moving-files) |
| `install [disk]` | Puts TediOS on a disk, see [Installing](Installing.md#on-a-hard-disk) | Copying folders, the boot loader |
| `zip [-y] <zip file> <file or folder>...` | Makes a zip file, with everything in the folders. `-y` replaces an existing one | [The Zip library](../Libraries/Zip.md) |
| `unzip [-l] [-t] [-y] <zip file> [folder]` | Extracts one. `-l` only lists, `-t` only tests, `-y` replaces files | The Zip library |
| `sha1 <text>` | The SHA1 hash of a text | A very small program |
| `hashcol [-t threads] <text>` | Searches for a text with the same SHA1 hash, on every CPU | [Threads](../API/Threads.md) |
| `datatest [file] [path]` | Tests the JSON, YAML and XML readers, `setjmp()`, and copying and deleting folders, or shows what is in a file | [The Data library](../Libraries/Data.md) |

### scandisk

Checks the file system of a disk and repairs it: `scandisk D:`, or without a drive that of the current folder. It looks like the ScanDisk of
MS-DOS, and also runs in a Cmd window.

| Area | What it checks | The repair |
|---|---|---|
| Superblock | The signature, checksum, sizes and places | Writes it again |
| Block map | The area of the kernel is marked as not available, and no other blocks are | Marks them as they should be |
| Folder structure | Names, attributes, and two files with the same name | A valid name, or one like `File~1.txt` |
| | The blocks of each file and folder: an end, no circle, no free or bad blocks, and as many as its size needs | Ends it after the last good block, and makes the size fit |
| Lost and cross-linked blocks | Blocks that two files have | The second file gets a copy. A folder keeps its blocks, and the other is cut off before them |
| | Blocks in use that no file has | Saves them as `Found\File1.chk` and so on, or makes them free |
| Surface scan | Only if you choose it: reads every block of the disk | What can still be read moves to another block, and the bad one is not used any more |

Left, Right and Tab choose a button and Enter presses it, or type its first letter. Escape leaves. *Details* shows the numbers of the disk and
every problem. *Fix* shows the problems one by one, with what ScanDisk can do about each. *All* repairs the others without asking, and saves the lost blocks.

| Option | What it does |
|---|---|
| `-t` | Prints the result instead, for batch files |
| `-f` | With `-t`: repairs everything, and saves the lost blocks |
| `-s` | With `-t`: also does the surface scan |

The exit code is 0 without problems or if all were repaired, 1 if there are problems left, and 2 if the disk could not be checked.

- **A repair makes the disk usable again, but can not bring back data that is gone.** A file that was cut off is shorter, and of two cross-linked
  files one usually has the wrong contents. Look at the files that it names, and in the folder `Found`.
- Other programs can go on using the disk during a check. When one of them writes to it, the check waits until it is done and starts again. It
  gives up after a minute. Repairs are only possible while no program has a file on the disk open.
- A disk whose superblock is damaged has no drive letter. Give any letter that does not exist: if ScanDisk finds such a disk, it offers to make
  the superblock again.
- Bad blocks in the map or at the start of the root folder can not be repaired, those have a fixed place. Save the files on another disk.

### defrag

A file gets the blocks that are free when it is written, so on a disk that has been in use for a while it can be in pieces. Reading it then
takes longer. `defrag D:` puts the pieces together, or without a drive it does the disk of the current folder. It looks like the Defrag of MS-DOS 6, with a map
of the disk in which you see the blocks move. It also runs in a Cmd window.

| Method | What it does |
|---|---|
| Full Optimization | First the folders, then every file in one piece, without free space in between. All free space ends up together at the end |
| Unfragment Files Only | Only moves the files that are in pieces, each to a free space that is large enough. Quicker, but the gaps stay, and a file for which there is no such space stays in pieces |

*Configure* chooses the method. Escape stops it at any time: all files are complete then, and it goes on from there the next time.

| Option | What it does |
|---|---|
| `-t` | Prints the result instead, for batch files |
| `-a` | Only prints how many files are in pieces, and changes nothing |
| `-u` | Unfragment Files Only |

The exit code is 0 if it is done, 1 if you stopped it, and 2 if it was not possible.

- It checks the disk before and after. A disk with problems is not touched, [scandisk](#scandisk) must repair it first.
- **If the computer stops during a move, no file is damaged.** The check finds some lost blocks then, which `scandisk` can make free.
- Other programs can go on using the disk. When one of them writes to it, Defrag checks the disk again and goes on. Files only move while no program has a file
  on the disk open: Defrag waits three seconds, and then asks, or stops with `-t`.
- It needs at least one free block. With only a few, it is slow, because it can only move small pieces.
- Bad blocks stay where they are, and files go around them.

## The network

| Program | What it is | Its source shows |
|---|---|---|
| `ipconfig` | Shows the card and the addresses | [Network](../API/Network.md) |
| `ipconfig /renew` | Asks DHCP for an address | |
| `ipconfig /reload` | Uses [`System\Network.yaml`](Network.md) again, after changing it | |
| `ipconfig /static ip [mask [gateway [dns...]]]` | Sets a fixed address, until TediOS starts again. [`System\Network.yaml`](Network.md) is for one that stays | |
| `ping <name> [count]` | Sends pings, 4 if not given. 0 goes on until Ctrl+C | `Network::Ping()` |
| `fetch http://name[:port]/path [file]` | Gets a page over HTTP, and shows or saves it. No HTTPS | `TcpConnection` |
| `ntptime [server]` | Asks a time server for the time, and shows it in [your time zone](../API/Preferences.md). Without a server, it is the one of `AppData\NTPTime\Settings.yaml`: `pool.ntp.org` | `UdpSocket` |
| `fileserv [port] [password]` | Lets other computers manage the files, up to 8 at once. Port 2424 if not given | [Packets](../Libraries/Packets.md), see the [protocol](../Protocols/FileServ-Protocol.md) |
| `scheduler [list]`, `scheduler run <name>` | [Runs programs at set times](#scheduler) | Cron expressions, waiting for programs in threads |
| `webserv` | [Web server](#webserv) | Reading `YAML` settings, a thread for each connection, reading what a program prints |
| `sshserv`, `sshserv password [password]` | [SSH server](#sshserv): TediOS from another computer | Cryptography, hosting a console without windows |
| `cryptotest` | Checks the cryptography, and measures it | [Crypto](../Libraries/Crypto.md) |
| `guestbook` | The guest book of the web server. Only `webserv` starts it | [A page made by a program](../Libraries/Web.md) |
| `comrecv [name]` | Receives a file over a serial port | [Serial ports](../API/SerialPort.md), see the [protocol](../Protocols/Serial-Transfer.md) |

### scheduler

Runs programs at the times in `AppData\Scheduler\Tasks.yaml`. [AUTOEXEC.BAT](Shell.md#autoexecbat) starts it in the background with
`start scheduler`. The tasks that come with TediOS are examples, and off.

```yaml
tasks:
  - name: Back up AppData
    cron: "30 3 * * sun"
    program: zip
    arguments: [C:\Backup.zip, C:\AppData]
    timeout: 600
```

| Setting | Meaning |
|---|---|
| `name` | Each task has another one |
| `cron` | When it runs, see below. Use quotes: a `*` means something else in YAML |
| `program` | A name, as in the shell, or a path |
| `arguments` | A text as it would be typed, or a list. Items with spaces get quotes |
| `folder` | The folder that the program starts in |
| `enabled` | `false` turns the task off |
| `ifRunning` | When the program still runs from the last time: `skip` (the default), `start` another one, or `restart` it |
| `timeout` | Seconds after which the program is ended |

`cron` has five fields: the minute, the hour, the day of the month, the month, and the day of the week, where 0 and 7 are Sunday. Each is `*`,
a number, a range `1-5`, a step `*/15`, or several with commas. Months and days also have names, like `jan` and `mon-fri`. When neither day is
`*`, one of them is enough. `@startup`, `@hourly`, `@daily`, `@weekly`, `@monthly` and `@yearly` work too.

The file is read again a few seconds after it changes. When there is a mistake in it, the tasks before it stay. What happens is in `Log.txt` in the same
folder, with the exit codes, unless `log: false`. `scheduler list` shows when each task is next, and `scheduler run <name>` runs one at once.

Each program has a console of its own, whose text is gone when it ends. A program with windows needs the desktop: without it the task is
skipped, and one with `@startup` waits for it. Commands of the shell, like `copy`, are not programs and can not be tasks. Times that passed while the
computer was off are not made up for.

### sshserv

Lets you work with TediOS from another computer, with the normal `ssh` of Windows, Linux or macOS. It runs until Ctrl+C.

Choose a password first, then start it:

```bat
sshserv password
start sshserv
```

To have it always, remove the `REM` of `start sshserv` in [AUTOEXEC.BAT](Shell.md#autoexecbat). On the other computer:

| Command | What it does |
|---|---|
| `ssh tedios@10.0.0.5` | A shell in the terminal. `exit` ends it |
| `ssh tedios@10.0.0.5 "dir C:\Apps"` | Runs one command and prints its text. `ssh` ends with its exit code |
| `ssh -t tedios@10.0.0.5 defrag` | Runs one program that needs a screen and keys |
| `scp Notes.txt tedios@10.0.0.5:C:/Temp/` | Copies a file to TediOS. `-r` for a folder, `-p` to keep the times |
| `scp tedios@10.0.0.5:C:/Temp/Notes.txt .` | Copies a file from TediOS |
| `sftp tedios@10.0.0.5` | Many file commands on one connection: `ls`, `get`, `put`, `rm`, `rename`, `mkdir`, `df`. `help` lists them |

TediOS has no users, so every name is accepted. Whoever logs in can do everything.

The first time, `ssh` shows the fingerprint of the server and asks if it is right. `sshserv` prints the same one when it starts. It makes that
key at its first start.

**With a key instead of a password:** put the line in the `id_ed25519.pub` of the other computer in `AppData\SshServ\authorized_keys`, one line for
each key. Only Ed25519 keys work, `ssh-keygen -t ed25519` makes one. The file is read at each login.

The settings are in `AppData\SshServ\Settings.yaml`, and are read at the start:

| Setting | Default | Meaning |
|---|---|---|
| `port` | 22 | With another one, the client needs it: `ssh -p 2222 ...` |
| `passwordLogin`, `keyLogin` | `true` | How clients can log in |
| `maxClients` | 8 | Connections at the same time, up to 64 |
| `loginSeconds` | 60 | A client that has not logged in by then is disconnected |
| `log` | `true` | Print who connects, what they run, and which files they change |
| `logFile` | `true` | Write that to `AppData\SshServ\Log.txt` too |

| Other file | What is in it |
|---|---|
| `HostKey.yaml`, `HostKey.pub` | The key of the server. Keep the first one secret. Without it a new one is made, and clients warn about that |
| `Password.yaml` | The password, as a hash |

**Files.** `scp` and `sftp` use SFTP, and so do programs with windows, like WinSCP. What to know about it:

- Paths are like `C:/Apps/EDIT.BXE` or `/C:/Apps/EDIT.BXE`. `/` has the disks as its folders, and a path without a disk is on `C:`.
- `scp` has to be of OpenSSH 9.0 or later, from 2022. `scp -s` does the same with 8.7 and later. The old protocol (`scp -O`) does not work.
- Times are converted with the [time zone](../API/Preferences.md) of TediOS. If that is not set, they are taken as UTC.
- An upload that is cut off leaves what has arrived. `reput` in `sftp` goes on with it.
- TediOS has no owners, rights or links. `chmod` and `chown` do nothing, and a link can not be made.
- `cp` in `sftp` copies on TediOS itself, without the network. Older clients do not have it.
- A file that a program is writing can not be opened. And a program that runs can not be replaced while its file is open.

[`fileserv`](../Protocols/FileServ-Protocol.md) is the other way to copy files, with a protocol of its own. It is not encrypted. Its source is a good
example of how to write a server.

What works in the terminal, and what does not:

- All text programs work, with colors, arrows, function keys and Ctrl+C. The console gets the size of the window at the start, at least 80 x 25.
  Making the window larger later does not make the console larger.
- Programs with graphics do not work: `edit` and `fileman` say so. A program with windows, like `notepad`, opens on the screen of the TediOS PC if
  there is a desktop, and not in the terminal.
- Without `-t` a program gets no keys, so one that waits for a key does not end. Press Ctrl+C in the client.
- When the connection is lost, its programs are ended.
- There is no forwarding of ports.

**Security.** It uses Curve25519, Ed25519 and ChaCha20-Poly1305, what current versions of OpenSSH use too. Each wrong password makes the next answer to that
address slower, up to 10 seconds, and 6 end the connection. But nobody has checked this code the way OpenSSH is checked: use it in your own
network, and do not open its port to the internet. Programs on TediOS can read every file, also the key of the server. So can everybody who uses `fileserv`, so give that a
password too.

In the source, `Source\Apps\SshServ\Source`:

| File | What it does |
|---|---|
| `SshServer` | Waits for connections, and slows down guessing |
| `SshTransport`, `SshPacket` | Encryption, the key exchange, and the messages |
| `SshSession` | One connection: the login, and its channels |
| `SshChannel` | One program of a connection, with or without a terminal |
| `SftpServer` | The files, for `scp` and `sftp` |
| `TerminalScreen`, `TerminalKeys` | A console as the sequences that terminals understand, and keys back |
| `SshSettings` | The files in `AppData\SshServ` |

### webserv

Serves the files of a folder to browsers, until Ctrl+C. With `start webserv` it runs in the background, also from
[AUTOEXEC.BAT](Shell.md#autoexecbat): there it comes with TediOS, behind a `REM`. It waits for an address when the network is not ready yet.

The site is in `AppData\WebServ\Site`, and the settings are in `AppData\WebServ\Settings.yaml`. They are read at the start: end it with
`kill` and start it again after a change. Changed files of the site show up at once.

| Setting | Default | Meaning |
|---|---|---|
| `port` | 80 | With another one, the address needs it: `http://10.0.0.5:8080/` |
| `root` | `Site` | The folder of the site, in `AppData\WebServ` or a complete path like `C:\Site` |
| `index` | `[index.html, index.htm]` | The page of a folder, the first one that is there |
| `listing` | `false` | Show what is in a folder without such a page, instead of 403 |
| `maxClients` | 32 | Connections at the same time, up to 256. Each has a thread. More get a 503 |
| `idleSeconds` | 15 | A connection that asks for nothing for this long is closed |
| `log` | `true` | Print each request: the time, the address, the status, the bytes and the path |
| `logFile` | `true` | Write them to `AppData\WebServ\Log.txt` too, with the date |
| `programs` | `/guestbook: GuestBook` | [Pages that are made by a program](#pages-made-by-programs) |
| `programSeconds` | 10 | A program that needs longer for a page is ended |
| `maxUploadKB` | 1024 | The most that a browser can send to a program, up to 8192 |
| `types` | | The content type for more extensions, like `log: text/plain`. It also replaces one that is built in |

It does HTTP/1.1 with `GET` and `HEAD`, and `POST` for programs. Connections stay open for the next request, and files that the browser already has are not sent
again. Nothing outside of `root` can be reached. There is no HTTPS and there are no passwords: everybody on the network can read the site.

A file of up to 32 KB is only open while it is read. When a larger one can not be opened, the browser gets a 503.

The log file is written about once a second, so `kill` can lose the last lines. Ctrl+C does not. At 1 MB it becomes `LogOld.txt`, and a new one starts.

#### Pages made by programs

`programs` gives an address to a program, with its arguments:

```yaml
programs:
  /guestbook: GuestBook
  /network: IpConfig
  /: MyHomePage
```

What the program prints is the page. That works with any program that prints text and ends, like `ipconfig`: the browser shows its text. One that is
[made for it](../Libraries/Web.md) can make HTML, and gets what the visitor filled in. Addresses below the one in the list, like
`/guestbook/2`, go to the program too, except for `/`.

The program is started for each request, at the same time for several visitors. When it crashes, takes too long or ends with an exit code
that is not 0, the visitor gets an error, and the log says why. Only the programs in the list can be started, but those can do anything on this
computer, for everybody on the network: choose them with care. Programs with windows are refused.

The guest book keeps its messages in `AppData\GuestBook\Messages.txt`, one in each line. To remove a message, remove its line.

## Names

A program has the name of its folder. `.BXE` (binary executable) is the extension of TediOS programs. Only the kernel is `KERNEL.BIN`,
since the boot loader loads it and it is not a program.

# Applications

Every application that comes with TediOS. The source of each is in `Source\Apps\<Name>`, and is also an example.

## On the desktop

These need the desktop: start them from its Task menu, with *Run...*, or from *Cmd*. *About* in the *Help* menu has the version.

| Application | What it is | Its source displays |
|---|---|---|
| `desktop` | [The desktop](Desktop.md) itself, started from the shell | A taskbar, icons on a grid, `YAML` settings |
| `explore [directory]` | File manager | Tree and list, drag and drop, associations, zip files |
| `browser [address or file]` | [Web browser](#browser), HTTP only | Threads that load, a layout of its own, forms inside a page |
| `notepad [file]` | Text editor | `TextEditor`, menus with shortcuts, saving safely |
| `markdown [file]` | [Markdown](#markdown) viewer and editor | `ScintillaEditor`, `TabStrip`, a control with a layout of its own |
| `imageview [file]` | Displays PNG and BMP pictures | `ImageBox`, full screen views |
| `player [file]` | [Plays WAV files](#player) | A timer that fills a `SoundStream`, `Slider`, `ToolBar` |
| `modelview [file]` | Displays 3D models, from OBJ files | Loading a [Mesh](../Libraries/Game3D.md#mesh), dragging it around |
| `paint [file]` | Picture editor | Drawing in an `Image`, custom controls, undo |
| `sqlstudio [file]` | [SQL Studio](#sqlstudio): SQLite databases | `DataGrid`, `ScintillaEditor`, `TabStrip`, `Splitter`, SQL in a thread that can be stopped |
| `startup` | [Startup](#startup): what runs when TediOS starts | `ListView` with check boxes, a dialog, [StartupFile](../Libraries/StartupFile.md) |
| `visualdev [file]` | [Visual Dev](VisualDev.md): writes, builds, runs and debugs applications | `ToolBar`, `TabStrip` with tabs that can be closed, `ScintillaEditor` with marks, `PipedProcess` with a `Timer`, `TreeList` |
| `cmd [command]` | The shell in a form | `ConsoleView` |
| `calc` | Calculator for whole numbers | Many buttons with one handler, keys of the form |
| `clock` | Clock with hands | A small custom control, a timer |
| `taskman` | [Task Manager](#taskman) | `ListView`, `LineChart`, applications and CPUs |
| `racer` | [Car race](#racer) | 3D with SSE2 on all CPUs, pictures made by the application |
| `minesweeper [number]` | [Game](#games) | Rules apart from the drawing, a control that draws cells |
| `solitaire [number]` | [Game](#games) | Dragging with the mouse, a sprite sheet, undo |
| `snake` | [Game](#games) | Smooth movement with a [GameView](../Libraries/Game.md) |
| `maze [number]` | [Game](#games) | Drawing with rays, held keys, mouse look, several CPUs |
| `freecell`, `cruel`, `spider`, `tripeaks`, `tutstomb` `[number]` | [Card games](#games) | The [Cards library](../Libraries/Cards.md) |
| `blackjack` | [Game](#games) | Cards without the library |
| `chess` | [Game](#games) | An opponent that thinks in a thread of its own |
| `lifegenesis` | [Game](#games) | A board game for two or against the computer |
| `rattlerrace` | [Game](#games) | Snakes that the computer moves |
| `cube` | A cube that turns | The smallest [Game3D](../Libraries/Game3D.md) application |
| `demo3d` | Objects that turn, to walk around in | [Game3D](../Libraries/Game3D.md) |
| `editortest [file]`, `editortest /test` | Tests the editor for source code | [ScintillaEditor](../Controls/ScintillaEditor.md) |
| `formtest [picture]` | Tests the Forms library | Every control and dialog |

### explore

The disks and directories in a tree, the selected directory in a list.

| Input | What it does |
|---|---|
| Enter, a double click | Opens. Applications start next to it, other files open in the application that [Associations.yaml](../Libraries/Associations.md) has for them |
| A click on a directory in the tree | Displays it in the list. The `+`, or a double click, opens it in the tree |
| Backspace | Goes up |
| Ctrl+L, a click on the path at the top | Another path can be typed or pasted there, also one that starts in the current directory. Enter goes to a directory, or opens a file. Esc puts the old path back |
| The right button | The menu for files, which the [desktop](Desktop.md) has too. On a disk in the tree it has *Disk properties* |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy and paste |
| Ctrl+Shift+C | Copies the complete path as text. *Copy name* in the menu copies only the name |
| Del, F2 | Delete, rename |
| A click on the head of a column | Sorts by it, and again in the other direction. Directories always come first |
| Dragging a line in that head, or the bar beside the tree | Gives one side more room |
| F5, the button *Refresh* | Reads the disks, the open directories and the list again |
| Ctrl+click, Shift+click, Ctrl+A | Select more than one, in the list and in the tree |
| Dragging | Moves, also to the desktop or another Explore. Ctrl copies. The right button asks: move, copy, or make a [shortcut](Desktop.md#shortcuts). A text at the pointer says what a drop does. Files of a CD are always copied |

What other applications add, change or delete appears by itself, within about a second. On a drive of a Remote Desktop client it takes a few seconds.
The selection, the open directories and the scroll bars stay as they are. If the directory that is displayed is deleted, Explore goes to the one that held it.
Nothing changes by itself while a dialog or a menu is open, or while you drag. A CD is only read again with F5.

*Extract here* unpacks the selected zip files into the directory they are in, and *Add to zip* makes one of what is selected. *Open with* has
the other applications for a file. What takes longer than a moment displays how far it is, with a button to cancel it.

A shortcut (`.lnk`) opens what it is for. Its extension is only displayed with *Extensions of shortcuts* in the View menu, a setting that
[Desktop](Desktop.md) has too. The widths and the order of the list are kept in `AppData\Explore\Settings.yaml`.

*Disk properties* displays how full a disk is, how many files and directories it has and the largest one, the blocks of its
[file system](../Kernel/SFS-Format.md) with the fragmentation, and the drive itself. The files and the blocks are counted while the form is open.

### browser

Displays web pages over HTTP and [HTTPS](../Libraries/Tls.md), and `html` files from the disk. Type an address, or words to search for. An address
without `https://` is asked for over HTTP: most sites then send the browser on to HTTPS.

If the certificate of a server is not right, the page is not displayed, and the browser says why. Often the clock or its
[time zone](../API/Preferences.md) is wrong. On an HTTPS page, the pictures and style sheets are also only loaded over HTTPS.

It loads four things at a time. Connections stay open for 15 seconds after an answer, and the next thing from the same server uses them again.

It displays headings, lists, tables, links, forms (`GET` and `POST`), PNG and BMP pictures, and simple style sheets: colors, sizes, margins,
borders and alignment. There are no scripts, no cookies, no JPEG or GIF pictures, and only the font of the BIOS. Other files are saved, in
`AppData\Browser\Downloads` unless you choose another place.

| Keys | |
|---|---|
| Ctrl+L | To the address |
| Alt+Left, Alt+Right, Backspace | Back, forward, back |
| F5, Esc | Load the page again, stop |
| Alt+Home | The home page |
| Ctrl+D, Ctrl+B, Ctrl+H | Add a bookmark, display them all, the history |
| Ctrl+O, Ctrl+S, Ctrl+U | Open a file, save the page, display its source |

Everything is in `AppData\Browser`: `Settings.yaml`, `Bookmarks.yaml`, `History.yaml` and `Start.html`, the home page.

| Setting | Default | Meaning |
|---|---|---|
| `home` | `Start.html` | A file in that directory, or an address |
| `search` | `https://frogfind.com/?q=%s` | Where words are looked up. `%s` is replaced by them, `""` turns it off |
| `pictures`, `styles` | `true` | What it loads. The *View* menu changes it until the browser is closed |
| `history` | 200 | How many pages it remembers, 0 for none |
| `downloads` | `Downloads` | A directory in that directory, or a complete path |

A page of the web can not link to files of this system or load them.

### notepad

The keys are those of [TextEditor](../Controls/TextEditor.md), and F1 lists them. Ctrl+N, Ctrl+O and Ctrl+S for files, Ctrl+F and F3 to
find, Ctrl+H to replace all, Ctrl+G to go to a line, Ctrl+L for line numbers. Files keep their line breaks, CR LF or LF. A file can be
up to 8 MB (`NOTEPAD_MAX_FILE_SIZE`). *View*, *Font...* chooses the [font](../Libraries/Fonts.md), which Notepad remembers in `AppData\Notepad\Settings.yaml`.

### markdown

Displays and edits Markdown files. It is in the menu *Accessories*, and opens `.md` files from Desktop and Explore.

- *Edit* (Ctrl+E) is the text with line numbers and colors. The keys are those of
  [ScintillaEditor](../Controls/ScintillaEditor.md#keys), and Ctrl+F, F3, Ctrl+H and Ctrl+G work as in Notepad.
- *Preview* (Ctrl+P) displays it, also what is not saved yet. The wheel, the arrows, Page Up, Page Down, Space, Home and End scroll.

A file that exists starts in *Preview*, a new one in *Edit*. A file can be up to 4 MB (`MARKDOWN_MAX_FILE_SIZE`).

The preview knows what GitHub does: headings, bold, italic and struck text, code, quotes, lists and tasks, tables, links and pictures, and of
HTML `b`, `strong`, `i`, `em`, `code`, `kbd`, `s`, `del`, `strike`, `br`, `a` and `img`. Other tags are left out, their text stays, and
comments are not displayed. Code has no colors. It has the [font](../Libraries/Fonts.md) of all forms, and Cascadia Mono for code.

A click on a link goes to a heading of the same text (`#tables-and-more`), opens the address in the Browser, or opens the file like Explore
does. Pictures are PNG and BMP files, from the directory of the text. The ones of the web only display their text, and so do those after the
first 64 (`MDVIEW_MAX_IMAGES`).

Characters that the font does not have are replaced by similar ones, like `(c)`. *Edit* displays the bytes of the file, as Notepad does, so
an &eacute; in UTF-8 looks like two characters there. It is saved as it was.

`Markdown.cpp` reads the text into blocks, and `MarkdownView.cpp` places and draws them. The editor is a
[ScintillaEditor](../Controls/ScintillaEditor.md).

### imageview

The picture is fitted to the form. Left and Right go through the other pictures of the directory, `+`, `-` and the wheel zoom, `1` is the
actual size, `F` fits it again, and the mouse drags it. Ctrl+E edits it in Paint, and ImageView displays the new picture when you come back.

### player

Plays WAV files, and goes on with the next one of the directory. A double click on one in Explore opens it here. Space makes a pause, Ctrl+N and Ctrl+P go to the next and the previous
file, and the slider goes to another place. *Volume* is only the one of Player. The one of the system is on the [taskbar](Desktop.md#volume).

### modelview

Displays OBJ files, which nearly every 3D application can save. Without a file it starts with the models in `AppData\ModelView`: a duck, a knot, a
rocket and a teapot. A picture next to the model with the same name, like `Rocket.png` for `Rocket.obj`, is drawn on it.

| Input | What it does |
|---|---|
| Dragging | Turns the model |
| The wheel, Up, Down | Zooms |
| Left, Right | The other models of the directory |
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

### sqlstudio

SQL Studio opens a [SQLite](../Libraries/SQLite.md) database, displays its tables, and executes statements. It is in the menu *Tools*, and
opens `.db` files from Desktop and Explore. A file that does not exist is created, after a question.

The tree at the left has the tables and views with their columns, and the indexes and triggers. The right button on one of them displays the
statement that made it, or puts a `SELECT` for it in the query.

- *Browse* displays the selected table or view, 1000 rows at a time. A click on the head of a column sorts the whole table by it, a second
  click the other way around. A double click on a cell, or Enter, displays its whole value.
- *Query* executes all statements in the editor, or only the selected ones. Each one that gives rows has a tab with its result, up to 10 of
  them, and *Messages* says what each one did and how long it took. After an error the cursor is at the place of it, and the statements after it
  are not executed.

**Changes are only saved with *Save changes*.** The first statement that changes something begins a transaction, and until it is saved or
rolled back the status bar says *Unsaved changes*. *Roll back* undoes everything since the last time, also new and deleted tables. Closing
the database asks. Other applications can read the database meanwhile, but not write to it. `PRAGMA`, `VACUUM`, `ATTACH` and `DETACH` do not
begin a transaction, so what they change is saved at once. `BEGIN`, `COMMIT` and `ROLLBACK` in the editor work too.

| Key | What it does |
|---|---|
| F5 | Executes the statements. From *Browse*, it goes to *Query* first |
| Shift+F5 | Stops them. Stopping a statement that changes something can roll back all unsaved changes: *Messages* says so |
| Ctrl+S | Saves the changes |
| Ctrl+R | Reads the tables again |
| Ctrl+N, Ctrl+O | A new database, another database |
| Ctrl+C | Copies the cell, or the selected text |

A result displays up to 100,000 rows. Databases with a write-ahead log, from other systems, can not be opened: the message says how to change
them. On a CD they are read-only.

### startup

Startup displays what runs when TediOS starts, which is in [System\Startup.yaml](Shell.md#startupyaml). It is in the menu *Tools*. Each change is in the file at
once, and counts from the next start of TediOS.

| To do | How |
|---|---|
| Enable or disable an application | Its check box, or Space |
| Add one | *Add...*, or Insert. *Browse...* finds its file. Without a name, it gets that of the application |
| Change its arguments, name or directory | *Edit...*, Enter, or a double click |
| Take it out of the list | *Delete*, or Delete. The application itself stays on the disk |
| Change the order | *Move up* and *Move down*, or Alt+Up and Alt+Down |

- They start from the first to the last. An application with *Wait* has to exit before the next one starts, like the installer, and *Desktop*.
- An application with forms starts when the desktop is there, wherever it is in the list. So it can be after *Desktop*.
- With *Desktop* disabled, TediOS starts with the shell. The command `desktop` starts it then.
- The comments in the file stay, except those in the lines of an entry that you edit.
- When the file has a mistake, Startup displays which one, and does not change the file. Correct it with Notepad: Startup reads it again by itself.
- On the CD the file can not be changed.

### taskman

The running processes, with their CPU time and memory, and charts of the CPU and the memory. A click on the head of a column sorts by it.

| Input | What it does |
|---|---|
| *Bring to front*, a double click, Enter | Displays the form of the application, also when it is minimized |
| *End task*, Del | Terminates the process, after a question. What it did not save is lost |
| *View* | One chart for each CPU instead of one for all, applications without a form, and how often it looks |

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

Close behind another car there is less wind, and that helps to pass it. *View* has four sizes of the picture, for slower systems. There are no picture files: the application makes the cars, the tracks and everything on them when it
starts. The best lap of each track is in `AppData\Racer\Settings.yaml`.

### Games

F2 starts a new game in all of them. With a number, Minesweeper, Maze and the card games always start with the same game. High scores and settings are
in `AppData\<game>\Settings.yaml`. Minesweeper, Snake and Rattler Race have sounds, WAV files in the same directory: another file with the same name is another sound,
and without it there is none.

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

All commands of [the shell](Shell.md) work, and so do the applications that it starts. An application with forms opens next to it, and the
prompt comes back at once. An application that uses graphics, like `edit`, gets the whole screen, and the desktop comes back when it exits.
Alt+F1 comes back before that, and Enter in Cmd displays the application again. The scroll bar, the wheel and Shift+Page Up display the last 500
lines that scrolled off. `exit` closes the form.

Select text with the mouse, and copy it with Ctrl+C, the menu *Edit* or a right click. Without a selection, Ctrl+C stops the application. Ctrl+V pastes, also
several commands at once. `cmd <command>` only runs that command, and the form stays until a key is pressed. The screen has 100 x 30 characters, or fewer if the desktop is smaller. That is `SCREEN_COLUMNS` and `SCREEN_LINES` in its `Entry.cpp`.

## The whole screen

They draw the screen themselves, with the [UI library](../Libraries/UI.md), and run from the shell. On the desktop they run from *Cmd*.

| Application | What it is | Its source displays |
|---|---|---|
| `fileman [directory]` | File manager, laid out like Explorer | `Canvas`, `Dialogs` |
| `edit [file]` | Text editor in the spirit of the Edit of MS-DOS | A large application without forms |
| `vidtest [width height]`, `vidtest modes` | Test picture, what keyboard and mouse do, speed with `S`, about with `A` | [Graphics](../API/Graphics.md) and [Mouse](../API/Mouse.md) |
| `desktoptest` | Tests the desktops of the kernel with plain forms | [Without the Forms library](../API/Desktop.md) |

### fileman

Click, Ctrl+click and Shift+click select, a double click opens. Drag files onto a directory: on the same disk that moves them, to another
disk it copies them. Ctrl copies, Shift moves, and the right button asks. What you copy can also be pasted in `explore`. Enter opens, Backspace goes up, Tab switches between the tree
and the list, Ctrl+C, Ctrl+X and Ctrl+V copy, cut and paste, Del deletes, F2 renames, F7 makes a directory, F5 reads everything again, and
Esc exits. A letter goes to the next name that starts with it. Other files than applications open in `edit`.

### edit

Alt with the underlined letter, or F10, opens the menus. The keys to select, cut, copy, paste and undo are those of `notepad`. Ctrl+F
finds, F3 finds the next, Ctrl+H replaces, Ctrl+G goes to a line. Ctrl+N, Ctrl+O and Ctrl+S for files. Alt+X exits, and asks first if
there are changes. F1 lists the keys.

## Text in pipes

These read files, or what another application prints: [Pipes and files](Shell.md#pipes-and-files) has their options.

| Application | What it is | Its source displays |
|---|---|---|
| `more [files]` | Displays a text one screen at a time | `Pager`, `TextInput` |
| `find "text" [files]` | The lines that have a text | `TextInput`, exit codes |
| `sort [files]` | Sorts lines | A merge sort, a text that grows |
| `clip` | Copies its input to the [clipboard](../API/Clipboard.md), or displays what is in it | `GetPipeInput()`, `Clipboard` |

## Files and disks

| Application | What it is | Its source displays |
|---|---|---|
| `diskman` | Formats and wipes disks. **Erases them** | [Physical disks](../API/Disks.md), the `PhysicalDisks` class of DiskTools |
| `format [/Y] [drive or number]` | Without a disk, lists the hard disks. With one, formats it after you type `YES`, or at once with `/Y`. **Erases it.** The disk that TediOS runs from is refused | The `PhysicalDisks` class of DiskTools, which an installer can use too |
| `scandisk [-t] [drive]` | [Checks a disk](#scandisk) for problems | A full screen in text mode, reading the [blocks of a disk](../Kernel/SFS-Format.md) |
| `defrag [-t] [drive]` | [Puts the pieces of files together](#defrag) | Moving blocks [without risk](../Kernel/SFS-Format.md#moving-files) |
| `install [/StartIfNotInstalled \| disk]` | Text mode screen to format a hard disk and put TediOS on it. With a disk, copies to that one without the screen. See [Installing](Installing.md#on-a-hard-disk) | The `Installer` and `PhysicalDisks` classes of DiskTools, `TextScreen` |
| `zip [-y] <zip file> <file or directory>...` | Makes a zip file, with everything in the directories. `-y` replaces an existing one | [The Zip library](../Libraries/Zip.md) |
| `unzip [-l] [-t] [-y] <zip file> [directory]` | Extracts one. `-l` only lists, `-t` only tests, `-y` replaces files | The Zip library |
| `sha1 <text>` | The SHA1 hash of a text | A very small application |
| `hashcol [-t threads] <text>` | Searches for a text with the same SHA1 hash, on every CPU | [Threads](../API/Threads.md) |
| `sql [file] ["statements"]` | A database: SQL statements, and the commands `.tables`, `.schema`, `.open` and `.read` | [SQLite](../Libraries/SQLite.md) |
| `notes [add <text> \| find <text> \| del <number>]` | A list of notes in a database: the smallest example of reading and writing with the classes of SQLite.h | [SQLite](../Libraries/SQLite.md#sqliteh-the-classes) |
| `sqltest` | Tests SQLite and the C functions under it | [SQLite](../Libraries/SQLite.md#tests) |
| `iostress [directory] [MB]` | Measures how fast files are written and read in pieces of several sizes, without and with the write cache, and checks what it reads back | [SQLite](../Libraries/SQLite.md#speed) |
| `netstress [seconds] [connections] \| /server` | Sends, receives and makes TCP connections to itself from many threads at once, checks everything that arrives, and displays how fast it was. `/server` waits on port 5201 for another system instead | [Networking](../Kernel/Networking.md#lanes) |
| `procstress [seconds] [threads] [noforms]` | Starts, kills and crashes processes from many threads at once, with pipes, consoles, Ctrl+C and forms, and checks that nothing is left over. On a desktop, `noforms` leaves the forms out, which take the keys | [Testing the kernel](../Kernel/Extending.md#testing) |
| `cpuinfo [/move irq cpu \| /shuffle seconds]` | Displays how busy the CPUs are, and which one gets the interrupts of which device. `/move` gives them to another CPU, and `/shuffle` moves all of them again and again, as a test | [Interrupts](../Kernel/Scheduler-Design.md) |
| `iocache [/reload \| /on \| /off \| /sync]` | Displays and sets the cache of the disks | [Disk cache](../Kernel/DiskCache.md) |
| `sqlstress [seconds]` | Uses SQLite from many processes and threads at once, kills them, fuzzes it, and checks that nothing gets lost | [SQLite](../Libraries/SQLite.md#stress-tests) |
| `datatest [file] [path]` | Tests the JSON, YAML and XML readers, `setjmp()`, the heap, and copying and deleting directories, or displays what is in a file | [The Text library](../Libraries/Text.md) |

### scandisk

Checks the file system of a disk and repairs it: `scandisk D:`, or without a drive that of the current directory. It looks like the ScanDisk of
MS-DOS, and also runs in a Cmd form.

| Area | What it checks | The repair |
|---|---|---|
| Superblock | The signature, checksum, sizes and places | Writes it again |
| Block map | The area of the kernel is marked as not available, and no other blocks are | Marks them as they should be |
| Directory structure | Names, attributes, and two files with the same name | A valid name, or one like `File~1.txt` |
| | The blocks of each file and directory: an end, no circle, no free or bad blocks, and as many as its size needs | Ends it after the last good block, and makes the size fit |
| Lost and cross-linked blocks | Blocks that two files have | The second file gets a copy. A directory keeps its blocks, and the other is cut off before them |
| | Blocks in use that no file has | Saves them as `Found\File1.chk` and so on, or makes them free |
| Surface scan | Only if you choose it: reads every block of the disk | What can still be read moves to another block, and the bad one is not used any more |

Left, Right and Tab choose a button and Enter presses it, or type its first letter. Escape leaves. *Details* displays the numbers of the disk and
every problem. *Fix* displays the problems one by one, with what ScanDisk can do about each. *All* repairs the others without asking, and saves the lost blocks.

| Option | What it does |
|---|---|
| `-t` | Prints the result instead, for scripts |
| `-f` | With `-t`: repairs everything, and saves the lost blocks |
| `-s` | With `-t`: also does the surface scan |

The exit code is 0 without problems or if all were repaired, 1 if there are problems left, and 2 if the disk could not be checked.

- **A repair makes the disk usable again, but can not bring back data that is gone.** A file that was cut off is shorter, and of two cross-linked
  files one usually has the wrong contents. Look at the files that it names, and in the directory `Found`.
- Other applications can go on using the disk during a check. When one of them writes to it, the check waits until it is done and starts again. It
  gives up after a minute. Repairs are only possible while no application has a file on the disk open.
- A disk whose superblock is damaged has no drive letter. Give any letter that does not exist: if ScanDisk finds such a disk, it offers to make
  the superblock again.
- Bad blocks in the map or at the start of the root directory can not be repaired, those have a fixed place. Save the files on another disk.

### defrag

A file gets the blocks that are free when it is written, so on a disk that has been in use for a while it can be in pieces. Reading it then
takes longer. `defrag D:` puts the pieces together, or without a drive it does the disk of the current directory. It looks like the Defrag of MS-DOS 6, with a map
of the disk in which you see the blocks move. It also runs in a Cmd form.

| Method | What it does |
|---|---|
| Full Optimization | First the directories, then every file in one piece, without free space in between. All free space ends up together at the end |
| Unfragment Files Only | Only moves the files that are in pieces, each to a free space that is large enough. Quicker, but the gaps stay, and a file for which there is no such space stays in pieces |

*Configure* chooses the method. Escape stops it at any time: all files are complete then, and it goes on from there the next time.

| Option | What it does |
|---|---|
| `-t` | Prints the result instead, for scripts |
| `-a` | Only prints how many files are in pieces, and changes nothing |
| `-u` | Unfragment Files Only |

The exit code is 0 if it is done, 1 if you stopped it, and 2 if it was not possible.

- It checks the disk before and after. A disk with problems is not touched, [scandisk](#scandisk) must repair it first.
- **If the system stops during a move, no file is damaged.** The check finds some lost blocks then, which `scandisk` can make free.
- Other applications can go on using the disk. When one of them writes to it, Defrag checks the disk again and goes on. Files only move while no application has a file
  on the disk open: Defrag waits three seconds, and then asks, or stops with `-t`.
- It needs at least one free block. With only a few, it is slow, because it can only move small pieces.
- Bad blocks stay where they are, and files go around them.

## The network

| Application | What it is | Its source displays |
|---|---|---|
| `ipconfig` | Displays the card and the addresses | [Network](../API/Network.md) |
| `ipconfig /renew` | Asks DHCP for an address | |
| `ipconfig /reload` | Uses [`System\Network.yaml`](Network.md) again, after changing it | |
| `ipconfig /static ip [mask [gateway [dns...]]]` | Sets a fixed address, until TediOS starts again. [`System\Network.yaml`](Network.md) is for one that stays | |
| `ping <name> [count]` | Sends pings, 4 if not given. 0 goes on until Ctrl+C | `Network::Ping()` |
| `fetch [http://\|https://]name[:port]/path [file]` | Gets a page over HTTP or [HTTPS](../Libraries/Tls.md), and displays or saves it | `TcpConnection`, `TlsConnection` |
| `git <command>` | [Git](#git): gets repositories, and keeps the history of files | A pack format, `Zlib`, `SHA1`, HTTP with a login, comparing and merging texts |
| `ntptime [server]` | Asks a time server for the time, and displays it in [your time zone](../API/Preferences.md). Without a server, it is the one of `AppData\NTPTime\Settings.yaml`: `pool.ntp.org` | `UdpSocket` |
| `fileserv [port] [password]` | Lets other systems manage the files, up to 8 at once. Port 2424 if not given | [Packets](../Libraries/Packets.md), see the [protocol](../Protocols/FileServ-Protocol.md) |
| `scheduler [list]`, `scheduler run <name>` | [Runs applications at set times](#scheduler) | Cron expressions, waiting for processes in threads |
| `webserv` | [Web server](#webserv) | Reading `YAML` settings, a thread for each connection, reading what an application prints |
| `sshserv`, `sshserv password [password]` | [SSH server](#sshserv): TediOS from another system | Cryptography, hosting a console without forms |
| `ssh [user@]host [command]`, `ssh -k` | [SSH client](#ssh): a terminal on another system, or one command | [SSH](../Libraries/Ssh.md), a terminal in the console |
| `scp [-r] [-p] from... to` | [Copies files](#scp) from and to a system with an SSH server | [SFTP](../Libraries/Ssh.md#files-of-a-server) |
| `play <file>...`, `play tone`, `play volume`, `play record` | [Plays WAV files](#play), and changes the volume | [Sound](../API/Sound.md) without forms |
| `rdpserv`, `rdpserv password [password]` | [Remote Desktop server](#rdpserv): for the Remote Desktop Connection of Windows | `Tls` as a server, drawing with fonts without a form |
| `cryptotest` | Checks the cryptography, and measures it | [Crypto](../Libraries/Crypto.md) |
| `as <file> -o <object>` | The GNU assembler: makes an object file from assembly | [Binutils](../Libraries/Binutils.md) |
| `ld <objects> @\Development\Libraries\Main.rsp -o <application>` | The GNU linker: makes an application from object files | [Binutils](../Libraries/Binutils.md#an-application-in-assembly) |
| `tcc <file> -o <application>`, `tcc -run <file>` | A C compiler: makes an application, or runs a source at once | [TinyCC](../Libraries/TinyCC.md) |
| `gcc <file> -o <application>`, `g++ <file> -o <application>` | The C and C++ compiler of GNU, with the C++ library | [GCC](../Libraries/GCC.md) |
| `nasm -f elf64 <file> -o <object>` | The assembler for the syntax of Intel | [NASM](../Libraries/Nasm.md) |
| `ar rcs <archive> <objects>`, `strip <file>`, `objcopy <from> <to>` | Work with object files and archives | [Binutils](../Libraries/Binutils.md) |
| `applicationbuilder`, `imagebuilder` | Build TediOS. The [batch files](Building.md#in-tedios) of the source start them | A process on every CPU, reading ELF files, writing file systems |
| `clibtest` | Tests the C library | [Newlib](../Libraries/Newlib.md): an application with a `main()`, files, regular expressions, C++ and threads |
| `threadtest` | Tests threads in C++ | `std::thread`, `std::mutex`, `thread_local`, `std::async()` and [POSIX threads](../Libraries/Newlib.md#what-is-there) |
| `guestbook` | The guest book of the web server. Only `webserv` starts it | [A page made by an application](../Libraries/Web.md) |
| `comrecv [name]` | Receives a file over a serial port | [Serial ports](../API/SerialPort.md), see the [protocol](../Protocols/Serial-Transfer.md) |

### git

Gets repositories from a server like GitHub, and keeps the history of files. It is written for TediOS, but has the same commands, and the same `.git`
directory, as Git on other systems. `git help` lists everything.

Tell it once who you are, for the commits:

```sh
git config --global user.name "Your name"
git config --global user.email you@example.com
```

A day with it:

```sh
git clone https://github.com/madler/zlib
cd zlib
git switch -c my-change
git status
git diff
git add .
git commit -m "What I changed"
git push -u origin my-change
```

| Command | What it does |
|---|---|
| `clone <address> [directory]` | Gets a repository. `-b` chooses a branch, and `--depth 1` leaves out the older commits, which is smaller |
| `init [directory]` | Makes a new one. `--bare` makes one without files, to push to |
| `status`, `diff`, `diff --cached` | What has changed, and what the next commit has. `status -s` is short |
| `add`, `rm`, `mv`, `restore`, `reset` | Choose what the next commit has, or undo changes |
| `commit` | Makes a commit. Without `-m`, `edit` opens for the message. `-a` takes all changed files, `--amend` replaces the last commit |
| `log`, `show` | The history. `--oneline`, `--stat`, `-p`, `-n 5`, `a..b`, and the files it is about |
| `branch`, `switch`, `checkout`, `merge`, `tag` | Branches and tags. `merge --abort` goes back when there are conflicts |
| `fetch`, `pull`, `push`, `remote`, `ls-remote` | Work with the repository on the server |
| `config` | Settings, of this repository or with `--global` of all |
| `ls-files`, `rev-parse`, `cat-file` | For scripts, and to look inside |

- `git log > log.txt` and `git diff | find "+"` work: then it does not stop after each screen.
- An address is `https://...`, `http://...`, or the directory of another repository, like `D:\Backup\project.git` on a USB stick. SSH addresses, like
  `git@github.com:...`, do not work.
- For a private repository, and to push, it asks for the user and the password. GitHub wants a personal access token as the password. It is forgotten
  when Git exits. `git config --global credential.helper store` saves it instead, **as plain text**, in `AppData\Git\credentials`.
- The settings of `--global` are in `AppData\Git\config`. `core.editor` is the editor for messages.
- `log`, `diff` and `show` wait after each screen. `git --no-pager log` does not.
- `.gitignore` works, also in subdirectories.
- Names that a disk of TediOS can not have are left out when files are written: those with a `:` or a `\`, those with more than 95 characters, and the
  second of two names that only differ in capitals. They stay in the commits.
- Ctrl+C stops it. A clone that was stopped is deleted.

There is no `stash`, `rebase`, `cherry-pick`, `revert`, `clean` or `gc`. Files of submodules are not fetched, a renamed file is displayed as a
deleted and a new one, and the line breaks of files are never changed.

### scheduler

Runs applications at the times in `AppData\Scheduler\Tasks.yaml`. [Startup.yaml](Shell.md#startupyaml) starts it in the background. The tasks that come with TediOS are examples, and off.

```yaml
tasks:
  - name: Back up AppData
    cron: "30 3 * * sun"
    application: zip
    arguments: [C:\Backup.zip, C:\AppData]
    timeout: 600
```

| Setting | Meaning |
|---|---|
| `name` | Each task has another one |
| `cron` | When it runs, see below. Use quotes: a `*` means something else in YAML |
| `application` | A name, as in the shell, or a path |
| `arguments` | A text as it would be typed, or a list. Items with spaces or quotes get quotes |
| `directory` | The directory that the application starts in |
| `enabled` | `false` turns the task off |
| `ifRunning` | When the process still runs from the last time: `skip` (the default), `start` another one, or `restart` it |
| `timeout` | Seconds after which the process is terminated |

`cron` has five fields: the minute, the hour, the day of the month, the month, and the day of the week, where 0 and 7 are Sunday. Each is `*`,
a number, a range `1-5`, a step `*/15`, or several with commas. Months and days also have names, like `jan` and `mon-fri`. When neither day is
`*`, one of them is enough. `@startup`, `@hourly`, `@daily`, `@weekly`, `@monthly` and `@yearly` work too.

The file is read again a few seconds after it changes. When there is a mistake in it, the tasks before it stay. What happens is in `Log.txt` in the same
directory, with the exit codes, unless `log: false`. `scheduler list` displays when each task is next, and `scheduler run <name>` runs one at once.

Each application has a console of its own, whose text is gone when it exits. An application with forms needs the desktop: without it the task is
skipped, and one with `@startup` waits for it. Commands of the shell, like `copy`, are not applications and can not be tasks. Times that passed while the
system was off are not made up for.

### sshserv

Lets you work with TediOS from another system, with the normal `ssh` of Windows, Linux or macOS. It runs until Ctrl+C.

Choose a password first, then start it:

```sh
sshserv password
start sshserv
```

To have it always, check *SSH server* in [Startup](#startup). On the other system:

| Command | What it does |
|---|---|
| `ssh tedios@10.0.0.5` | A shell in the terminal. `exit` ends it |
| `ssh tedios@10.0.0.5 "dir C:\Apps"` | Runs one command and prints its text. `ssh` ends with its exit code |
| `ssh -t tedios@10.0.0.5 defrag` | Runs one application that needs a screen and keys |
| `scp Notes.txt tedios@10.0.0.5:C:/Temp/` | Copies a file to TediOS. `-r` for a directory, `-p` to keep the times |
| `scp tedios@10.0.0.5:C:/Temp/Notes.txt .` | Copies a file from TediOS |
| `sftp tedios@10.0.0.5` | Many file commands on one connection: `ls`, `get`, `put`, `rm`, `rename`, `mkdir`, `df`. `help` lists them |

TediOS has no users, so every name is accepted. Whoever logs in can do everything.

The first time, `ssh` displays the fingerprint of the server and asks if it is right. `sshserv` prints the same one when it starts. It makes that
key at its first start.

**With a key instead of a password:** put the line in the `id_ed25519.pub` of the other system in `AppData\SshServ\authorized_keys`, one line for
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

**Files.** `scp` and `sftp` use SFTP, and so do applications with windows, like WinSCP. What to know about it:

- Paths are like `C:/Apps/Edit.bxe` or `/C:/Apps/Edit.bxe`. `/` has the disks as its directories, and a path without a disk is on `C:`.
- `scp` has to be of OpenSSH 9.0 or later, from 2022. `scp -s` does the same with 8.7 and later. The old protocol (`scp -O`) does not work.
- Times are converted with the [time zone](../API/Preferences.md) of TediOS. If that is not set, they are taken as UTC.
- An upload that is cut off leaves what has arrived. `reput` in `sftp` goes on with it.
- TediOS has no owners, rights or links. `chmod` and `chown` do nothing, and a link can not be made.
- `cp` in `sftp` copies on TediOS itself, without the network. Older clients do not have it.
- A file that an application is writing can not be opened. And a process that runs can not be replaced while its file is open.

[`fileserv`](../Protocols/FileServ-Protocol.md) is the other way to copy files, with a protocol of its own. It is not encrypted. Its source is a good
example of how to write a server.

What works in the terminal, and what does not:

- All text applications work, with colors, arrows, function keys and Ctrl+C. The console gets the size of the window at the start, at least 80 x 25.
  Making the window larger later does not make the console larger.
- Applications with graphics do not work: `edit` and `fileman` say so. An application with forms, like `notepad`, opens on the screen of the TediOS PC if
  there is a desktop, and not in the terminal.
- Without `-t` an application gets no keys, so one that waits for a key does not end. Press Ctrl+C in the client.
- When the connection is lost, its processes are terminated.
- There is no forwarding of ports.

**Security.** It uses Curve25519, Ed25519 and ChaCha20-Poly1305, what current versions of OpenSSH use too. Each wrong password makes the next answer to that
address slower, up to 10 seconds, and 6 end the connection. But nobody has checked this code the way OpenSSH is checked: use it in your own
network, and do not open its port to the internet. Applications on TediOS can read every file, also the key of the server. So can everybody who uses `fileserv`, so give that a
password too.

In the source, `Source\Apps\SshServ\Source`:

| File | What it does |
|---|---|
| `SshServer` | Waits for connections |
| `SshSession` | One connection: the login, and its channels |
| `SshChannel` | One application of a connection, with or without a terminal |
| `SftpServer` | The files, for `scp` and `sftp` |
| `TerminalScreen` | A console as the sequences that terminals understand |
| `SshSettings` | The files in `AppData\SshServ` |

Encryption, the messages and the keys are in the [SSH library](../Libraries/Ssh.md). The password, and the wait after a wrong one, are in [ServiceLogin](../Libraries/README.md#the-password-of-a-service).

### ssh

Opens a terminal on another system: Linux, Windows, macOS, or another TediOS with [`sshserv`](#sshserv).

| Command | What it does |
|---|---|
| `ssh user@10.0.0.7` | A shell there. `exit` ends it |
| `ssh user@10.0.0.7 "df -h > disks.txt"` | Runs one command, and ends with its exit code. Without the quotes, the `>` is for the shell of TediOS |
| `ssh -t user@10.0.0.7 top` | Gives the command a terminal too, for one that uses the whole screen or asks something |
| `ssh -p 2222 user@10.0.0.7` | Another port than 22 |
| `ssh -k` | Displays your key, to log in without a password |
| `ssh -R 10.0.0.7` | Forgets the key of a server. With `-p` for another port |

Without `user@`, it asks for the name. Own errors have the exit code 255.

**The key of the server.** The first time, `ssh` displays its fingerprint and asks if it is right. Compare it with the one that the server displays. Later the
key has to be the same: if it is not, `ssh` says so and does not connect. If the server really has a new one, use `ssh -R`.

**Without a password:** the first `ssh -k` makes a key. Add the line that it displays to `.ssh/authorized_keys` on the server. On TediOS that is
`AppData\SshServ\authorized_keys`.

**In the terminal** all keys go to the other system, also Ctrl+C. To leave a server that does not answer, type `~.` at the start of a line. After two minutes
of silence `ssh` ends by itself. It is an `xterm-256color` for the applications there, with the 16 colors of the console, and `vim` and `less` work.
There is no mouse.

**In a pipe** the text goes through unchanged, also files that are no text:

```sh
ssh user@10.0.0.7 "cat photo.png" > C:\photo.png
type C:\Notes.txt | ssh user@10.0.0.7 "cat > Notes.txt"
```

Questions are not possible then, so connect once without a pipe, and use a key.

| File in `AppData\Ssh` | What is in it |
|---|---|
| `known_hosts` | The keys of the servers, as in the file of OpenSSH |
| `Key.yaml`, `Key.pub` | Your key. Keep the first one secret |

The other system needs to know Ed25519, Curve25519 and ChaCha20-Poly1305, as every OpenSSH since 2014. Keys of RSA are not supported, and there is no
forwarding of ports. `Source\Apps\Ssh` has the terminal, the rest is in the [SSH library](../Libraries/Ssh.md).

### scp

Copies files from and to a system with an SSH server, encrypted. It uses the same keys and files as [`ssh`](#ssh).

| Command | What it does |
|---|---|
| `scp C:\Notes.txt user@10.0.0.7:Documents/` | To the server. A path without a slash at its start is in the directory of the user |
| `scp user@10.0.0.7:/etc/hosts .` | From the server |
| `scp -r user@10.0.0.7:project C:\Temp` | `-r` copies directories with all that is in them |
| `scp user@10.0.0.7:*.txt C:\Temp` | Wildcards work on both sides |
| `scp -p -P 2222 C:\a.txt user@10.0.0.7:` | `-p` keeps the times, `-P` is the port |
| `scp Calc.bxe tedios@10.0.0.5:C:/Apps/` | To another TediOS |

A single letter before the `:` is a disk of this system, anything longer is a server.

- A download gets another name until all of it is there. When it stops, the old file is still complete. An upload that stops leaves a part on the server.
- Names that TediOS can not have, like `a:b`, are left out with a message. So are links to directories, because they can lead in a circle.
- The exit code is 0 if everything was copied, else 1.
- Only one side can be a server. The server needs SFTP, which OpenSSH has by itself.

### play

```sh
play Won.wav                 Plays files, one after the other. Ctrl+C stops.
play tone 440 1000           A tone of 440 Hz for 1000 milliseconds.
play volume                  Displays the volume, and which sound card there is.
play volume 30               Sets it, 0 to 100. "mute" and "on" turn the sound off and on.
play record Tune.wav 10      Writes everything that is played in the next 10 seconds to a file.
```

You hear it from the sound card, or at a PC that is connected to [`rdpserv`](#rdpserv): then the card is silent. `play record` does not work at the same time as that, because only one application can listen.
[Drivers](../Kernel/Drivers.md#sound) says which sound cards work. Hyper-V does not have one.

### rdpserv

A server for the Remote Desktop Connection that every Windows has (`mstsc`): the screen of TediOS in a window on your PC, with your mouse and keyboard.
Text and files that you copy on one side can be pasted on the other one, and the drives of your PC can be drives of TediOS too.

Choose a password first, then start it:

```sh
rdpserv password
start rdpserv
```

To have it always, check *Remote Desktop server* in [Startup](#startup). On Windows, start *Remote Desktop Connection*, and
type the address that `rdpserv` prints or that `ipconfig` displays.

- Windows warns that it does not know the certificate, because TediOS made it itself at the first start. It can remember it. *View certificate* has a
  thumbprint, and `rdpserv` prints the same one when it starts.
- When Windows did not send the right password, TediOS asks for it in the window. TediOS has no users, so every name is accepted.
- You see the screen as it is, with the forms that are open, as if you sat in front of it. Who does sit there sees what you do.
- When no desktop runs, it starts one. That stays when you disconnect, and so do its forms: you find them again the next time.
- Alt+F1 goes to the shell, and `desktop` or `switch` there goes back to a desktop. Applications that use the whole screen work too.
- The desktop gets the size of the window, also when you change that or fill the screen, up to 3840 x 2160. Whoever sits in front of TediOS sees the same desktop:
  smaller if it does not fit on that screen, or with black around it. When you disconnect, it has its own size again.
- What has a size of its own is in the middle of the window: the text of the shell, applications that use the whole screen, and a size that you choose in
  *Preferences*, *Display*. That one stays until you change the window.
- The picture is compressed, as far as the client knows how.
- One client at a time is logged in. When another one logs in, it takes the place of the first.
- **Drives of your PC.** In *Remote Desktop Connection*, choose *Show Options*, *Local Resources*, *More*, and the drives. They are in `explore` and for all other
  applications as `M:` for C, `N:` for D and so on, or with the next free letter. They are gone when you disconnect. TediOS can do there what you may do on your PC,
  also delete files: share only what you need. `drives: false` turns this off.
- **Files on the clipboard.** Copy files or directories in the Explorer of Windows and paste them in `explore` or `fileman`, or the other way around. What is in them is only
  sent when you paste, so stay connected until that is done. Drives do not have to be shared for it.
- A name with characters that TediOS does not have, or longer than 95 characters, gets another one here, like `___~D6A3.txt`. On your PC it stays as it is.
- The clipboard is shared, for files, and for text up to 16 MB. TediOS gets what you copy on the PC at once, not only when you paste it, also passwords. To
  keep it apart, clear *Clipboard* in *Local Resources* of the client, or set `clipboard` to `false`.
- You hear what TediOS plays, about a tenth of a second later. *Local Resources*, *Remote audio* of the client turns that off, and so does `sound`.
- TediOS has the 256 characters of code page 437. Others become something similar: a euro sign is `EUR`, and what has nothing similar is `?`.
- By default, Windows keeps Alt+Tab and the Windows key for itself, unless the window fills your screen. That is a setting of the client, *Local Resources*, *Keyboard*.

The settings are in `AppData\RdpServ\Settings.yaml`, and are read at the start:

| Setting | Default | Meaning |
|---|---|---|
| `port` | 3389 | With another one, the client needs it: `10.0.0.5:3390` |
| `loginSeconds` | 120 | A client that has not logged in by then is disconnected |
| `startDesktop` | `true` | Start a desktop when somebody logs in and none is running. Without it, they see the shell |
| `followWindow` | `true` | Give the desktop the size of the window. Without it, the window has the size of the screen of TediOS |
| `clipboard` | `true` | Share the clipboard with the client, text and files |
| `drives` | `true` | Use the drives that the client shares |
| `sound` | `true` | Play what TediOS plays at the client |
| `log` | `true` | Print who connects |
| `logFile` | `true` | Write that to `AppData\RdpServ\Log.txt` too |

| Other file | What is in it |
|---|---|
| `Certificate.pem`, `Key.pem` | The certificate of the server and its key. Keep the second one secret. Without both, new ones are made, and clients warn again |
| `Password.yaml` | The password, as a hash |

**Security.** Everything is encrypted with [TLS](../Libraries/Tls.md), TLS 1.2 or 1.3. The old encryption of RDP is refused, and there is no NLA, where Windows
checks the password before it connects. Each wrong password makes the next answer to that address slower, up to 10 seconds, and 6 end the
connection. Like `sshserv`, it is for your own network: do not open its port to the internet.

In the source, `Source\Apps\RdpServ\Source`. The protocol is that of the document MS-RDPBCGR of Microsoft:

| File | What it does |
|---|---|
| `RdpServer` | Waits for connections, and knows who is logged in |
| `RdpSession` | One connection: the login, the picture, and its end. The picture and the input are those of [RemoteScreen](../API/RemoteScreen.md) |
| `RdpTransport`, `RdpPacket` | The encryption, and reading and writing messages |
| `RdpHandshake` | What both sides tell each other at the start |
| `RdpInput` | The keys and the mouse |
| `RdpChannel` | Messages of any length in one of the channels that a client can have next to the picture |
| `RdpClipboard` | The clipboard, a channel of its own: MS-RDPECLIP |
| `RdpFilesIn`, `RdpFilesOut` | Files on it, from the client and to it. Those from the client are a hidden [disk](../API/DriveServer.md) |
| `RdpDevices`, `RdpDrive` | The drives of the client, a channel too: MS-RDPEFS. Each is a [disk](../API/DriveServer.md) |
| `RdpNames` | Names and times of files, as Windows and as TediOS have them |
| `RdpSound` | What is played, a channel too: MS-RDPEA. See [Sound](../API/Sound.md) |
| `RdpWindowSize` | Hears when the window gets another size: MS-RDPEDISP, in a channel of MS-RDPEDYC |
| `Surface` | The picture, and which parts of it have changed |
| `ScreenView` | Puts the screen of the system in that picture |
| `BulkCompressor`, `PlanarCodec` | Make the picture smaller. The first finds what was sent before, which is best for forms and text. The second is for photos: MS-RDPEGDI |
| `LoginScreen`, `TextView` | What is drawn on it: the question for the password, and the screen in text mode |
| `RdpSettings` | The files in `AppData\RdpServ` |

### webserv

Serves the files of a directory to browsers, until Ctrl+C. With `start webserv` it runs in the background. To have it
always, check *Web server* in [Startup](#startup). It waits for an address when the network is not ready yet.

The site is in `AppData\WebServ\Site`, and the settings are in `AppData\WebServ\Settings.yaml`. They are read at the start: end it with
`kill` and start it again after a change. Changed files of the site appear at once.

| Setting | Default | Meaning |
|---|---|---|
| `port` | 80 | With another one, the address needs it: `http://10.0.0.5:8080/` |
| `root` | `Site` | The directory of the site, in `AppData\WebServ` or a complete path like `C:\Site` |
| `index` | `[index.html, index.htm]` | The page of a directory, the first one that is there |
| `listing` | `false` | Display what is in a directory without such a page, instead of 403 |
| `maxClients` | 32 | Connections at the same time, up to 256. Each has a thread. More get a 503 |
| `idleSeconds` | 15 | A connection that asks for nothing for this long is closed |
| `log` | `true` | Print each request: the time, the address, the status, the bytes and the path |
| `logFile` | `true` | Write them to `AppData\WebServ\Log.txt` too, with the date |
| `applications` | `/guestbook: GuestBook` | [Pages that are made by an application](#pages-made-by-applications) |
| `applicationSeconds` | 10 | An application that needs longer for a page is terminated |
| `maxUploadKB` | 1024 | The most that a browser can send to an application, up to 8192 |
| `types` | | The content type for more extensions, like `log: text/plain`. It also replaces one that is built in |

It does HTTP/1.1 with `GET` and `HEAD`, and `POST` for applications. Connections stay open for the next request, and files that the browser already has are not sent
again. Nothing outside of `root` can be reached. There is no HTTPS and there are no passwords: everybody on the network can read the site.

A file of up to 32 KB is only open while it is read. When a larger one can not be opened, the browser gets a 503.

The log file is written about once a second, so `kill` can lose the last lines. Ctrl+C does not. At 1 MB it becomes `LogOld.txt`, and a new one starts.

#### Pages made by applications

`applications` gives an address to an application, with its arguments:

```yaml
applications:
  /guestbook: GuestBook
  /network: IpConfig
  /: MyHomePage
```

What the application prints is the page. That works with any application that prints text and exits, like `ipconfig`: the browser displays its text. One that is
[made for it](../Libraries/Web.md) can make HTML, and gets what the visitor filled in. Addresses below the one in the list, like
`/guestbook/2`, go to the application too, except for `/`.

The application is started for each request, at the same time for several visitors. When it crashes, takes too long or ends with an exit code
that is not 0, the visitor gets an error, and the log says why. Only the applications in the list can be started, but those can do anything on this
system, for everybody on the network: choose them with care. Applications with forms are refused.

The guest book keeps its messages in `AppData\GuestBook\Messages.txt`, one in each line. To remove a message, remove its line.

## Names

An application has the name of its directory. `.bxe` (binary executable) is the extension of TediOS applications. Only the kernel is `KERNEL.BIN`,
since the boot loader loads it and it is not an application.

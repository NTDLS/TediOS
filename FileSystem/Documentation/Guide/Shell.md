# The shell

The shell is the command line of TediOS. It is an ordinary application, `Shell.bxe`, that the kernel starts first. On the desktop, *Cmd* displays
it in a window.

A line is one of the commands below, or starts the application with that name, with the rest as its arguments: `sha1 abc`. Capitals do not
matter. Names with spaces go in double quotes: `copy "My file.txt" C:\Backup`. In quotes, `""` is one
quote: `git commit -m "Say ""hi"""`.

A line that is typed has at most 1,535 characters. In a file or from a pipe it can have any length, and an application gets up to 1 MB of arguments.

## Completing names

Tab completes the name before the cursor with the first one that starts like it. Each Tab after that displays the next one, and Shift+Tab goes back.

- The first word of a command can be a command of the shell, or an application or batch file in the current directory or the `PATH`: `expl` becomes `Explore`.
- After `cd`, `md`, `rd` and `tree` only directories are found, after everything else also files.
- A path works too: with `cd c:\sys`, Tab makes `c:\System`. Type a `\` and press Tab again to go on in that directory.
- Names with spaces get their quotes.
- `*` and `?` can be in it: `type *.txt` and Tab goes through the text files.

This works in *Cmd*, on the console and over SSH.

## Finding an application

A name without a path is looked for in the current directory, and then in each directory of the `PATH`. `.bxe` is added. Use a path for a
application somewhere else: `d:\apps\hashcol abc`. An application starts in the current directory of the shell.

## Files

| Command | What it does |
|---|---|
| `dir [/B] [directory or files]` | Lists a directory, or the files that match: `dir *.txt`. `/B` displays only the names |
| `tree [/F] [directory]` | Displays the directories in it as a tree. `/F` also the files |
| `cd <directory>` | Changes the current directory. The prompt displays it with the capitals that it has on the disk |
| `c:` | Goes to another disk |
| `md <directory>` | Makes a directory |
| `rd [/S] [/Q] <directory>` | Removes an empty directory, or with `/S` one with everything in it. That asks first, unless `/Q` is there |
| `type <files>` | Displays text files |
| `echo <text>` | Displays the text. `echo.` is an empty line |
| `write <file>` | Makes a text file from what you type |
| `copy [/S] [/Y] <files> <to>` | Copies files. `/S` also copies the directories with everything in them |
| `move [/Y] <files> <to>` | Moves or renames files and directories, also to another disk. Ctrl+C stops it |
| `ren <name> <new name>` | Renames a file or directory |
| `del [/Q] <files>` | Deletes files |

`*` in a name stands for any characters, and `?` for one: `copy *.txt D:\Backup`. When a file would be replaced, `copy` and `move` ask: Yes, No or All. So does
`del` when all files of a directory would go. `/Y` and `/Q` leave the questions out. In a pipe nobody can answer, and nothing is replaced without them.

## Pipes and files

What a command or an application prints can go to a file or to another application:

| Line | What it does |
|---|---|
| `dir > list.txt` | Writes the text to a file, and replaces it. `> nul` throws the text away |
| `echo more >> list.txt` | Adds it to the end of the file |
| `sort < list.txt` | The application gets the file as its input, in place of the keyboard |
| `git log \| find "fix" \| more` | Each one gets the text of the one before it, while that still runs. Up to 8 |

These are made for the right side of a pipe:

| Application | What it does |
|---|---|
| `more [files]` | Stops after each screen. Space is the next one, Enter the next line, Q ends it |
| `find "text" [files]` | Only the lines with the text. `/I` ignores capitals, `/V` the lines without it, `/N` with numbers, `/C` only counts. The exit code is 0 if there were any, 1 if not |
| `sort [files]` | Sorts lines. `/R` backwards, `/N` by their numbers, `/U` each only once, `/C` capitals matter |
| `clip` | Copies the text to [the clipboard](../API/Clipboard.md). Without a pipe, it displays what is in it |

- `>`, `<` and `|` in double quotes are text: `echo "a > b"`.
- Every application can be on the left side. One that asks for a line of text can also be on the right side.
- `sort < a.txt > a.txt` works: the file is written when the first text comes.
- Error messages go the same way as the other text.

## Running processes at the same time

| Command | What it does |
|---|---|
| `start <application> [arguments]` | Starts an application on a console of its own, and displays its id |
| `switch <id>` | Displays that console. Alt+F1 comes back to the shell |
| `ps` | Displays the processes: the id, the one that started it, the CPU, threads, CPU time and memory |
| `libs` | Displays the [libraries](../Kernel/Libraries.md) in memory: how many processes use each, and what they share |
| `kill <id>` | Terminates a process, and those that it runs |
| `wait <id>` | Waits until it has ended. Ctrl+C stops waiting |

```
start hashcol abc
ps
switch 5
```

There is no limit but memory. Keys, the mouse and Ctrl+C go to the console in front. An application in the background keeps running, and its
text appears when its console comes to the front. When a started process exits, its console and its text are gone,
unless it is in front: then it stays until Alt+F1. The log has the text, also why a process crashed.

## Variables

| Command | What it does |
|---|---|
| `set` | Displays all |
| `set NAME` | Displays one |
| `set NAME=value` | Sets one. `set NAME=` removes it |
| `path` | Displays the `PATH` |
| `path C:\Tools;%PATH%` | Adds a directory to it. `path ;` clears it |
| `where <name>` | Displays which application or batch file a name would start |

`%NAME%` in a line is replaced by the value. An application gets a copy of the variables of the application that started it.
What it changes does not come back.

## The system

| Command | What it does |
|---|---|
| `now`, `date`, `time` | The clock |
| `tickcount` | Milliseconds since the start |
| `memory` | The memory of the PC |
| `ver` | The version |
| `cls` | Clears the screen |
| `help` | Displays the commands |
| `reboot` | Restarts the PC, at once |
| `exit` | Ends the shell. In *Cmd*, that closes the window. The first one ends TediOS: the PC restarts |

For tests: `@crash` and `@crash2` crash the shell, `prints` prints a lot, and `@createfiles` makes many files.

## Keys

| Key | What it does |
|---|---|
| Ctrl+C | Stops the command or application. In *Cmd*, it copies if text is selected |
| Ctrl+V, Shift+Insert | Types what is in [the clipboard](../API/Clipboard.md). Several lines run one after the other |
| Alt+F1 | Goes to the first shell, from any console |

## Startup.bat

When the shell starts, it runs the commands in `System\Startup.bat` of the disk that TediOS started from (the CD, the USB stick or the
hard disk). It is a [batch file](BatchFiles.md). This is what comes with TediOS:

```bat
@ECHO OFF
REM Commands that run when TediOS starts. Remove the REM from a line to use it.
PATH C:\Tools;%PATH%
REM start webserv
REM start sshserv
REM start rdpserv
install /StartIfNotInstalled
start scheduler
desktop
```

`install /StartIfNotInstalled` ends at once when a disk has TediOS installed on it. Otherwise, as on the CD and on the USB stick, it shows
[the installer](Installing.md#on-a-hard-disk). When the user chooses *Exit (Run Live)*, the next lines run. So TediOS starts with the desktop.
Remove the last line to start with the shell. Things to add: `ipconfig /static ...` for a fixed
address, or `start fileserv`, before `desktop`. `sshserv` needs [a password or a key](Applications.md#sshserv) first, and `rdpserv` [a password](Applications.md#rdpserv).

Use `start` for an application that keeps running, like a server: it gets a console of its own in the background, and the next line runs at
once. Without `start`, the lines after it wait until it has ended. `ps` displays its id, `switch` its text, and `kill` ends it.

The file comes from `FileSystem\System` of the source. `install` does not replace one that is there. If the disk that TediOS started from has none, `C:` is used, and without that it does not run,
and the `PATH` has `\Apps`, `\Apps\VisualDev\IDE` and `\Apps\VisualDev\Compiler` of the disk that TediOS started from, `C:`, `D:` and `X:`. The shell in *Cmd* does not run it either: `shell NOSTARTUP` leaves it out.

`shell /C <command>` runs one command and ends, with the exit code of the application. It is 127 for an unknown command, and 126 if the application
could not be started or crashed. `sshserv` uses this.

Everything else about `.bat` files is in [Batch files](BatchFiles.md).

## In the source

`Source\Apps\Shell\Source`. `CommandShell.cpp` has the commands, `FileCommands.cpp` those for files, and `Pipeline.cpp` does `|`, `<` and `>`. `Command.cpp`,
`Statements.cpp` and `BatchFile.cpp` are for [batch files](BatchFiles.md#in-the-source).

| Constant | Value | Meaning |
|---|---|---|
| `STARTUP_FILE` | `System\Startup.bat` | What runs at the start, on the disk that TediOS started from or else on `C:` |
| `NO_STARTUP_FILE` | `NOSTARTUP` | The argument that leaves it out |
| `ONE_COMMAND` | `/C ` | The argument to run one command |
| `DEFAULT_PATH` | `C:\Apps;D:\Apps;X:\Apps` | The `PATH` before the startup file |
| `DIR_ENTRIES_PER_CALL` | 16 | How many files `dir` asks for at once |
| `COPY_BUFFER_SIZE` | 32768 | How much `copy` reads at once |

To add a command, add it to `CommandShell::ExecuteCommand()`, `IsShellCommand()` and `DisplayHelp()`. An application of its own is nearly always better.

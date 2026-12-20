# The shell

The shell is the command line of TediOS. It is an ordinary program, `SHELL.BXE`, that the kernel starts first. On the desktop, *Cmd* shows
it in a window.

A line is one of the commands below, or starts the program with that name, with the rest as its arguments: `sha1 abc`. Capitals do not
matter. Names with spaces go in double quotes: `copy "My file.txt" C:\Backup`.

## Finding a program

A name without a path is looked for in the current folder, and then in each folder of the `PATH`. `.BXE` is added. Use a path for a
program somewhere else: `d:\apps\hashcol abc`. A program starts in the current folder of the shell.

## Files

| Command | What it does |
|---|---|
| `dir [folder]` | Lists a folder |
| `cd <folder>` | Changes the current folder |
| `c:` | Goes to another disk |
| `md <folder>`, `rd <folder>` | Makes or removes a folder. Only an empty one can be removed |
| `type <file>` | Shows a text file |
| `write <file>` | Makes a text file from what you type |
| `copy <from> <to>` | Copies a file |
| `move <from> <to>` | Moves or renames a file or folder, also to another disk. Ctrl+C stops it |
| `ren <name> <new name>` | Renames a file or folder |
| `del <file>` | Deletes a file |

## Programs that run at the same time

| Command | What it does |
|---|---|
| `start <program> [arguments]` | Starts a program on a console of its own, and shows its id |
| `switch <id>` | Shows that console. Alt+F1 comes back to the shell |
| `ps` | Lists the programs: the id, the one that started it, the CPU, threads, CPU time and memory |
| `kill <id>` | Ends a program, and those that it runs |
| `wait <id>` | Waits until it has ended. Ctrl+C stops waiting |

```
start hashcol abc
ps
switch 5
```

There is no limit but memory. Keys, the mouse and Ctrl+C go to the console in front. A program in the background keeps running, and its
text appears when its console comes to the front. When a started program ends, its console and its text are gone,
unless it is in front: then it stays until Alt+F1. The log has the text, also why a program crashed.

## Variables

| Command | What it does |
|---|---|
| `set` | Lists all |
| `set NAME` | Shows one |
| `set NAME=value` | Sets one. `set NAME=` removes it |
| `path` | Shows the `PATH` |
| `path C:\Tools;%PATH%` | Adds a folder to it. `path ;` clears it |

`%NAME%` in a line is replaced by the value, and `%%` is a `%`. A program gets a copy of the variables of the program that started it.
What it changes does not come back.

## The system

| Command | What it does |
|---|---|
| `now`, `date`, `time` | The clock |
| `tickcount` | Milliseconds since the start |
| `memory` | The memory of the PC |
| `ver` | The version |
| `cls` | Clears the screen |
| `help` | Lists the commands |
| `reboot` | Restarts the PC, at once |
| `exit` | Ends the shell. In *Cmd*, that closes the window. The first one ends TediOS: the PC restarts |

For tests: `@crash` and `@crash2` crash the shell, `prints` prints a lot, and `@createfiles` makes many files.

## Keys

| Key | What it does |
|---|---|
| Ctrl+C | Stops the command or program |
| Alt+F1 | Goes to the first shell, from any console |

## AUTOEXEC.BAT

When the shell starts, it runs the commands in `C:\System\AUTOEXEC.BAT`, one for each line. Lines that start with `REM` or `::` are
skipped. This is what comes with TediOS:

```bat
REM Commands that run when TediOS starts. Remove REM from a line to use it.
path C:\Tools;%PATH%
REM start webserv
REM start sshserv
start scheduler
desktop
```

So TediOS starts with the desktop. Remove the last line to start with the shell. Things to add: `ipconfig /static ...` for a fixed
address, or `start fileserv`, before `desktop`. `sshserv` needs [a password or a key](Programs.md#sshserv) first.

Use `start` for a program that keeps running, like a server: it gets a console of its own in the background, and the next line runs at
once. Without `start`, the lines after it wait until it has ended. `ps` shows its id, `switch` its text, and `kill` ends it.

The file comes from `FileSystem\System` of the source. `install` does not replace one that is there. Without a disk `C:` it does not run,
and the `PATH` is `C:\Apps;D:\Apps;X:\Apps`. The shell in *Cmd* does not run it either: `shell NOSTARTUP` leaves it out.

`shell /C <command>` runs one command and ends, with the exit code of the program. It is 127 for an unknown command, and 126 if the program
could not be started or crashed. `sshserv` uses this.

There are no batch files otherwise: no `if`, no `goto`, and a `.BAT` file can not be started.

## In the source

`Source\Apps\Shell\Source`. `CommandShell.cpp` has the commands, and `FileCommands.cpp` those for files.

| Constant | Value | Meaning |
|---|---|---|
| `CONSOLE_CMD_SIZE` | 512 | The longest line |
| `STARTUP_FILE` | `C:\System\AUTOEXEC.BAT` | What runs at the start |
| `NO_STARTUP_FILE` | `NOSTARTUP` | The argument that leaves it out |
| `ONE_COMMAND` | `/C ` | The argument to run one command |
| `DEFAULT_PATH` | `C:\Apps;D:\Apps;X:\Apps` | The `PATH` before the startup file |
| `DIR_ENTRIES_PER_CALL` | 16 | How many files `dir` asks for at once |
| `COPY_BUFFER_SIZE` | 32768 | How much `copy` reads at once |

To add a command, add it to `CommandShell::Execute()` and to `DisplayHelp()`. A program of its own is nearly always better.

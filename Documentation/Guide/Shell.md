# The shell

The shell is the command line of TediOS. It is an ordinary application, `SHELL.BXE`, that the kernel starts first. On the desktop, *Cmd* displays
it in a window.

A line is one of the commands below, or starts the application with that name, with the rest as its arguments: `sha1 abc`. Capitals do not
matter. Names with spaces go in double quotes: `copy "My file.txt" C:\Backup`.

## Finding an application

A name without a path is looked for in the current directory, and then in each directory of the `PATH`. `.BXE` is added. Use a path for a
application somewhere else: `d:\apps\hashcol abc`. An application starts in the current directory of the shell.

## Files

| Command | What it does |
|---|---|
| `dir [directory]` | Lists a directory |
| `cd <directory>` | Changes the current directory |
| `c:` | Goes to another disk |
| `md <directory>`, `rd <directory>` | Makes or removes a directory. Only an empty one can be removed |
| `type <file>` | Displays a text file |
| `write <file>` | Makes a text file from what you type |
| `copy <from> <to>` | Copies a file |
| `move <from> <to>` | Moves or renames a file or directory, also to another disk. Ctrl+C stops it |
| `ren <name> <new name>` | Renames a file or directory |
| `del <file>` | Deletes a file |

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

`%NAME%` in a line is replaced by the value, and `%%` is a `%`. An application gets a copy of the variables of the application that started it.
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
| Ctrl+C | Stops the command or application |
| Alt+F1 | Goes to the first shell, from any console |

## Startup.sh

When the shell starts, it runs the commands in `System\Startup.sh` of the disk that TediOS started from (the CD, the USB stick or the
hard disk), one for each line. Lines that start with `#` are skipped,
and so are those with `REM` or `::`. This is what comes with TediOS:

```sh
# Commands that run when TediOS starts. Remove the # from a line to use it.
path C:\Tools;%PATH%
#start webserv
#start sshserv
install /StartIfNotInstalled
start scheduler
desktop
```

`install /StartIfNotInstalled` ends at once when a disk has TediOS installed on it. Otherwise, as on the CD and on the USB stick, it shows
[the installer](Installing.md#on-a-hard-disk). When the user chooses *Exit (Run Live)*, the next lines run. So TediOS starts with the desktop.
Remove the last line to start with the shell. Things to add: `ipconfig /static ...` for a fixed
address, or `start fileserv`, before `desktop`. `sshserv` needs [a password or a key](Applications.md#sshserv) first.

Use `start` for an application that keeps running, like a server: it gets a console of its own in the background, and the next line runs at
once. Without `start`, the lines after it wait until it has ended. `ps` displays its id, `switch` its text, and `kill` ends it.

The file comes from `FileSystem\System` of the source. `install` does not replace one that is there. If the disk that TediOS started from has none, `C:` is used, and without that it does not run,
and the `PATH` is `C:\Apps;D:\Apps;X:\Apps`. The shell in *Cmd* does not run it either: `shell NOSTARTUP` leaves it out.

`shell /C <command>` runs one command and ends, with the exit code of the application. It is 127 for an unknown command, and 126 if the application
could not be started or crashed. `sshserv` uses this.

There are no scripts otherwise: no `if`, no `goto`, and another `.sh` file can not be started.

## In the source

`Source\Apps\Shell\Source`. `CommandShell.cpp` has the commands, and `FileCommands.cpp` those for files.

| Constant | Value | Meaning |
|---|---|---|
| `CONSOLE_CMD_SIZE` | 512 | The longest line |
| `STARTUP_FILE` | `System\Startup.sh` | What runs at the start, on the disk that TediOS started from or else on `C:` |
| `NO_STARTUP_FILE` | `NOSTARTUP` | The argument that leaves it out |
| `ONE_COMMAND` | `/C ` | The argument to run one command |
| `DEFAULT_PATH` | `C:\Apps;D:\Apps;X:\Apps` | The `PATH` before the startup file |
| `DIR_ENTRIES_PER_CALL` | 16 | How many files `dir` asks for at once |
| `COPY_BUFFER_SIZE` | 32768 | How much `copy` reads at once |

To add a command, add it to `CommandShell::Execute()` and to `DisplayHelp()`. An application of its own is nearly always better.

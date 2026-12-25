# Batch files

The [shell](Shell.md) runs `.bat` files, with the commands and the syntax of Windows. So a batch file can work on both, and that is what it is for: `Build.bat` of TediOS is the
same file on Windows and [in TediOS](Building.md#in-tedios).

```bat
@ECHO OFF
REM Copies the text files of each directory.
SETLOCAL
IF "%~1"=="" (
	ECHO Usage: %~n0 ^<directory^>
	EXIT /B 1
)
FOR /D %%D IN ("%~1\*") DO CALL :CopyOne "%%D" || EXIT /B 1
EXIT /B 0

:CopyOne
IF NOT EXIST "%~1\*.txt" EXIT /B 0
MD "Backup\%~nx1"
COPY /Y "%~1\*.txt" "Backup\%~nx1" > NUL
```

A batch file starts like an application, by its name, with or without `.bat`: in the current directory, then in each directory of the `PATH`. If both are there, the
application starts.

## Commands

All [commands of the shell](Shell.md), and these:

| Command | What it does |
|---|---|
| `a & b`, `a && b`, `a \|\| b` | Runs both, `b` only if `a` worked, `b` only if it did not. They also work without a batch file |
| `( ... )` | Several commands, also on several lines, in the place of one |
| `if [not] exist <name>` | A file, a directory, or a pattern that something matches |
| `if [not] defined <variable>` | |
| `if [not] errorlevel <number>` | The last exit code is that number or higher |
| `if [/i] [not] a==b` | Compares texts. `/i` ignores capitals |
| `if [/i] a equ b` | Also `neq`, `lss`, `leq`, `gtr` and `geq`. As numbers, if both are |
| `... else ...` | After a block |
| `for %%A in (a b *.txt) do` | Texts, and the files that match a pattern |
| `for /d %%A in (*) do` | Directories |
| `for /l %%A in (1,1,10) do` | Numbers: the first, the step, the last |
| `for /f "options" %%A in (file) do` | The lines of a file, of a `"text"`, or of a `'command'`. Options: `tokens=1,3-4*`, `delims=`, `eol=`, `skip=`, `usebackq` |
| `call file [arguments]` | Runs another batch file, and comes back. Without `call` it does not come back |
| `call :label [arguments]` | The same with a part of this file, until `exit /b` or its end |
| `goto label`, `goto :eof` | Continues there. `:eof` is the end of the file |
| `exit /b [code]` | Ends the batch file, or what was called. Without `/b` it ends the shell |
| `setlocal`, `endlocal` | Changes of variables and of the directory in between do not stay. The end of the file is an `endlocal` too |
| `shift` | `%2` becomes `%1`, and so on |
| `pause` | Waits for a key |
| `rem`, `::` | A comment |
| `@command`, `echo off` | Does not display the command before it runs |

In a line, `^` makes the next character a part of the text. At the end of a line, the command continues on the next one.

## Values

| Written as | What it is |
|---|---|
| `%NAME%` | A variable. In a batch file, nothing if there is none |
| `%1` to `%9`, `%0`, `%*` | The arguments, the name of the batch file, and all arguments |
| `%~1` | Without the quotes around it |
| `%~dp0`, `%~nx1`, `%%~fA` | Parts of a path: `d` the disk, `p` the directory, `n` the name, `x` the extension, `f` all of it. `z` is the size of the file |
| `%ERRORLEVEL%`, `%CD%`, `%RANDOM%` | The last exit code, the current directory, a number up to 32767 |
| `%TEMP%` | A directory for temporary files. It is made when it is used first |
| `%OS%` | `TediOS`. On Windows it is `Windows_NT` |
| `%%` | A `%` |

As on Windows, the variables of a block are replaced before any of it runs.

## Different from Windows

- **Names of applications.** `x86_64-elf-objcopy.exe` and `"%TOOLS%\nasm.exe"` start `objcopy` and `nasm` of TediOS, wherever `TOOLS` is: the directory, `.exe` and the
  `x86_64-elf-` in front do not count. `if exist` is true for a name with `.exe` when there is such an application. So a batch file with the
  tools of Windows in it needs no change.
- **Spaces at the end** of a command do not count: `echo one & echo two` displays `one` without the space.
- **Errors are text.** There is no separate output for them: `2>nul` and `2>&1` are allowed and do nothing.
- **Not there:** `%DATE%`, `%TIME%`, `set /a` and `set /p`, `%NAME:~0,3%` and `%NAME:a=b%`, `!NAME!`, `for /r`, `choice`, and `.cmd`.
- A mistake ends all batch files, with the file and the line, like `C:\Build.bat, line 12: A ) is missing.`

## Limits

| What | At most |
|---|---|
| All environment variables together | `ENV_MAX_SIZE`, 32 KB |
| Batch files and labels that call each other | 200 |
| A batch file | 16 MB |
| Applications between `\|` | 8 |

## In the source

In `Source\Apps\Shell\Source`: `Command.cpp` makes a tree of the text of a command, `Statements.cpp` runs it, and `BatchFile.cpp` has the arguments, the variables and
`setlocal`.

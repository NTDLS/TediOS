# Applications

`API/Applications.h`. What an application knows about itself, and starting other ones.

## Arguments

| Function | What it does |
|---|---|
| `GetArguments()` | All that was typed after the name, as one text |
| `NextArgument(&sArguments, sOut, uMaxSize)` | Takes the next word of it. `false` if there is none. It is cut off if it does not fit: for a path, `APPLICATION_MAX_PATH` is enough |
| `TakeArgument(&sArguments)` | The same for a word of any length. Release it with `free()`. `NULL` if there is none |
| `GetFileArgument(sOut)` | The only argument of an application that opens a file: a path, with or without quotes. Empty if there is none |
| `AddArgument(sText, uMaxSize, sWord)` | Adds a word to the arguments for another application, with quotes if it needs them. `false` if it does not fit |
| `JoinArguments(uCount, psWords)` | Makes one text of all these words. Release it with `free()` |

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	bool bQuiet = false;
	char sWord[APPLICATION_MAX_PATH];
	const char *sArguments = GetArguments();
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "-q") == 0)
		{
			bQuiet = true;
			continue;
		}
		char sPath[APPLICATION_MAX_PATH];
		if(FullPath(sWord, sPath) && !bQuiet)
		{
			printf("\n%s", sPath);
		}
	}
	return 0;
}
```

Words are separated by spaces or tabs. A word in double quotes can contain them, and `""` in there is one quote:

| Typed | The words |
|---|---|
| `a "b c"` | `a` and `b c` |
| `"say ""hi"""` | `say "hi"` |
| `a ""` | `a` and an empty one |
| `"C:\My Files\"` | `C:\My Files\`. A `\` is a character like any other |

The arguments can have any length up to `PROCESS_MAX_ARGUMENTS`, 1 MB with the 0. Longer ones are never cut off: the application does not start, with the result
`PROCESS_LONG_ARGUMENTS`. So there is no buffer that is always large enough: use `GetArguments()` itself, or `DuplicateText()` for a copy.

## Starting applications

| Function | What it does |
|---|---|
| `RunApplication(sPath, sArguments, &iExitCode, uInputId)` | Runs it on the console of this process, and returns when it has ended, with a [result](#processresult). The exit code can be left out, and the input: then it has that of this process |
| `StartApplication(sPath, sArguments, &uId)` | Starts it at the same time, on a console of its own. `PROCESS_EXITED` means that it started |
| `WaitProcess(uId, uTimeout, &iExitCode)` | Waits until it has ended. `&iExitCode` can be `NULL`. `PROCESS_RUNNING` if the time was up, or after Ctrl+C |
| `KillProcess(uId)` | Terminates it, and the applications that it runs |
| `ShowProcess(uId)` | Brings its console to the front. Alt+F1 goes back to the shell |
| `ListProcesses(pOut, uMaxCount)` | All running processes, as `PROCESSINFO`. Returns how many there are, also those that did not fit |
| `GetProcessId()` | The id of this process |
| `IsFormApplication(sPath)` | It uses forms, so it needs a desktop |
| `ListLibraries(pOut, uMaxCount)` | The [libraries](../Kernel/Libraries.md) in memory, as `LIBRARYINFO`. Returns how many there are, also those that did not fit |
| `ListDrivers(pOut, uMaxCount)` | The [drivers](../Kernel/Drivers.md) in `System\Drivers`, as `DRIVERLISTITEM`, also those that are not used. Returns how many there are |
| `HostedConsole::Start()` | Starts it and displays its console yourself, see [Desktop](Desktop.md#hostedconsole) |
| `PipedProcess` | Starts it and [reads what it prints](#reading-what-an-application-prints) |

The path is complete: `FindApplication()` finds it. `AddArgument()` puts quotes around a name with spaces:

```cpp
static bool OpenInNotepad(const char *sFile)
{
	char sApplication[APPLICATION_MAX_PATH];
	char sArguments[PATH_ARGUMENT_SIZE] = ""; //Has room for every path.
	uint uId;
	return AddArgument(sArguments, sizeof(sArguments), sFile) && FindInstalledApplication("notepad", sApplication) && StartApplication(sApplication, sArguments, &uId) == PROCESS_EXITED;
}
```

An application on a desktop that starts another one gives it the same desktop. In an application with forms, use `StartApplication()`: `RunApplication()`
would stop the forms until it ends. It starts in the current directory of this application, with a copy of its variables.

To get the exit code of a started application, call `WaitProcess()` before it exits. Once it has ended, the kernel can free it, and the result is
`PROCESS_NOT_FOUND`.

## Reading what an application prints

`PipedProcess` starts an application whose text does not go to a screen, but to this application:

```cpp
static void ShowPing(const char *sPath)
{
	PipedProcess Process;
	char sText[513];
	uint uBytes;
	int iExitCode;
	if(Process.Start(sPath, "127.0.0.1 1") != PROCESS_EXITED)
	{
		return;
	}
	while((uBytes = Process.Read(sText, sizeof(sText) - 1)) != 0 && uBytes != PIPE_TIMEOUT && uBytes != PIPE_ERROR)
	{
		sText[uBytes] = '\0';
		printf("%s", sText);
	}
	if(Process.Close(&iExitCode) == PROCESS_EXITED)
	{
		printf("\nExit code %d", iExitCode);
	}
}
```

| Function | What it does |
|---|---|
| `Start(sPath, sArguments, pInput, uInputBytes)` | Like `StartApplication()`. The input is optional, up to `PIPE_MAX_INPUT` (16 MB) |
| `StartWithInput(sPath, sArguments, uInputId)` | The input comes while it runs, see [below](#giving-an-application-its-input) |
| `Read(pOut, uBytes, uTimeout)` | Waits for text, and returns the bytes. 0 when the process has exited and all was read, `PIPE_TIMEOUT` if the time was up or after Ctrl+C, or `PIPE_ERROR` |
| `Close(&iExitCode)` | How it ended, a [result](#processresult). If it still runs, this ends it and returns `PROCESS_RUNNING`. The destructor does the same |
| `Id()` | Its id, 0 if there is none |
| `GetPipeInput(pOut, uBytes)` | For the application that was started: the next bytes of its input. Waits until there are some. 0 at the end, if there is none, or after Ctrl+C |
| `HasPipeInput()` | This application has an input |
| `IsOutputPiped()` | What this application prints goes to another one or to a file. Then leave out questions, progress and colors |

It also gets the text of the applications that this one runs with `RunApplication()`. Colors and positions on the screen are lost. An application that
prints more than 16 KB waits until that is read. When this process exits, so does the other one.

## Giving an application its input

A `ProcessInput` is what `|` and `<` of [the shell](../Guide/Shell.md#pipes-and-files) use. The other application reads while this one still writes:

```cpp
ProcessInput Input;
PipedProcess Process;
if(Input.Create() && Process.StartWithInput(sPath, "", Input.Id()) == PROCESS_EXITED)
{
	Input.Write("b\na\n", 4);
	Input.End();
}
```

| Function | What it does |
|---|---|
| `Create(uSize = 65536)` | Holds this many bytes that were not read yet. `false` without memory |
| `Write(pIn, uBytes)` | Waits while it is full. `false` after Ctrl+C, or if nobody reads it any more |
| `End()` | That was all: the other application gets the rest, and then the end. It can also be started after this |
| `Close()` | Nothing will be started with it any more. The destructor does this too |
| `Id()` | For `StartWithInput()` and `RunApplication()` |

- Who writes a lot and also reads the text of that process has to do one of them in a thread. Otherwise both wait for each other.
- An application that asks for a line with [`Keyboard::GetText()`](Keyboard.md) gets it from its input, without a change. For a filter, `TextInput` in
  [Files](Files.md#lines-of-text) reads lines of any length.

## PROCESSRESULT

| Result | Value | Meaning |
|---|---|---|
| `PROCESS_EXITED` | 0 | It ended by itself. From `StartApplication()`: it was started |
| `PROCESS_CRASHED` | 1 | It did something wrong, and the kernel terminated it. Its console and the log display why |
| `PROCESS_FILE_ERROR` | 2 | The file could not be read, see `FileSystem::LastErrorText()` |
| `PROCESS_INVALID` | 3 | The file is not an application, or it is damaged |
| `PROCESS_WRONG_VERSION` | 4 | It was built for another version of TediOS |
| `PROCESS_NO_MEMORY` | 5 | There is not enough memory |
| `PROCESS_KILLED` | 6 | `KillProcess()` ended it |
| `PROCESS_RUNNING` | 7 | It has not ended yet |
| `PROCESS_NOT_FOUND` | 8 | There is no application with that id |
| `PROCESS_NO_LIBRARY` | 9 | A [library](../Kernel/Libraries.md) that it uses is missing |
| `PROCESS_WRONG_LIBRARY` | 10 | It was built with another version of a library |
| `PROCESS_LONG_ARGUMENTS` | 11 | The arguments are longer than `PROCESS_MAX_ARGUMENTS` |

`StartErrorText(uResult)` makes a text of it, to put after the name of the application: "needs the library CARDS.BXL, which is missing".

## PROCESSINFO

| Member | Meaning |
|---|---|
| `uId`, `uParentId` | Its id, and the one of the application that started it. 0 is the kernel |
| `uState` | `PROCESSSTATE_RUNNING` (0) or `PROCESSSTATE_WAITING` (1) |
| `uCpu` | The CPU that it is on, or was on last, from 0 |
| `uCpuTime` | Milliseconds that it has used, all threads together |
| `uThreads`, `uMemory` | How many threads, and how many bytes |
| `sPath` | Its file, cut off at `PROCESSINFO_PATH` (128) |

## Paths

| Function | What it does |
|---|---|
| `GetApplicationPath()` | The file of this application, like `C:\Apps\Edit.bxe` |
| `GetCurrentDirectory()` | The current directory. Empty if there is none |
| `SetCurrentDirectory(sPath)` | Changes it, for this application only. A complete path. It gets the capitals that it has on the disk |
| `FullPath(sPath, sOut)` | Makes a complete path of one that can be relative to the current directory, with `.` and `..`. Does not look if it exists |
| `FindApplication(sName, sOut)` | Finds an application like the shell: a path, or a name in the current directory and in the `PATH`. Adds `.bxe`. `x86_64-elf-ld.exe` finds `ld`, see [Batch files](../Guide/BatchFiles.md#different-from-windows) |
| `FindBatchFile(sName, sOut)` | The same for a [batch file](../Guide/BatchFiles.md). Only the shell can run it |
| `FindInstalledApplication(sName, sOut)` | The same, and then next to this application: for one that comes with TediOS |
| `FindSystemFile(sName, sOut)` | A file or directory that comes with TediOS, like `System\Icons`: on the disk of this application, next to one of the directories that it is in, or else on `C:`, the CD or `X:` |

`sOut` needs room for `APPLICATION_MAX_PATH` (512) characters. `APPLICATION_EXTENSION` is `".bxe"`.

`GetArguments()`, `GetApplicationPath()` and `GetCurrentDirectory()` return the same memory every time: copy it to keep it.

## Environment variables

| Function | What it does |
|---|---|
| `GetEnv(sName, sOut, uMaxSize)` | The value. `false` if there is no such variable |
| `GetEnv(sName)` | The same, of any length, for `free()`. `NULL` if there is none |
| `SetEnv(sName, sValue)` | Sets it, and an empty value removes it. `false` if the name is not valid, or there is no room |
| `GetEnvAt(uIndex, sOut, uMaxSize)` | `NAME=value` of each, from 0. `false` after the last |
| `GetEnvAt(uIndex)` | The same, of any length, for `free()`. `NULL` after the last |

Names are letters, digits and `_`, up to `ENV_MAX_NAME` (32) with the 0. Capitals do not matter. All together can be `ENV_MAX_SIZE` (32 KB). An application has its own copy: changes are only seen by applications that it starts afterwards.

# Applications

`API/Programs.h`. What an application knows about itself, and starting other ones.

## Arguments

| Function | What it does |
|---|---|
| `GetArguments()` | All that was typed after the name, as one text |
| `NextArgument(&sArguments, sOut, uMaxSize)` | Takes the next word of it, or the text between double quotes. `false` if there is none |

```cpp
#include "../../../Common/Program/API.h"
#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

extern "C" int ProgramMain(void)
{
	bool bQuiet = false;
	char sWord[PROGRAM_MAX_PATH];
	const char *sArguments = GetArguments();
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "-q") == 0)
		{
			bQuiet = true;
			continue;
		}
		char sPath[PROGRAM_MAX_PATH];
		if(FullPath(sWord, sPath) && !bQuiet)
		{
			printf("\n%s", sPath);
		}
	}
	return 0;
}
```

`PROGRAM_MAX_ARGUMENTS` is 512 characters, with the 0. There is no way to have a `"` in an argument.

## Starting applications

| Function | What it does |
|---|---|
| `RunProgram(sPath, sArguments, &iExitCode)` | Runs it on the console of this process, and returns when it has ended, with a [result](#programresult). The exit code can be left out |
| `StartProgram(sPath, sArguments, &uId)` | Starts it at the same time, on a console of its own. `PROGRAM_EXITED` means that it started |
| `WaitProgram(uId, uTimeout, &iExitCode)` | Waits until it has ended. `PROGRAM_RUNNING` if the time was up, or after Ctrl+C |
| `KillProgram(uId)` | Terminates it, and the applications that it runs |
| `ShowProgram(uId)` | Brings its console to the front. Alt+F1 goes back to the shell |
| `ListPrograms(pOut, uMaxCount)` | All running processes, as `PROGRAMINFO`. Returns how many there are, also those that did not fit |
| `GetProgramId()` | The id of this process |
| `IsWindowProgram(sPath)` | It uses forms, so it needs a desktop |
| `HostedConsole::Start()` | Starts it and displays its console yourself, see [Desktop](Desktop.md#hostedconsole) |
| `PipedProgram` | Starts it and [reads what it prints](#reading-what-an-application-prints) |

The path is complete: `FindProgram()` finds it. A name with spaces goes in quotes in the arguments:

```cpp
static bool OpenInNotepad(const char *sFile)
{
	char sProgram[PROGRAM_MAX_PATH];
	char sArguments[PROGRAM_MAX_ARGUMENTS];
	uint uId;
	snprintf(sArguments, sizeof(sArguments), "\"%s\"", sFile);
	return FindInstalledProgram("notepad", sProgram) && StartProgram(sProgram, sArguments, &uId) == PROGRAM_EXITED;
}
```

An application on a desktop that starts another one gives it the same desktop. In an application with forms, use `StartProgram()`: `RunProgram()`
would stop the forms until it ends. It starts in the current directory of this application, with a copy of its variables.

To get the exit code of a started application, call `WaitProgram()` before it exits. Once it has ended, the kernel can free it, and the result is
`PROGRAM_NOT_FOUND`.

## Reading what an application prints

`PipedProgram` starts an application whose text does not go to a screen, but to this application:

```cpp
static void ShowPing(const char *sPath)
{
	PipedProgram Program;
	char sText[513];
	uint uBytes;
	int iExitCode;
	if(Program.Start(sPath, "127.0.0.1 1") != PROGRAM_EXITED)
	{
		return;
	}
	while((uBytes = Program.Read(sText, sizeof(sText) - 1)) != 0 && uBytes != PIPE_TIMEOUT && uBytes != PIPE_ERROR)
	{
		sText[uBytes] = '\0';
		printf("%s", sText);
	}
	if(Program.Close(&iExitCode) == PROGRAM_EXITED)
	{
		printf("\nExit code %d", iExitCode);
	}
}
```

| Function | What it does |
|---|---|
| `Start(sPath, sArguments, pInput, uInputBytes)` | Like `StartProgram()`. The input is optional, up to `PIPE_MAX_INPUT` (16 MB) |
| `Read(pOut, uBytes, uTimeout)` | Waits for text, and returns the bytes. 0 when the process has exited and all was read, `PIPE_TIMEOUT` if the time was up or after Ctrl+C, or `PIPE_ERROR` |
| `Close(&iExitCode)` | How it ended, a [result](#programresult). If it still runs, this ends it and returns `PROGRAM_RUNNING`. The destructor does the same |
| `Id()` | Its id, 0 if there is none |
| `GetPipeInput(pOut, uBytes)` | For the application that was started: the next bytes of its input. 0 at the end, or if there is none |

It also gets the text of the applications that this one runs with `RunProgram()`. Colors and positions on the screen are lost. An application that
prints more than 16 KB waits until that is read. When this process exits, so does the other one.

## PROGRAMRESULT

| Result | Value | Meaning |
|---|---|---|
| `PROGRAM_EXITED` | 0 | It ended by itself. From `StartProgram()`: it was started |
| `PROGRAM_CRASHED` | 1 | It did something wrong, and the kernel terminated it. Its console and the log display why |
| `PROGRAM_FILE_ERROR` | 2 | The file could not be read, see `FileSystem::LastErrorText()` |
| `PROGRAM_INVALID` | 3 | The file is not an application, or it is damaged |
| `PROGRAM_WRONG_VERSION` | 4 | It was built for another version of TediOS |
| `PROGRAM_NO_MEMORY` | 5 | There is not enough memory |
| `PROGRAM_KILLED` | 6 | `KillProgram()` ended it |
| `PROGRAM_RUNNING` | 7 | It has not ended yet |
| `PROGRAM_NOT_FOUND` | 8 | There is no application with that id |

## PROGRAMINFO

| Member | Meaning |
|---|---|
| `uId`, `uParentId` | Its id, and the one of the application that started it. 0 is the kernel |
| `uState` | `PROGRAMSTATE_RUNNING` (0) or `PROGRAMSTATE_WAITING` (1) |
| `uCpu` | The CPU that it is on, or was on last, from 0 |
| `uCpuTime` | Milliseconds that it has used, all threads together |
| `uThreads`, `uMemory` | How many threads, and how many bytes |
| `sPath` | Its file, cut off at `PROGRAMINFO_PATH` (128) |

## Paths

| Function | What it does |
|---|---|
| `GetProgramPath()` | The file of this application, like `C:\APPS\EDIT.BXE` |
| `GetCurrentFolder()` | The current directory. Empty if there is none |
| `SetCurrentFolder(sPath)` | Changes it, for this application only. A complete path |
| `FullPath(sPath, sOut)` | Makes a complete path of one that can be relative to the current directory, with `.` and `..`. Does not look if it exists |
| `FindProgram(sName, sOut)` | Finds an application like the shell: a path, or a name in the current directory and in the `PATH`. Adds `.BXE` |
| `FindInstalledProgram(sName, sOut)` | The same, and then next to this application: for one that comes with TediOS |
| `FindSystemFile(sName, sOut)` | A file or directory that comes with TediOS, like `System\Icons`: on the disk of this application, or else on `C:`, the CD or `X:` |

`sOut` needs room for `PROGRAM_MAX_PATH` (512) characters. `PROGRAM_EXTENSION` is `".BXE"`.

`GetArguments()`, `GetProgramPath()` and `GetCurrentFolder()` return the same memory every time: copy it to keep it.

## Environment variables

| Function | What it does |
|---|---|
| `GetEnv(sName, sOut, uMaxSize)` | The value. `false` if there is no such variable |
| `SetEnv(sName, sValue)` | Sets it, and an empty value removes it. `false` if the name is not valid, or there is no room |
| `GetEnvAt(uIndex, sOut, uMaxSize)` | `NAME=value` of each, from 0. `false` after the last |

Names are letters, digits and `_`, up to `ENV_MAX_NAME` (32) with the 0. Capitals do not matter. All together can be `ENV_MAX_SIZE` (2048)
characters. An application has its own copy: changes are only seen by applications that it starts afterwards.

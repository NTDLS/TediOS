# Newlib

The whole C standard library, for applications from others: [newlib](https://sourceware.org/newlib/) 4.6.0, on top of TediOS. An application that uses it is
written like on other systems: it has a `main()`, includes `<stdio.h>`, and opens files with `fopen()`. It is `NEWLIB.BXL`.

```c
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	FILE *pFile = fopen("numbers.txt", "w");
	if(!pFile)
	{
		perror("numbers.txt");
		return EXIT_FAILURE;
	}
	for(int iArgument = 1; iArgument < argc; iArgument++)
	{
		fprintf(pFile, "%2$-10s %1$8.3f\n", atof(argv[iArgument]), argv[iArgument]);
	}
	return fclose(pFile) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Its `Build.bat` names the library:

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" MyApp Newlib
```

`clibtest` tests it, and `threadtest` its threads together with those of C++, see [Applications](../Guide/Applications.md). In TediOS, [`tcc`](TinyCC.md) and [`gcc`](GCC.md) compile for it: its headers are in `\Development\Includes`.

## Which C library

| | Newlib | [CRuntime](CRuntime.md) |
|---|---|---|
| For | Whole applications from others | Libraries from others, like SQLite, that are used by applications of TediOS |
| Has | Everything of C, and much of POSIX | About 60 functions |
| Starts at | `main()` | `ApplicationMain()`, like all of TediOS |
| Used by | What names it in `Build.bat` | What needs it, by itself |

An application or a library uses one of the two. That is why Newlib is never used by itself: the functions have the same names. A library of C code for
applications with Newlib has the line `uses Newlib` in its [`Library.txt`](README.md#sources-in-several-directories).

The code of TediOS uses neither, it has the [API](../API/README.md).

## What is there

- `printf()` and `scanf()` with everything: `long long`, `long double`, `%zu`, `%a`, `%2$s`, and numbers that are exact to the last digit.
- Files, directories, `tmpfile()`, `mkstemp()`, `glob()`, `scandir()`, `getline()`, memory as a file.
- `math.h`, `complex.h` and `fenv.h`, also for `float` and the 80 bits of a `long double`.
- Regular expressions, `getopt_long()`, `qsort()`, `bsearch()`, hash tables and trees.
- Time zones, `strftime()`, `strptime()`, `clock()`, `clock_gettime()`, `nanosleep()`.
- `setlocale()` with `C.UTF-8`, and `wchar_t`.
- `errno`, `strtok()` and the like for each thread.
- POSIX threads: `pthread_create()`, mutexes, conditions, read-write locks, barriers, spinlocks, keys and `pthread_once()`. They are the [threads of TediOS](../API/Threads.md) underneath.
- `mmap()` for files and memory, `statvfs()`, `uname()`, `getrlimit()`, and `ioctl()` with `TIOCGWINSZ` for the size of the console.
- `malloc()` with the heap of TediOS, so C and C++ code can free what the other allocated. `posix_memalign()` too.
- C++. With [LibStdCxx](GCC.md#the-c-library-in-the-build-on-the-pc) also exceptions and the C++ library. The constructors of global objects run before `main()`, and the destructors at the end.
- The attributes `constructor` and `destructor` for functions, in C too.

## How TediOS does it

| What | How |
|---|---|
| Paths | With `/` or `\`, and with a drive or without |
| `/tmp` | `AppData\<application>\Temp` on the disk of the application, made when it is used |
| `/dev/null` | Is there. There are no others in `/dev` |
| Text and binary files | The same: `"r"` and `"rb"` read every byte, also the `\r` of `\r\n` |
| Input | [What the application was given](../API/Applications.md#giving-an-application-its-input), or else the keyboard, line by line. Ctrl+Z on an empty line is the end |
| `stdout` and `stderr` | The same place: a process has one output. When another process reads it, `stdout` comes in blocks, or line by line from an application with forms |
| `unlink()` of an open file | It goes when this process closes it. Another process that has it open is an error, `EBUSY` |
| Writing past the end | Fills the gap with zeros. They are written, so a large gap takes time and space |
| `rename()` | Replaces the file that has the new name. Not to another disk: `EXDEV` |
| `st_ino` | A number made of the path |
| `st_atime`, `st_ctime` | The time of the last change, the only one that TediOS has |
| Permissions | A read-only file has no `w`. `chmod()` can not change that |
| Ctrl+C | `SIGINT`, the next time that the process reads, writes or sleeps. Without a handler the process exits with 130 |
| `link()`, `symlink()` | Always `EPERM`: TediOS has no links |
| Other signals | Only from the process itself, with `raise()` and `alarm()`. All threads have the same handlers. The handler of `sigaction()` can have three parameters, `SA_SIGINFO` |
| `mmap()` | Reads the whole part of the file at once. `munmap()` or `msync()` writes it, with `MAP_SHARED` and `PROT_WRITE`. No `MAP_FIXED` and no `PROT_EXEC` |
| The stack of a thread | 1 MB with `pthread_create()`, other than the 64 KB of `CreateThread()` |
| `pthread_cancel()` | Always `ENOSYS`: no thread can end another |
| `system()` | Runs the command as `shell /c` does, with the environment as `setenv()` left it |
| Time | `TZ` is made of `timeZone` and `summerTime` in [Preferences.yaml](../API/Preferences.md), unless it is set already |
| Open files | 256, `OPEN_MAX` |

An application also starts on a new line: the cursor is still behind its command, which code from others does not expect.

## What is missing

`fork()`, `exec*()`, `popen()`, `pipe()`, `select()`, `dlopen()`, `sbrk()` and sockets. Their headers can be there, so using one is a
link error that names it. Start processes with `spawnv()` and `spawnvp()` of `<process.h>`, which wait until it has ended, or with
[`RunApplication()`](../API/Applications.md).

The arguments of an application are 1 MB at most, `ARG_MAX`. `spawnv()` passes each one on as it is, also empty ones and those with spaces or quotes. In `system()`, a `"`
is written as in the [shell](../Guide/Shell.md).

## Together with the API

The headers of TediOS and those of the C library work together, in any order:

```cpp
#include <stdio.h>
#include "../../../Common/Application/API.h"
```

What both have, like `printf()` and `malloc()`, comes from the C library then: `HAS_C_LIBRARY` in `Source/Common/Types.h` does that. In TediOS, the header is
`<TediOS/API.h>`, see [the SDK](../Guide/SDK.md).

`Source/Common/Newlib/README.txt` says where newlib comes from, what is changed in it, and how to update it.

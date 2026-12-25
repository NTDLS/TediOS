# Programming for TediOS

What every application has to know, with or without forms.

## The application

- It starts in `extern "C" int ApplicationMain(void)`. The number that it returns is the exit code, 0 when all is well. `Exit(iCode)` ends it
  from anywhere.
- It ends when `ApplicationMain()` returns, also when other threads still run. The kernel closes its files, connections and windows, and
  frees its memory.
- `GetArguments()` is what was typed after its name. `NextArgument()` takes it apart.
- It runs in user mode. It can not touch the kernel, another application or the hardware. When it tries, the kernel terminates it, and everything
  else goes on.

## Name and version

`TOSVersion.H` in the `Source` directory of every application:

| Define | What it is |
|---|---|
| `TOS_APP_COMPANY` | `"NetworkDLS"` |
| `TOS_APP_NAME` | The name of the application |
| `TOS_APP_VERSION` | `"1.0.0"` |
| `TOS_APP_DESCRIPTION` | What it is, for now the same as the name |

An application with a window displays them with *About*, the last item of its *Help* menu. See `OnAbout()` in [Your first app](FirstApp.md).

## Headers

| Header | What it has |
|---|---|
| `../../../Common/Forms/Forms.h` | Forms and controls, with the whole API |
| `../../../Common/Application/API.h` | The API: files, keyboard, network, ... |
| `../../../Common/sprintf.H` | `printf()` and `snprintf()` |
| `../../../Common/STDLib.H` | `strlen()`, `strcpy()`, `atoi()`, `memset()`, ... |
| `../../../Common/String.H` | `IndexOf()`, `Trim()`, `LCase()`, ... |
| `../../../Common/Float.H` | `floor()`, `fabs()`, ... |

Paths are from a file in `Source\Apps\<Name>\Source`. In TediOS, with [the SDK](SDK.md), they are `<TediOS/API.h>` and `<TediOS/Forms/Forms.h>`.

## The compiler

C++98, without the standard library:

| Not there | Use |
|---|---|
| `std::string`, `std::vector`, `<iostream>`, every standard header | `char` arrays, `malloc()`, `new`, and [Text and numbers](../API/Text.md) |
| Exceptions | Return values |
| `dynamic_cast`, `typeid` | A normal cast, when you know what it is |
| `auto`, lambdas, `nullptr`, `override`, range-based `for` | C++98: `NULL`, and so on |
| `%s` with a width, `%i`, `%p` in `printf()` | [What printf() knows](../API/Text.md#printf-and-snprintf) |
| Environment, locale, Unicode | Text is bytes, in code page 437 on the screen |

The types are in `Source\Common\Types.h`:

| Type | Is |
|---|---|
| `uint`, `ushort`, `uchar`, `byte` | `unsigned int`, `unsigned short`, `unsigned char`, `unsigned char` |
| `int` | 32 bits |
| `ui64` | 64 bits, without a sign |
| `size_t`, `uintptr_t`, pointers | 64 bits |
| `NULL` | 0 |

## No global objects

**A process runs no constructors or destructors of global objects.** This compiles, but does not work:

```cpp
Form gMain;			//Wrong: its constructor never runs.
File gLog;			//Wrong.
```

Make objects in `ApplicationMain()`, as members of a form, or with `new`. The same is true for `static` objects at the top of a file. Global
numbers, pointers, arrays and plain structures are fine, and start as 0. `Mutex` and `Event` are made to work as globals: all zero is
unlocked and reset.

A `static` object inside a function is also not supported.

## Memory

| What | Where | Size |
|---|---|---|
| The application, with its global data | From 0x8000000000 (512 GB) | 255 MB at most |
| The stack of `ApplicationMain()` | Below 0x8010000000 | 64 KB, and more when it is used, up to 8 MB |
| The [libraries](../Kernel/Libraries.md) | From 0x8010000000 | The same address in every process |
| The stack of a thread | On the heap | 64 KB, or what `CreateThread()` is given |
| The heap | From 0x8080000000 | As much as the PC has, up to 256 GB |
| The pixels of its windows | From 0xC000000000 | As much as the PC has |

- Put large things on the heap: `malloc()` or `new`. An array of 32 KB on the stack of a thread is too much. The stack of `ApplicationMain()`
  gets pages when they are used: deep recursion works there, but costs memory until the process exits.
- `malloc()` returns `NULL` when there is no memory. `new` never does: the process exits with a message instead.
- Memory is not cleared, except by `calloc()`. Set every member in the constructor.
- `new` goes with `delete`, `new[]` with `delete[]`, and `malloc()` with `free()`.

See [Memory and system](../API/System.md).

## 64-bit

Applications are 64-bit: a pointer has 8 bytes, and a `uint` has 4.

- An address never goes into a `uint` or an `int`: what `malloc()` returns is always above 4 GB. Use a pointer, or `uintptr_t` when it has to be a number.
- A mask for a size or an address must be as wide as it is: `~15u` has 32 bits, and clears the upper half. Use `~(size_t)15`.
- No `long`, and no `l` at the end of a number: `16u`, not `16ul`. A `long` has 8 bytes here and 4 in Windows, so use `int` or `ui64`.
- Do not add a negative number to a pointer as a `uint`: `p + (uA - uB)` goes 4 GB too far when `uB` is larger. Use `int` for what can be negative.
- A structure in a file, on the network or for hardware has no pointers, `size_t` or `uintptr_t` in it.

The compiler checks the values of `printf()` against the format.

## Text and paths

- Text ends with a 0. Give functions the size of the buffer, like `snprintf(sText, sizeof(sText), ...)`.
- A path is complete for the kernel: `C:\Folder\File.txt`. `FullPath()` makes one of what the user typed, like `..\notes.txt`.
- The size of a path is `APPLICATION_MAX_PATH` (512), and that of a name `FILE_MAX_NAME` (96). Both include the 0.
- Capitals in names are kept, but do not matter.
- In C++, `\` is written twice: `"C:\\Folder"`.

## Where files go

| What | Where |
|---|---|
| Applications | `\Apps` |
| What one application uses: its settings, scores, pictures and logs | `\AppData\<Name>`, a directory for each application, see [Settings](../API/Settings.md) |
| What several applications use: icons, [associations](../Libraries/Associations.md), [preferences](../API/Preferences.md) | `\System`. `FindSystemFile("System\\Icons", sPath)` finds it on the right disk |
| The files of the user | Where the user wants: use the [file dialogs](../Forms/Dialogs.md#openfiledialog-and-savefiledialog) |

**One application: `AppData`. More than one: `System`.** An application never reads or writes in the `AppData` directory of another one, except for the [themes](Themes.md), which
the library reads from the one of Desktop. When a second application
needs a setting, move it to `System\Preferences.yaml`. When a second application needs a file that has to be different for each, like the cards of the
card games, each has its own copy.

An application can run from the CD, which can not be written. Handle that as an error, and go on.

## Errors

Functions return `false`, 0, `NULL`, or a value like `FILE_ERROR` when they fail. For files, `FileSystem::LastErrorText()` says why. Ask
right after the call that failed: the next call changes it.

## Ctrl+C

Ctrl+C does not terminate a process at once. It stops a wait, and `Keyboard::KillCommand()` returns `true`. The application then exits by itself,
and can clean up. `Application::Run()` does that. A loop that takes long has to ask for it:

```cpp
while(!Keyboard::KillCommand())
{
	DoSomeWork();
}
```

## Waiting

Never wait in a loop that does nothing. `Sleep()`, `WaitForInput()`, `Keyboard::GetKey()`, `Event::Wait()` and the timeouts of the
network use no CPU while they wait. Times are in milliseconds, and `WAIT_FOREVER` has no limit.

## Limits

| What | At most |
|---|---|
| The arguments of an application | `PROCESS_MAX_ARGUMENTS`, 1 MB |
| All environment variables together | `ENV_MAX_SIZE`, 32 KB. The name of one: `ENV_MAX_NAME`, 32 |
| Files open at the same time, in all applications together | 16, and 16 more on the CD |
| The size of a file | What fits on the disk. Disks up to 2 TB. One read or write is at most 4 GB |
| TCP connections, in all applications together | 16,384, and memory |
| UDP ports | 8 |
| Applications and threads | Memory |

## The version of the system calls

Each application has the `SYSCALL_VERSION` that it was built with, and the kernel only starts applications with its own. After a new build of
TediOS, use the applications of that build: `install` copies them all. "Was built for another version of TediOS" means that an application has to
be built again.

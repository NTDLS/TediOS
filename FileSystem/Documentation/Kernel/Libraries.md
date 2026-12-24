# Libraries

The code that applications share is in libraries: `.BXL` files in `\System\Libraries`, one for each directory of `Source/Common`, like `FORMS.BXL`.
`TEDIOS.BXL` is `Source/Common` itself with the [API](../API/README.md), and every application uses it. A library is in memory once, for all
processes that use it. Calculator is 6 KB this way, and with its libraries in it, it was 212 KB.

The kernel part is in `Source/Apps/Kernel/Source/Core/Libraries.cpp`, the build part in `Tools/ApplicationBuilder/BinaryFile.cs`, and the format in
`BINARYHEADER` in `Source/Common/SysCall.H`.

## The idea

| What | How |
|---|---|
| One address | A library is at the same address in every process, from 0x8010000000. Its code can then have the addresses of other libraries in it, and still be the same for all processes |
| No tables | A call into a library is a normal call. The kernel puts the address in every place that uses it, once, when it loads the file |
| Shared and private | The code and the constants of a library are in memory once. Each process gets its own copy of the variables |
| Read-only | Processes can not write to the shared pages, and neither can the kernel for them: system calls that write check for it |
| Names | A function is found by a number that is calculated from its name with its parameters (FNV-1a, 64 bits), not by text |
| Versions | `uInterface` changes when a header of a library changes. An application that was built with another one does not start |

## The build

`ApplicationBuilder` compiles everything with `-fpie`, and links every library and application at 0x8000000000 with `--emit-relocs`, so the
ELF still has every place that has an address. What a library uses of another library is linked with `-R`: the linker takes only the addresses
from that ELF. Then `BinaryFile` makes the file:

- A place that uses a library becomes a site: the kernel adds the address there. A call has the distance (32 bits), data the address (64 bits).
- A place in a library that has an address in the library itself is counted from its start: the kernel adds the address of the library.
- The compiler sometimes reads an address from a table (`mov sym@GOTPCREL(%rip)`). Everything is near enough, so that becomes `lea`.
- The tables of a library contain everything that it has with `global` names, sorted by their number.
- `uInterface` is a hash of all headers in the directory of the library, and of the `uInterface` of the libraries that it uses.
- `uBuild` is a hash of the rest of the file: two files with the same number are the same.

The memory of a library is in two parts. Up to `uSharedBytes` (`.text`, `.rodata` and `.data.rel.ro`) are whole pages that all processes share.
After that are `.data` and `.bss`. A global object with a constructor is not allowed, nothing calls it.

## Loading

When a process starts, the kernel reads the tables of the application, and finds each library that it uses, and those that they use:

1. Next to the application, then in `System\Libraries` next to the directory of the application (`C:\Apps\CALC.BXE` gives
   `C:\System\Libraries`), then in `\System\Libraries` of `C:`, the CD (`D:`) and `X:`.
2. It must have the `uInterface` that the application has for it, or the process does not start: `PROCESS_WRONG_LIBRARY`. A missing one gives
   `PROCESS_NO_LIBRARY`, and `SYS_LIBRARY_GETFAILED` gives its name.
3. A library that is already in memory, with the same `uBuild` and the same libraries under it, is used again. Otherwise it is loaded: at the first
   free addresses, with an empty page after it, and the places in it are filled in.
4. Everything that the application uses must be in its libraries, also before it starts.
5. The address space gets the shared pages of each library, and a copy of the rest.

All of this happens before the process starts, so `RunApplication()` and `StartApplication()` return the error. Each file is checked: a damaged
one only makes that process fail.

When the last process that uses a library exits, the library is freed. `libs` in the shell displays what is in memory.

## Replacing a library

A new `.BXL` can be copied over the old one while it is in use. Processes that run keep the old one, and new ones get the new one, next to it.
So a change in a `.cpp` file of a library only needs the new library. After a change in a header, the applications that use it need to be built
again too: they would not start.

## Limits

| What | Limit |
|---|---|
| Libraries in one process | 32 (`BINARY_MAX_LIBRARIES`) |
| All libraries in memory | 1.5 GB of addresses (`PROCESS_LIBRARY_ADDRESS` to `PROCESS_LIBRARY_LIMIT`) |
| An application or library | 64 MB |
| The name of a library | 31 characters |

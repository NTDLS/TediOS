# Libraries

The code that applications share is in libraries: `.BXL` files in `\System\Libraries`, one for each directory of `Source/Common`, like `FORMS.BXL`.
`TEDIOS.BXL` is `Source/Common` itself with the [API](../API/README.md), and every application uses it. A library is in memory once, for all
processes that use it. Calculator is 20 KB this way, and with its libraries in it, it was 212 KB.

Both are ordinary ELF files. `ld` makes them, and `readelf`, `objdump` and other tools can read them. `.bxe` and `.BXL` are only the names.

| What | Where |
|---|---|
| The parts of ELF that TediOS uses | `Source/Common/Elf.h` |
| How they are linked | `Source/Common/Application/link.ld`, `Tools/ApplicationBuilder/Builder.cs` |
| Reading a file and putting the addresses in it | `Source/Apps/Kernel/Source/Core/ElfImage.cpp` |
| Finding, sharing and freeing libraries | `Source/Apps/Kernel/Source/Core/Libraries.cpp` |
| The same for applications | `Source/Apps/Kernel/Source/Core/Images.cpp` |

[Drivers](Drivers.md) are such files too, `.bxd`, but they become a part of the kernel.

## The idea

| What | How |
|---|---|
| One address | A library is at the same address in every process, from 0x8010000000. Its tables can then have the addresses of other libraries in them, and still be the same for all processes |
| A table | Code finds what is in a library through a table of addresses (the GOT). The kernel fills it in when it loads the file, before anything runs. A call into a library reads the address from there, which takes about 1 ns more than a direct call. Calls inside a file are direct |
| Shared and private | The code, the constants and the tables of a library or an application are in memory once. Each process gets its own copy of the variables |
| Read-only | A process can not write to the shared pages, nor to the code of its application, and neither can the kernel for it: system calls that write check for it |
| Versions | A library gets another version when one of its headers changes. An application that was linked with another one does not start |

## The build

The compiler gets `-fpie -fno-plt -mno-direct-extern-access`: everything that could be in a library is found through the table. The linker takes the
table out again for what turns out to be in the same file. So the same options are right for applications and libraries.

| Part of the file | From |
|---|---|
| The segments | `link.ld`: one that is never written to, and one with the variables, which starts on another page |
| The address | An application is linked for 0x8000000000. A library is linked for 0, and the kernel decides where it goes |
| What it uses | `--as-needed`: only the libraries that it really needs |
| The version of a library | A symbol version like `FORMS_62904D48C5DBDC0D`, from `Obj/Libraries/FORMS.ver`. The number is a hash of all headers in the directory of the library, and of the versions of the libraries that it uses. The linker puts it in every file that uses the library |
| The build ID | `--build-id`: files with the same one are the same |
| The version of the system calls | `Source/Common/Application/Note.cpp`, a note named `TediOS` with `SYSCALL_VERSION` |

To see what is in a file:

```bat
x86_64-elf-readelf -lnVdW FileSystem\Apps\Calc.bxe
```

A library uses its own functions, also when an application has one with the same name (`-Bsymbolic`). A global object with a constructor is not
allowed, because nothing calls it. Only applications with [Newlib](../Libraries/Newlib.md) can have them, and a library that
calls them itself, like [Scintilla](../Controls/ScintillaEditor.md).

The files also have the names of all functions, for tools. The kernel does not read those.

## Loading

When a process starts, the kernel opens its application. If that is in memory already, with the same build ID, and would still get the same libraries, only step 5
is left. Otherwise the kernel reads it, and finds each library that it uses, and those that they use:

1. Next to the application, then in `System\Libraries` next to the directory of the application (`C:\Apps\Calc.bxe` gives
   `C:\System\Libraries`), then in `\System\Libraries` of `C:`, the CD (`D:`) and `X:`.
2. It must have the version that the application was linked with, or the process does not start: `PROCESS_WRONG_LIBRARY`. A missing one gives
   `PROCESS_NO_LIBRARY`, and `SYS_LIBRARY_GETFAILED` gives its name.
3. A library that is already in memory, with the same build ID and the same libraries under it, is used again. Otherwise it is loaded: at the first
   free addresses, with an empty page after it, and its tables are filled in.
4. Then the tables of the application are filled in. Everything that it uses must be there.
5. The address space gets the shared pages of the application and of each library, and a copy of the rest.

All of this happens before the process starts, so `RunApplication()` and `StartApplication()` return the error. Nothing in a file is trusted: every
number is checked before it is used, so a damaged file only makes that process fail.

The kernel only knows what the linker makes with these options: the hash table `DT_HASH`, and four kinds of relocations (`R_X86_64_64`, `GLOB_DAT`,
`JUMP_SLOT` and `RELATIVE`). It refuses anything else, and also an ELF file of another system, which does not have the note.

An application stays in memory after its last process, with its libraries: the C++ compiler has 44 MB and runs once for each file, and this makes a small compile 15 times
faster. Those that no process runs can have 1/8 of the memory, and the ones that were not used for the longest time go first. They all go when memory is needed. A library is
freed with the last application that uses it. `libs` in the shell displays the libraries in memory, also those that no process uses.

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

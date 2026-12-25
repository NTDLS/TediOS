# GCC

The C and C++ compiler of TediOS, as `gcc` and `g++`: [GCC](https://gcc.gnu.org) 15.2, the same version that builds TediOS on the PC. It has the whole C++ library too.

```sh
gcc hello.c -o hello
hello
```

```sh
g++ -O2 -Wall list.cpp -o list
```

[`tcc`](TinyCC.md) is a small C compiler that is much faster. GCC is for C++, for code that has to be fast, and for its warnings.

## What to write

| Command | What it does |
|---|---|
| `gcc a.c b.c -o app` | Makes `app.bxe`, with the functions of [Newlib](Newlib.md). Without `-o` it is `a.out` |
| `g++ a.cpp -o app` | The same for C++, with `libstdc++`. C++17 if there is no `-std` |
| `gcc -c a.c` | Makes the object file `a.o` |
| `gcc -S a.c` | Makes the assembly `a.s` |
| `gcc -shared -fPIC a.c -o MYLIB.BXL` | Makes a [library](../Kernel/Libraries.md) |
| `gcc a.c -L. -lMYLIB` | Uses it. `-lNAME` is `NAME.BXL` in `\System\Libraries` or in a directory of `-L`, otherwise `libNAME.a` |
| `gcc -v ...` | Also displays what it starts |
| `gcc @options.rsp` | Reads options from a file |

A `"` in an argument is written as in the [shell](../Guide/Shell.md), so `-DNAME=\"x y\"` of Unix is `"-DNAME=""x y"""`.

The other options are in the [manual of GCC](https://gcc.gnu.org/onlinedocs/gcc-15.2.0/gcc/). `__TediOS__` is defined, `__unix__` and `__linux__` are not.

With `-ffreestanding`, no option is added for TediOS. That is how [the build](../Guide/Building.md) compiles, so its options give the same object files here.

## Windows, and the rest of TediOS

```sh
g++ hello.cpp @\Development\SDK.rsp -o hello.bxe
```

`<TediOS/API.h>` and `<TediOS/Forms/Forms.h>` have the whole API and the controls: see [the SDK](../Guide/SDK.md).

## The same as on the PC

These were compiled in TediOS with the options of the build, and compared with those of the PC:

| Sources | Result |
|---|---|
| The kernel, 78 files in C++ | The same, byte for byte |
| Forms, Text, Crypto, the application library, Notepad, Explore and Shell, 84 files | The same, byte for byte |
| 337 tests of GCC | The same, byte for byte |
| GCC, the C++ library and GMP themselves, 22 files | 19 the same, byte for byte. In 3, only the names of directories in texts are different |

The tests of GCC that run what was compiled also pass: 140 in C and 170 in C++. They are a part of the thousands that GCC has.

## Memory and time

256 MB in the machine are enough for small files, also in C++ with `<iostream>`. A file with `<regex>`, `<format>` and `<filesystem>` needs 512 MB with `-O2`, otherwise
`cc1plus` ends with `out of memory`. The largest files of GCC itself were compiled with 1 GB.

## How it works

`gcc` does not compile. It starts `cc1` or `cc1plus`, which make assembly, then [`as` and `ld`](Binutils.md), each one after the other. The files between them are in
`AppData\gcc\Temp` or `AppData\g++\Temp`, and are deleted.

| In TediOS | What it is |
|---|---|
| `\Apps\Gcc.bxe`, `\Apps\G++.bxe` | The commands |
| `\Development\Compilers\gcc\x86_64-tedios\15` | `cc1`, `cc1plus`, and headers like `stdarg.h` |
| `\Development\Libraries` | [What starts an application](Binutils.md#the-files-for-linking), `libstdc++.a`, and `libgcc.a`: functions that the compiler calls |
| `\Development\Includes\c++` | The headers of the C++ library |
| `\Development\Includes` | Those of Newlib, and in `TediOS` those of the [SDK](../Guide/SDK.md) |

GCC finds them on the disk that it is on itself. All but the commands are made by the build and not in git.

| In `Source` | What it is |
|---|---|
| `Common/Gcc` | What the four applications share, as an [archive](README.md#sources-in-several-directories). 144 MB, about half of it made by GCC's own `make` |
| `Common/Gmp` | GMP, MPFR and MPC: GCC calculates constants with them |
| `Common/LibStdCxx` | The C++ library |
| `Apps/Gcc`, `Apps/G++`, `Apps/Cc1`, `Apps/Cc1plus` | Which files make each application |

The first build compiles about 1,300 files for it, which takes about 4 minutes. After that it only compiles what has changed. `README.txt` in `Common/Gcc` says what
was changed in GCC, and how to update it.

## The C++ library in the build on the PC

An application of `Source\Apps` can use it too, with exceptions. It then has a `main()`:

```bat
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" MyApp LibStdCxx Newlib
```

It is not in a library file: each application has its own copy of what it uses. A small one is about 400 KB.

## What is missing

- `std::thread`, `std::mutex` and `thread_local`. Exceptions only work in one thread at a time.
- An exception can not leave a library (`.BXL`). It has to be caught in the same file.
- LTO (`-flto`), plugins, sanitizers, OpenMP, and precompiled headers of the C++ library.
- `gcov`, and `gdb`.
- Links in `std::filesystem`: TediOS has none, so `create_symlink()` returns an error. Its paths are those of Unix. They work with `/`, also after a drive like in
  `C:/Files/a.txt`, but `is_absolute()` and `filename()` do not know drives and `\`, and `absolute()` puts the current directory before a drive.

The license of GCC is GPL 3, see `Source/Common/Gcc/Original/COPYING3`. It does not apply to what `gcc` makes, also not with its libraries
(`COPYING.RUNTIME`).

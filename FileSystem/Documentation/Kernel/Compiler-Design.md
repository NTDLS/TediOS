# A C and C++ compiler in TediOS: design

**Steps 1 to 5 are done: [newlib](../Libraries/Newlib.md), [`as` and `ld`](../Libraries/Binutils.md), [`tcc`](../Libraries/TinyCC.md), [`gcc` and `g++`](../Libraries/GCC.md), and TediOS [builds itself](../Guide/Building.md#in-tedios).** This is what was found out about compilers that could run inside of TediOS, and the plan that follows from it. The
measurements are of 2026-12-24.

## The short answer

Port GCC 15.2, the compiler that already builds TediOS. It is the only choice that is known to compile the sources of TediOS, all of them, with the same
result as on Windows. It fits: see the numbers below. TinyCC is a good small step before it, but only does C.

## The candidates

| Compiler | C++ | License | Needs an assembler and a linker | For TediOS |
|---|---|---|---|---|
| [TinyCC](https://bellard.org/tcc/) | No | LGPL | No, it has both | C99, very small and fast, but hardly optimizes. A good first step |
| [slimcc](https://github.com/fuhsnn/slimcc) | No | MIT | Yes, GNU binutils | C23. More modern than TinyCC, but needs binutils |
| GCC | Yes, everything | GPL 3 | Yes, GNU binutils | **The choice** |
| Clang and LLVM | Yes, everything | Apache 2.0 | No, with lld | The other one that works. Another compiler than the one that builds TediOS now |

A small and complete C++ compiler was not found. C++ is so large that only GCC and Clang are both open source and robust.

It has been done with Clang: [uBixOS](https://brainchurts.com/blog/2026-07-07-ubixos-3-0-self-hosting-and-real-hardware), another hobby system, compiles parts of itself
that way since 2026. It has `fork()`, `execve()` and musl for that, which TediOS does not have.

## What GCC needs

Measured with the compiler in `C:\tOSBuildTools`, on Windows:

| Part | Code and constants | What it does |
|---|---|---|
| `cc1plus` | 38 MB | C++ to assembly |
| `cc1` | 36 MB | C to assembly |
| `as` | 1.6 MB | Assembly to an object file |
| `ld` | 2.6 MB | Object files to an ELF file |

| Compiling | Memory | Time |
|---|---|---|
| The largest C++ files of TediOS, like `TCP.cpp`, without `-O` | Below 30 MB | 0.1 to 0.2 s |
| `sqlite3.c`, 9 MB in one file, without `-O` | 220 MB | 3.4 s |
| `sqlite3.c` with `-O2` | 360 MB | 27 s |

An application can be 255 MB and its heap much more than that, so none of this is near a limit. A PC with 512 MB is enough for everything but SQLite.

Each part is one process that reads files and writes a file. Only the small `gcc` command starts other processes, with `spawnv()` of newlib. So no `fork()` is needed.

## What is missing in TediOS

| What | Why | How |
|---|---|---|
| Longer arguments | They were 512 bytes at most, without a `"`. `ld` for an application of TediOS gets several KB | Done: up to 1 MB, and `""` in quotes is a `"`, see [Applications](../API/Applications.md#arguments) |
| The C++ library, for GCC itself | GCC uses parts of `libstdc++` | Built together with GCC, and linked into it |
| GMP, MPFR and MPC | GCC calculates constants with them | Plain C. Built with newlib too |
| NASM | A few files of the kernel | Done: [`nasm`](../Libraries/Nasm.md) |
| Batch files | The build on Windows is made of them, and stays as it is | Done: the [shell runs them](../Guide/BatchFiles.md) |
| Starting large applications quickly | `cc1plus` has 44 MB, and runs once for each file | Done: applications [stay in memory](Libraries.md), and so does [what was read](DiskCache.md) |

## The steps

Each step is useful by itself, and can be tested before the next one.

1. **Done: [newlib](../Libraries/Newlib.md)** as a library for code from others, with its functions of the system, and constructors of global objects. `clibtest` tests it.
2. **Done: [`as` and `ld`](../Libraries/Binutils.md)** of binutils. TediOS can build an application from assembly: [applications and libraries](Libraries.md) are ELF files, so what `ld`
   writes can run at once. The result is the same as on Windows.
3. **Done: [TinyCC](../Libraries/TinyCC.md)** as `tcc`: C in TediOS. It compiles itself and SQLite. It found that functions with the attribute `destructor` never ran.
4. **Done: [GCC](../Libraries/GCC.md)** as `gcc` and `g++`, with the C++ library and exceptions. It is built from source with everything else. It has its own command, not a
   `cc` of TediOS. The object files of the kernel are the same as those of the PC, byte for byte.
5. **Done: [`applicationbuilder` and `imagebuilder`](../Guide/Building.md#in-tedios)**, which do what the tools for Windows do, on all CPUs. TediOS builds its kernel, applications,
   libraries and images from the same batch files.
6. Later, if wanted: the compiler in an editor, and `gdb` or something like it.

## Decisions

- **GCC 15.2 and not an older one.** GCC up to 4.7 can be built with only a C compiler, but would be another compiler than on Windows. GCC 15 needs one for C++14, and
  that is there: it is built on the PC, for TediOS.
- **It is built from source by `Build.bat`**, like all code from others. An application only starts with the version of a library that it was linked with, so finished files
  would stop working with every change in a header of newlib. What its own `configure` and `make` generate comes with the source. That needed MSYS2 once.
- **No LTO and no plugins** in this GCC: they need libraries that are loaded by name, and more memory.
- **The license.** GCC and binutils are GPL 3. That does not change the license of TediOS or of what they compile, because they are separate applications. Who
  gives away an image with them must also offer their source, with the changes.

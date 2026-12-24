# TinyCC

The C compiler of TediOS, as `tcc`: [TinyCC](https://repo.or.cz/tinycc.git) 0.9.28rc. It is one application of 330 KB that compiles, assembles and links, without
other processes. It makes applications and libraries like those of the build on the PC: ELF files with the functions of [Newlib](Newlib.md).

```sh
tcc hello.c -o hello.bxe
hello
```

```sh
tcc -run hello.c one two
```

`-run` compiles, runs the application with these arguments, and deletes it. It is a process of its own, so it can not take the compiler with it if it crashes.
Its exit code is that of the application.

## What to write

| Command | What it does |
|---|---|
| `tcc a.c b.c -o app.bxe` | Makes an application. Without `-o` it gets the name of the first file |
| `tcc -c a.c` | Makes the object file `a.o`. `ld` can also link it |
| `tcc a.o b.s libx.a -o app.bxe` | Links object files and archives, also those of `as` and of GCC. It assembles `.s` and `.S` files itself |
| `tcc -shared a.c -o MYLIB.BXL` | Makes a [library](../Kernel/Libraries.md) |
| `tcc a.c -L. -lMYLIB` | Uses it. `-lNAME` is `NAME.BXL` in `\System\Libraries` or in a directory of `-L` |
| `tcc -ar rcs libx.a a.o b.o` | Makes an archive |
| `tcc -E a.c` | Only the preprocessor |
| `tcc -MD -c a.c` | Also writes the headers it needs to `a.d` |
| `tcc -Wall`, `-Werror`, `-g`, `-I`, `-D`, `-std=c11` | As in GCC. `tcc -h` and `tcc -hh` list everything |
| `tcc @options.rsp` | Reads options from a file. A command is 512 bytes at most, so a long one needs it |

`NEWLIB.BXL`, `TCCRUNTIME.BXL` and `TEDIOS.BXL` are always there, but an application only names the libraries that it uses. The macros `__TediOS__`, `__TINYC__` and
`__x86_64__` are defined. `__unix__`, `__linux__` and `__GNUC__` are not.

A library must be in `\System\Libraries` or in the directory of its application when that starts.

## Fast, not optimized

SQLite, 307,000 lines with its headers, takes half a second in a virtual machine. The code is larger and slower than that of GCC, because `tcc` does not optimize it.

`tcc` compiles itself in TediOS. The `tcc` that comes out compiles itself again to the same file, byte for byte.

## Where its files are

The build makes them, they are not in git.

| Directory | What it is |
|---|---|
| `\System\Development\Tcc` | The headers of the compiler itself, like `stdarg.h` |
| `\System\Include\TediOS` | Headers that add to those of newlib. They come before them |
| `\System\Include` | The headers of newlib |
| `\System\Development` | [What starts an application](Binutils.md#the-files-for-linking) |
| `\System\Libraries` | The libraries |

`tcc` finds them on the disk that it is on itself.

| In `Source` | What it is |
|---|---|
| `Apps/Tcc` | `Original` is TinyCC, with changes. `Source` has its settings, and `TediOS.cpp` for what it needs from TediOS |
| `Common/TccRuntime` | `TCCRUNTIME.BXL`, the functions that its code calls, like those for atomic variables |

`README.txt` in `Apps/Tcc` says what was changed, and how to update it.

## What is missing

- C++. That needs GCC, see [the plan](../Kernel/Compiler-Design.md).
- The [API](../API/README.md) of TediOS: it is C++. An application of `tcc` has the C library, and no windows.
- Thread-local variables, `_Thread_local`: a link error. TediOS has none.
- Assembly in the code with the absolute address of something, like `movl $variable, %eax`: a link error, because processes share the code. `leaq variable(%rip), %rax` works.
- `-b` and `-bt`, which check memory and list the calls after a crash. They need signals that TediOS does not have.
- `pthread.h` has declarations, but no functions, as Newlib has none.
- With `-run`: arguments with a `"` in them, and `-rstdin`.

The license is LGPL 2.1, see `Source/Apps/Tcc/Original/COPYING`. It does not apply to what `tcc` makes.

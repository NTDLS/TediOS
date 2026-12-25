# Binutils

The assembler `as` and the linker `ld` of [GNU binutils](https://www.gnu.org/software/binutils/) 2.45, the same version that builds TediOS on the PC. They make
applications inside of TediOS, from assembly and from the object files of the compilers, [`tcc`](TinyCC.md) and [`gcc`](GCC.md).

There are also `ar` for archives like `libx.a` (`ar rcs libx.a a.o b.o`), `strip`, which removes the names of functions and the debug information from a file, and `objcopy`,
which changes object files or takes the bytes out of them (`objcopy -O binary a.elf a.bin`).

For assembly in the syntax of Intel there is [NASM](Nasm.md).

## An application in assembly

`hello.s`, with the functions of [Newlib](Newlib.md):

```asm
	.globl	main
main:
	subq	$8, %rsp
	leaq	Text(%rip), %rdi
	xorl	%eax, %eax
	call	printf
	xorl	%eax, %eax
	addq	$8, %rsp
	ret
Text:	.string	"Hello from TediOS\n"
	.section .note.GNU-stack,"",@progbits
```

```sh
as hello.s -o hello.o
ld hello.o @\Development\Libraries\Main.rsp -o hello.bxe
hello
```

- `call printf` finds a function of a library too. `call *printf@GOTPCREL(%rip)` is what the C++ compiler makes: it saves a jump, by reading the address from
  the [table](../Kernel/Libraries.md) itself.
- This is the syntax of GNU, where the source comes first: `movq from, to`. `.intel_syntax noprefix` at the start changes that. [NASM](Nasm.md) has another one.

## The files for linking

In `\Development\Libraries`. The build makes them, they are not in git.

| File | What it is |
|---|---|
| `Main.rsp` | The options, the start and the libraries of an application with a `main()`, which uses Newlib |
| `Application.rsp` | The same for one with `ApplicationMain()`, which only uses `TEDIOS.BXL` |
| `start.obj`, `Main.o`, `Note.o` | The start of an application, what calls `main()`, and the version of the system calls |
| `link.ld` | The linker script |
| `libgcc.a` | Functions that code of GCC calls. Only needed when `ld` does not find one |
| `libstdc++.a` | The C++ library. `g++` links it |

`@file` stands for what is in that file. The paths in the two files are on the current disk. Put your own
objects before them: `ld` only takes a library that something before it uses.

## The same as on the PC

`as` and `ld` in TediOS were compared with those on the PC. `FORMS.BXL`, `SQLITE.BXL`, `BINUTILS.BXL`, `Notepad.bxe`, `CLibTest.bxe` and `Ld.bxe` itself are the
same, byte for byte, and so are the object files of large sources, with one exception. In the debug information of SQLite, 58 MB of assembly, one address is written in
another way, with the same meaning. `as` decides that at the end of a block of its memory, and its structures have another size on Windows.

`as` needs about 6 times the size of its file in memory: 335 MB for those 58 MB. Without that much it ends with `memory exhausted`.

## What is where

| In `Source` | What it is |
|---|---|
| `Common/Binutils` | What `as` and `ld` share, as `BINUTILS.BXL`: BFD, which reads and writes object files, and `libiberty`, `libsframe` and a zlib |
| `Common/Binutils/Include` | Headers that its `make` would make |
| `Common/Binutils/Config` | What its `configure` found |
| `Apps/As`, `Apps/Ld` | The applications. `Original` came with binutils. `Source` has what `configure` and `make` made |
| `Apps/Ar`, `Apps/Strip`, `Apps/Objcopy` | Only the lists of their files, which are in `Common/Binutils/Original/binutils` |

`README.txt` in `Common/Binutils` says what was changed, and how to update it. An application that uses the library names both in its `Build.bat`:
`Binutils Newlib`.

## What is missing

- Plugins, `zstd` and the CTF debug format.
- `--error-handling-script` of `ld`, which starts another process.
- The other applications of binutils, like `objdump` and `readelf`.

The license is GPL 3, see `Source/Common/Binutils/Original/COPYING3`. It does not apply to what `as` and `ld` make.

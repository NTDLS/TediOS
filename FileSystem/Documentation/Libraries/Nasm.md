# NASM

The assembler for the syntax of Intel, as `nasm`: [NASM](https://nasm.us) 3.02, the same version that assembles the `.asm` files of TediOS on the PC. It makes the same
files.

`hello.asm`, with the functions of [Newlib](Newlib.md):

```asm
bits 64
default rel
extern printf
global main

section .text
main:
	sub		rsp, 8
	lea		rdi, [Text]
	xor		eax, eax
	call	printf
	xor		eax, eax
	add		rsp, 8
	ret

section .rodata
Text:	db "Hello from TediOS", 10, 0

section .note.GNU-stack noalloc noexec nowrite progbits
```

```bat
nasm -f elf64 hello.asm -o hello.o
gcc hello.o -o hello.bxe
hello
```

| Command | What it does |
|---|---|
| `nasm -f elf64 a.asm -o a.o` | Makes an object file, for [`gcc` or `ld`](Binutils.md) |
| `nasm -f bin a.asm -o a.bin` | Only the bytes, like for a boot loader |
| `-l a.lst` | Also writes a list of the lines with their bytes |
| `-g -F dwarf` | With debug information |
| `-Idirectory/`, `-DNAME=value` | Where `%include` looks, and a macro |
| `nasm -h` | All options |

The assembler of GNU, `as`, is on the page of [Binutils](Binutils.md): that is what the compilers use.

The source is `Source/Apps/Nasm`. `README.txt` there says where it is from and how to update it. Its license is BSD, see `Original/LICENSE`. The disassembler `ndisasm` is not there.

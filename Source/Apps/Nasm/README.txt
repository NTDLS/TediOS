NASM 3.02, from https://www.nasm.us/pub/nasm/releasebuilds/3.02/nasm-3.02.tar.xz. License: BSD, see Original/LICENSE.
SHA-256 87336eba53b4acfe917424ab5d500d2b0054d9f5148d35c2273ccf2cfb712f0d

The directory Original has the C files of the assembler, without changes. Not there: the disassembler, the documentation, and what its C files are made of.

Source/config/config.h is made by its configure for x86_64-elf.

To update: run configure in Git Bash with --host=x86_64-elf --disable-werror --disable-gdb, and a compiler that links with NEWLIB.BXL, so that it finds what
newlib has. Assemble the same files here and on the PC afterwards: the results must be the same.

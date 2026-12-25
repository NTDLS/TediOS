GNU binutils 2.45, from https://ftp.gnu.org/gnu/binutils/binutils-2.45.tar.xz. License: GPL 3, see Original/COPYING3.
SHA-256 c50c0e7f9cb188980e2cc97e4537626b1672441815587f1eab69d2a1bfbef5d2

This is for all of it: Source/Common/Binutils, and As, Ld, Ar, Strip and Objcopy in Source/Apps. The directories named Original only have the files that TediOS uses.
Ar, Strip and Objcopy have no sources of their own: they are in Original/binutils. Three of those include another one: not-ranlib.c has ar.c, and is-strip.c and
not-strip.c only say if objcopy.c is strip.

Changed in Original:
  include/filenames.h: TediOS has drive letters and both separators, so "C:/x" is a complete path. Without it, as writes other debug information.
  bfd/elf64-x86-64.c (elf_x86_64_convert_load_reloc): no 32-bit addresses in instructions, those of applications do not fit. Without it, linking
    large C++ applications fails with "failed to convert GOTPCREL relocation". What did link before stays the same.
  Apps/Ld/Original/ldelf.c (ldelf_open_dynamic_archive): -lNAME is NAME.BXL, -lc and -lm are NEWLIB.BXL.

Not there:
  libiberty/pex*.c, which start other processes with fork().

Made by its configure and make, for the host and the target x86_64-elf:
  Config              config.h of each part. In that of bfd, TLS is empty, because TediOS has no thread_local.
  Include             bfd.h (bfd-in3.h), bfdver.h, elf32-target.h, elf64-target.h (elfxx-target.h with another NN) and targmatch.h (made by targmatch.sed).
  Config/binutils     config.h for ar, strip and objcopy, without ENABLE_LIBCTF and HAVE_SYS_WAIT_H.
  Apps/As/Source      config.h, obj-format.h, targ-cpu.h and targ-env.h.
  Apps/Ld/Source      config.h without HAVE_GETRUSAGE, ENABLE_LIBCTF and SUPPORT_ERROR_HANDLING_SCRIPT, ldemul-list.h, and the e*.c files, which genscripts.sh
                      makes. In those, all SEARCH_DIR are /System/Libraries.
  libsframe/swap.h    From libctf.

To update: run configure of each part in Git Bash with --host=x86_64-elf --target=x86_64-elf --disable-nls --disable-plugins --disable-shared --without-zstd, and a
compiler that links with NEWLIB.BXL, so that it finds what newlib has. Then make the files above again. The macros in Library.txt and Application.txt are from the Makefiles.
Assemble and link the same files here and on the PC afterwards: the results must be the same.

/* Target definitions for TediOS on x86-64.
   Copyright (C) 2025 Free Software Foundation, Inc.

This file is part of GCC.

GCC is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3, or (at your option)
any later version.

GCC is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

Under Section 7 of GPL version 3, you are granted additional
permissions described in the GCC Runtime Library Exception, version
3.1, as published by the Free Software Foundation.

You should have received a copy of the GNU General Public License and
a copy of the GCC Runtime Library Exception along with this program;
see the files COPYING3 and COPYING.RUNTIME respectively.  If not, see
<http://www.gnu.org/licenses/>.  */

#undef TARGET_OS_CPP_BUILTINS
#define TARGET_OS_CPP_BUILTINS()		\
  do						\
    {						\
      builtin_define ("__TediOS__");		\
      builtin_assert ("system=tedios");		\
      /* libstdc++ needs all of newlib.  */	\
      if (c_dialect_cxx ())			\
	builtin_define ("_GNU_SOURCE");		\
    }						\
  while (0)

/* Processes share the code of a library, and it gets the addresses of others
   from tables that the kernel fills.  With -ffreestanding, like for the kernel
   itself, only what the options say.  */
#define TEDIOS_PIE_SPEC \
  "%{!ffreestanding:\
     %{!mcmodel=*:%{!fpic:%{!fPIC:%{!fpie:%{!fPIE:%{!fno-pic:%{!fno-PIC:\
     %{!fno-pie:%{!fno-PIE:-fpie}}}}}}}}}\
     %{!fplt:%{!fno-plt:-fno-plt}}\
     %{!mdirect-extern-access:%{!mno-direct-extern-access:\
     -mno-direct-extern-access}}}"

#undef CC1_SPEC
#define CC1_SPEC TEDIOS_PIE_SPEC

/* As ApplicationBuilder links.  All of it is in Development/Libraries.  */
#undef STARTFILE_SPEC
#define STARTFILE_SPEC "Note.o%s %{!shared:start.obj%s Main.o%s}"

#undef ENDFILE_SPEC
#define ENDFILE_SPEC ""

#undef LIB_SPEC
#define LIB_SPEC "-l:NEWLIB.BXL -l:TEDIOS.BXL"

#undef LINK_SPEC
#define LINK_SPEC "-m elf_x86_64 %{!r:\
  %{shared:-shared -Bsymbolic -Ttext-segment=0;:-e start}\
  -z defs -z text -z now -z nocopyreloc -z noexecstack --as-needed\
  --no-dynamic-linker --hash-style=sysv --build-id=sha1\
  -L%R/System/Libraries -rpath-link %R/System/Libraries\
  %{!T*:-T link.ld%s}}"

/* No collect2: the linker script has the constructors.  */
#define LINKER_NAME "ld"

#undef TARGET_EXECUTABLE_SUFFIX
#define TARGET_EXECUTABLE_SUFFIX ".BXE"

#undef MD_STARTFILE_PREFIX
#define MD_STARTFILE_PREFIX "/Development/Libraries/"

#undef STANDARD_STARTFILE_PREFIX_1
#define STANDARD_STARTFILE_PREFIX_1 "/Development/Libraries/"
#undef STANDARD_STARTFILE_PREFIX_2
#define STANDARD_STARTFILE_PREFIX_2 ""

/* Headers that add to those of newlib, and use them with #include_next.  */
#undef LOCAL_INCLUDE_DIR
#define LOCAL_INCLUDE_DIR "/Development/Includes/Newlib"

/* The functions of the C library that newlib has.  */
#undef TARGET_LIBC_HAS_FUNCTION
#define TARGET_LIBC_HAS_FUNCTION default_libc_has_function

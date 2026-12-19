@ECHO OFF
REM Shared compiler settings, called by the Build.bat of each project.
REM
REM Toolchain locations:
REM   GCC 15.2 for x86_64-elf, for Windows: https://github.com/lordmilko/i686-elf-tools/releases
REM   NASM 3.02, win64: https://nasm.us
IF NOT DEFINED GCC_HOME SET GCC_HOME=C:\tOSBuildTools\x86_64-elf-tools-windows
IF NOT DEFINED NASM_EXE SET NASM_EXE=C:\tOSBuildTools\nasm-3.02-win64\nasm-3.02\nasm.exe

SET PATH=%GCC_HOME%\bin;%PATH%
SET GXX=x86_64-elf-g++.exe
SET GCC=x86_64-elf-gcc.exe
SET LD=x86_64-elf-ld.exe

REM The compiler makes 64-bit code unless it gets -m32. With i586 it only uses what a Pentium has, where a file does not ask for more.
SET TARGET_FLAGS=-m32 -march=i586
SET LDFLAGS=-m elf_i386
SET NASMFLAGS=-f elf32

SET CFLAGS=%TARGET_FLAGS% -std=gnu++98 -Wno-write-strings -ffreestanding -nostdlib -fno-builtin -fno-rtti -fno-exceptions

REM C files are from others, so far only zlib. Z_SOLO is for zlib without a C library.
SET C_FLAGS=%TARGET_FLAGS% -O2 -ffreestanding -nostdlib -fno-builtin -DZ_SOLO -DNO_GZIP

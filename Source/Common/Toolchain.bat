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
SET AR=x86_64-elf-ar.exe
SET STRIP=x86_64-elf-strip.exe

SET LDFLAGS=-m elf_x86_64
SET NASMFLAGS=-f elf64

REM Files are compiled without optimization, except those with "#pragma GCC optimize". Those need -finline: without it, GCC calls even the
REM smallest function for each pixel, whatever the pragma says. It changes nothing for the others.
SET CFLAGS=-m64 -std=gnu++98 -finline -Wno-write-strings -Wformat -ffreestanding -nostdlib -fno-builtin -fno-rtti -fno-exceptions

REM The kernel must not use the registers of the FPU and SSE, they belong to the application that was interrupted. And an interrupt uses
REM the stack right below the function that it interrupts, so that function can not keep anything there (the red zone).
SET KERNEL_CFLAGS=%CFLAGS% -mno-red-zone -mgeneral-regs-only -DKERNEL

REM The code of applications and libraries works at any address: the kernel decides where a library goes. The address of everything that can be in a
REM library comes from a table, which the kernel fills in. The linker takes the table out again for what is in the same file.
REM Only what is compiled for exceptions of C++ has tables for them (.eh_frame).
SET LIBRARY_FLAGS=-fpie -fno-plt -mno-direct-extern-access -fno-asynchronous-unwind-tables
SET CFLAGS=%CFLAGS% %LIBRARY_FLAGS%

REM A driver is a part of the kernel, but it can also be at any address.
SET DRIVER_CFLAGS=%KERNEL_CFLAGS% %LIBRARY_FLAGS%

REM C files are from others: zlib, SQLite and mbedTLS. Z_SOLO is for zlib without a C library. ApplicationBuilder adds where
REM the headers of the C library are: in CRuntime, or in Newlib for what uses that.
SET C_FLAGS=-m64 -O2 %LIBRARY_FLAGS% -ffreestanding -nostdlib -fno-builtin -DZ_SOLO -DNO_GZIP

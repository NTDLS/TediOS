@ECHO OFF
REM Shared compiler settings, called by the Build.bat of each project.
REM
REM Toolchain locations:
REM   DJGPP cross-compiler (GCC 12.2, native Windows): https://github.com/andrewwutw/build-djgpp/releases/tag/v3.4
REM   NASM 2.05.01 Win32
IF NOT DEFINED DJGPP_HOME SET DJGPP_HOME=C:\OCAL\djgpp-mingw-gcc1220-standalone
IF NOT DEFINED NASM_EXE SET NASM_EXE=C:\OCAL\NASM\nasm.exe

SET PATH=%DJGPP_HOME%\bin;%PATH%
SET GXX=i586-pc-msdosdjgpp-g++.exe
SET GCC=i586-pc-msdosdjgpp-gcc.exe
SET LD=i586-pc-msdosdjgpp-ld.exe
SET CFLAGS=-std=gnu++98 -Wno-write-strings -ffreestanding -nostdlib -fno-builtin -fno-rtti -fno-exceptions

REM C files are from others, so far only zlib. Z_SOLO is for zlib without a C library. The compiler makes programs for DOS and says
REM so with __GO32__, but TediOS does not have what zlib then expects.
SET C_FLAGS=-O2 -ffreestanding -nostdlib -fno-builtin -U__GO32__ -DZ_SOLO -DNO_GZIP

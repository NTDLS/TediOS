@ECHO OFF
REM Creates the bootable CD image TediOS.iso and the image for a USB stick TediOS.img. Both get everything in the directory
REM FileSystem, at the same place: put a file there, and it is on the disks.
REM   KERNEL.BIN     The kernel, from its Build.bat. The boot loader loads it, it is not an application.
REM   Apps           The applications, from the Build.bat of each.
REM   System         The icons, where applications find them (Source\Common\Imaging\Icons.h), Startup.yaml, and in Libraries the
REM                  libraries that applications share, which are built together with the applications. In Drivers the drivers that
REM                  the kernel loads, from its Build.bat too.
REM   Development    The SDK: headers, compilers and what is linked into applications, for the compilers in TediOS.
REM   AppData        What applications start with, like the shortcuts of Desktop.
REM   boot           The boot loaders for hard disks, which install writes to a disk: diskboot.bin for a BIOS and efiboot.bin for UEFI.
REM                  They are made here.
REM Tools\ImageBuilder writes the CD: ISO 9660, with names in lower case, and the USB stick: the Simple File System of TediOS,
REM like a hard disk after install. The CD allows fewer names, without spaces for example: it is made without those files, with a warning.
REM Set USB_SIZE to make the USB image larger, in MB. GCC needs most of it.
SETLOCAL

CALL "%~dp0..\Source\Common\Toolchain.bat"

CD /D "%~dp0" || EXIT /B 1
SET FILES=..\FileSystem
IF "%USB_SIZE%"=="" SET USB_SIZE=192
SET EFI_FLAGS=-m64 -std=gnu++98 -O2 -Wall -ffreestanding -nostdlib -fno-builtin -fno-rtti -fno-exceptions -fno-stack-protector -fpie -fvisibility=hidden -mno-red-zone -mgeneral-regs-only
SET IMAGEBUILDER=..\Tools\Bin\ImageBuilder.exe
IF NOT EXIST "%IMAGEBUILDER%" CALL ..\BuildTools.bat || GOTO Failed

REM Each application that can be built must be there. The other way around, Build.bat removes applications that are gone.
IF NOT EXIST "%FILES%\KERNEL.BIN" (
	Echo The kernel has not been built yet.
	GOTO Failed
)
FOR /D %%A IN (..\Source\Apps\*) DO (
	IF /I NOT "%%~nxA"=="Kernel" IF /I NOT "%%~nxA"=="VisualDev" IF EXIST "%%A\Build.bat" CALL :CheckApplication "%%A" || GOTO Failed
)
REM Visual Dev is made of several.
FOR /D %%A IN (..\Source\Apps\VisualDev\*) DO (
	IF EXIST "%%A\Build.bat" CALL :CheckApplication "%%A" || GOTO Failed
)

REM Temp\CD has the files that only the CD needs: its boot loaders.
IF EXIST Temp RD /S /Q Temp
MD Temp\CD\boot || GOTO Failed
IF NOT EXIST "%FILES%\boot" MD "%FILES%\boot" || GOTO Failed

Echo Assembling the boot loaders...
"%NASM_EXE%" -f bin -o Temp\Loader.bin Source\Loader.asm || GOTO Failed
"%NASM_EXE%" -f bin -iTemp/ -o Temp\CD\boot\cdboot.bin Source\CDBoot.asm || GOTO Failed
"%NASM_EXE%" -f bin -iTemp/ -o "%FILES%\boot\diskboot.bin" Source\DiskBoot.asm || GOTO Failed

Echo Compiling the boot loader for UEFI...
"%NASM_EXE%" -f elf64 -o Temp\EfiStart.o Source\EfiStart.asm || GOTO Failed
%GXX% %EFI_FLAGS% -c -o Temp\EfiLoader.o Source\EfiLoader.cpp || GOTO Failed
%LD% -T Source\EfiLoader.ld -o Temp\EfiLoader.elf Temp\EfiStart.o Temp\EfiLoader.o || GOTO Failed
x86_64-elf-objcopy.exe -O binary Temp\EfiLoader.elf Temp\CD\boot\bootx64.efi || GOTO Failed
"%IMAGEBUILDER%" efi "%FILES%\boot\efiboot.bin" Temp\CD\boot\bootx64.efi || GOTO Failed

Echo Creating the USB image...
"%IMAGEBUILDER%" usb TediOS.img %USB_SIZE% "%FILES%" || GOTO Failed

Echo Creating the CD image...
"%IMAGEBUILDER%" cd TediOS.iso Temp\CD "%FILES%" || GOTO Failed

Echo Cleaning...
RD /S /Q Temp

Echo Build succeeded: Images\TediOS.iso and Images\TediOS.img
EXIT /B 0

:Failed
IF EXIST Temp RD /S /Q Temp
Echo.
Echo *** BUILD FAILED ***
EXIT /B 1

REM ----------------------------------------------------------------------------------------------------------------------
REM Fails if the application in that directory of Source\Apps is not there. It has the name that Build.bat gives it, the word after "%~dp0". It is in
REM Apps, or where "output" in its Application.txt says.
:CheckApplication
SET OUTPUT=Apps
SET NAME=
FOR /F "usebackq tokens=1,4" %%B IN ("%~1\Build.bat") DO IF /I "%%B"=="CALL" SET NAME=%%C
IF EXIST "%~1\Application.txt" FOR /F "usebackq tokens=1,2" %%B IN ("%~1\Application.txt") DO IF "%%B"=="output" SET OUTPUT=%%C
IF EXIST "%FILES%\%OUTPUT%\%NAME%.bxe" EXIT /B 0
Echo %NAME% has not been built yet.
EXIT /B 1

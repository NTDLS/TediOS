@ECHO OFF
REM Creates the bootable CD image TediOS.iso and the image for a USB stick TediOS.img. Both get everything in the directory
REM FileSystem, at the same place: put a file there, and it is on the disks.
REM   KERNEL.BIN     The kernel, from its Build.bat. The boot loader loads it, it is not an application.
REM   Apps           The applications, from the Build.bat of each.
REM   System         The icons, where applications find them (Source\Common\Imaging\Icons.h), Startup.sh, and in Libraries the
REM                  libraries that applications share, which are built together with the applications.
REM   AppData        What applications start with, like the shortcuts of Desktop.
REM   boot           The boot loader for hard disks, which install writes to a disk. It is made here.
REM Tools\ImageBuilder writes the CD: ISO 9660, with names in lower case, and the USB stick: the Simple File System of TediOS,
REM like a hard disk after install. Set USB_SIZE to make the USB image larger, in MB.
SETLOCAL

CALL "%~dp0..\Source\Common\Toolchain.bat"

CD /D "%~dp0" || EXIT /B 1
SET FILES=..\FileSystem
IF "%USB_SIZE%"=="" SET USB_SIZE=32
SET IMAGEBUILDER=..\Tools\Bin\ImageBuilder.exe
IF NOT EXIST "%IMAGEBUILDER%" CALL ..\BuildTools.bat || GOTO Failed

REM Each application that can be built must be there. The other way around, Build.bat removes applications that are gone.
IF NOT EXIST "%FILES%\KERNEL.BIN" (
	Echo The kernel has not been built yet.
	GOTO Failed
)
FOR /D %%A IN (..\Source\Apps\*) DO (
	IF /I NOT "%%~nxA"=="Kernel" IF EXIST "%%A\Build.bat" IF NOT EXIST "%FILES%\Apps\%%~nxA.BXE" (
		Echo %%~nxA has not been built yet.
		GOTO Failed
	)
)

REM Temp\CD has the file that only the CD needs: its boot loader.
IF EXIST Temp RD /S /Q Temp
MD Temp\CD\boot || GOTO Failed
IF NOT EXIST "%FILES%\boot" MD "%FILES%\boot" || GOTO Failed

Echo Assembling the boot loaders...
"%NASM_EXE%" -f bin -o Temp\Loader.bin Source\Loader.asm || GOTO Failed
"%NASM_EXE%" -f bin -iTemp/ -o Temp\CD\boot\cdboot.bin Source\CDBoot.asm || GOTO Failed
"%NASM_EXE%" -f bin -iTemp/ -o "%FILES%\boot\diskboot.bin" Source\DiskBoot.asm || GOTO Failed

Echo Creating the CD image...
"%IMAGEBUILDER%" cd TediOS.iso Temp\CD "%FILES%" || GOTO Failed

Echo Creating the USB image...
"%IMAGEBUILDER%" usb TediOS.img %USB_SIZE% "%FILES%" || GOTO Failed

Echo Cleaning...
RD /S /Q Temp

Echo Build succeeded: Images\TediOS.iso and Images\TediOS.img
EXIT /B 0

:Failed
IF EXIST Temp RD /S /Q Temp
Echo.
Echo *** BUILD FAILED ***
EXIT /B 1

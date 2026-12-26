@ECHO OFF
REM Starts TediOS in the VirtualBox virtual machine "TediOS", without building it first, and displays its log:
REM   Run.bat                Starts from the CD, Images\TediOS.iso.
REM   Run.bat --from-disk    Starts from its hard disk, after "install".
REM   Run.bat --usb          Starts from the USB image, Images\TediOS.img, as a USB stick. With UEFI.
REM   Run.bat --uefi         With UEFI instead of a BIOS.
REM   Run.bat --nvme         With an NVMe disk instead of a SATA disk. With UEFI.
REM   Run.bat --cpus 1       With one processor instead of 4.
REM The options can be combined, see Tools\RunVirtualBox. The files of the machine are in this directory.
SETLOCAL

SET RUNVIRTUALBOX=%~dp0..\..\Tools\Bin\RunVirtualBox.exe
IF NOT EXIST "%RUNVIRTUALBOX%" CALL "%~dp0..\..\BuildTools.bat" || EXIT /B 1
"%RUNVIRTUALBOX%" "%~dp0." %*
EXIT /B %ERRORLEVEL%

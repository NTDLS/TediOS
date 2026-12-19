@ECHO OFF
REM Builds everything, then starts the boot CD in Bochs.
SETLOCAL
CD /D "%~dp0"
SET PATH=%PATH%;C:\Program Files\Bochs-3.1

CALL "%~dp0Build.bat" || GOTO Failed

REM Empty disks, not formatted. The cylinders, heads and sectors must be the same as in Bochs.bxrc.
CD Emulators\BOCHS
SET IMAGEBUILDER=%~dp0Tools\Bin\ImageBuilder.exe
IF NOT EXIST ata0_Disk0.img "%IMAGEBUILDER%" bochs ata0_Disk0.img 65 16 63 || GOTO Failed
IF NOT EXIST ata1_Disk1.img "%IMAGEBUILDER%" bochs ata1_Disk1.img 4161 16 63 || GOTO Failed

Echo Starting Bochs...
bochs.exe -q -f Bochs.bxrc
EXIT /B 0

:Failed
Echo.
Echo *** Bochs was not started, see the error above. ***
Pause
EXIT /B 1

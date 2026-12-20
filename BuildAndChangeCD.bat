@ECHO OFF
REM Builds everything, then gives the running Hyper-V virtual machine "TediOS" the new boot CD, as drive D:. The new applications
REM can then be used without starting again, like "d:\apps\sha1", or copied to the disk with "install".
SETLOCAL

CALL "%~dp0Build.bat" || GOTO Failed

CALL "%~dp0Emulators\HyperV\Run.bat" --change-cd || GOTO Failed
EXIT /B 0

:Failed
Echo.
Echo *** Something went wrong, see the error above. ***
Pause
EXIT /B 1

@ECHO OFF
REM Builds everything, then starts the boot CD in the VirtualBox virtual machine "TediOS" and displays its log.
SETLOCAL

CALL "%~dp0Build.bat" || GOTO Failed

Echo Starting VirtualBox...
CALL "%~dp0Emulators\VirtualBox\Run.bat" || GOTO Failed
EXIT /B 0

:Failed
Echo.
Echo *** Something went wrong, see the error above. ***
Pause
EXIT /B 1

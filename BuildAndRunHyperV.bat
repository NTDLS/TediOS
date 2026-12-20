@ECHO OFF
REM Builds everything, then starts the boot CD in the Hyper-V virtual machine "TediOS" and displays its log.
SETLOCAL

CALL "%~dp0Build.bat" || GOTO Failed

Echo Starting Hyper-V...
CALL "%~dp0Emulators\HyperV\Run.bat" || GOTO Failed
EXIT /B 0

:Failed
Echo.
Echo *** Something went wrong, see the error above. ***
Pause
EXIT /B 1

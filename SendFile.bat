@ECHO OFF
REM Sends a file to the application "comrecv" of TediOS, over a serial port:
REM   SendFile.bat <file> [port]
REM The port is COM1, COM2 and so on, or the name of the pipe of a virtual machine. Without it, a running virtual machine is
REM used, and otherwise the only serial port of this system.
SETLOCAL

IF "%~1"=="" (
	Echo Use: SendFile.bat ^<file^> [port]
	EXIT /B 1
)

SET SENDFILE=%~dp0Tools\Bin\SendFile.exe
IF NOT EXIST "%SENDFILE%" CALL "%~dp0BuildTools.bat" || EXIT /B 1
"%SENDFILE%" %*
EXIT /B %ERRORLEVEL%

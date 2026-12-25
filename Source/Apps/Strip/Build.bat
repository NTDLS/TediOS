@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" STRIP Binutils Newlib

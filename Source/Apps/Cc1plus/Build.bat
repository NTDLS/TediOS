@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" CC1PLUS LibStdCxx Gcc Gmp Newlib

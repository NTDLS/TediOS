@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" Cc1plus LibStdCxx Gcc Gmp Newlib

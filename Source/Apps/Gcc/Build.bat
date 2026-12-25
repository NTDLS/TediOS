@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" Gcc LibStdCxx Gcc Gmp Newlib

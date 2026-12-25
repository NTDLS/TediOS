@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" G++ LibStdCxx Gcc Gmp Newlib

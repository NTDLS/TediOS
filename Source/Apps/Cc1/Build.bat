@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" Cc1 LibStdCxx Gcc Gmp Newlib

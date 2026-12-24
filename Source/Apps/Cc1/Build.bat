@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" CC1 LibStdCxx Gcc Gmp Newlib

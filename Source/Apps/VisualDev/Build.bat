@ECHO OFF
REM Visual Dev is two applications: the one with the windows, and the one that builds projects.
CALL "%~dp0Compiler\Build.bat" || EXIT /B 1
CALL "%~dp0IDE\Build.bat" || EXIT /B 1
EXIT /B 0

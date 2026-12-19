@ECHO OFF
REM Builds one program, called by the Build.bat of each program:
REM   BuildProgram.bat <folder of the program> <name of the program> [folders in Common that it also uses, at most 7]
REM The program goes to FileSystem\Apps, which has the place that it gets on the disks of TediOS.
REM Like "Forms" for the programs with forms, or "UI" for the older graphical programs. All programs get the program library
REM and "Common". KERNEL is the kernel. Tools\ProgramBuilder does the work, and only compiles what has changed.
REM When Build.bat in the root builds everything, BUILD_LIST is the file that it collects the programs in.
IF DEFINED BUILD_LIST (
	ECHO "%~1" %2 %3 %4 %5 %6 %7 %8 %9>>"%BUILD_LIST%"
	EXIT /B 0
)
SETLOCAL
CALL "%~dp0Toolchain.bat"
SET PROGRAMBUILDER=%~dp0..\..\Tools\Bin\ProgramBuilder.exe
IF NOT EXIST "%PROGRAMBUILDER%" CALL "%~dp0..\..\BuildTools.bat" || EXIT /B 1
SET LIST=%TEMP%\TediOS-%2-%RANDOM%.txt
ECHO "%~1" %2 %3 %4 %5 %6 %7 %8 %9>"%LIST%"
"%PROGRAMBUILDER%" "%~dp0..\.." "%LIST%"
EXIT /B %ERRORLEVEL%

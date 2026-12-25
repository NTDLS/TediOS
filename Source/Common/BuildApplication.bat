@ECHO OFF
REM Builds one application, called by the Build.bat of each application:
REM   BuildApplication.bat <directory of the application> <name of the application, like Notepad for Notepad.bxe> [directories in Common that it also uses, at most 7]
REM The application goes to FileSystem\Apps, which has the place that it gets on the disks of TediOS.
REM Like "Forms" for the applications with forms, or "UI" for the older graphical applications. All applications get the application library
REM and "Common". Kernel is the kernel. Tools\ApplicationBuilder does the work, and only compiles what has changed.
REM When Build.bat in the root builds everything, BUILD_LIST is the file that it collects the applications in.
IF DEFINED BUILD_LIST (
	ECHO "%~1" %2 %3 %4 %5 %6 %7 %8 %9>>"%BUILD_LIST%"
	EXIT /B 0
)
SETLOCAL
CALL "%~dp0Toolchain.bat"
SET APPLICATIONBUILDER=%~dp0..\..\Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%~dp0..\..\BuildTools.bat" || EXIT /B 1
SET LIST=%TEMP%\TediOS-%2-%RANDOM%.txt
ECHO "%~1" %2 %3 %4 %5 %6 %7 %8 %9>"%LIST%"
"%APPLICATIONBUILDER%" "%~dp0..\.." "%LIST%"
EXIT /B %ERRORLEVEL%

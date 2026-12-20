@ECHO OFF
REM Builds everything: each directory in Source\Apps that has a Build.bat, and then the boot CD and the USB image. Each part can also
REM be built on its own with its own Build.bat. The applications and the kernel go to FileSystem, next to the files that are there
REM already: that directory is what the disks of TediOS get.
REM   Build.bat          Compiles only what has changed, see Tools\ApplicationBuilder.
REM   Build.bat clean    Compiles everything again.
SETLOCAL

SET CLEAN=
IF /I "%~1"=="clean" SET CLEAN=--clean

CALL "%~dp0Source\Common\Toolchain.bat"
SET APPLICATIONBUILDER=%~dp0Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%~dp0BuildTools.bat" || EXIT /B 1

REM With BUILD_LIST, each Build.bat only adds its application to that file. They are then built together.
SET BUILD_LIST=%TEMP%\TediOS-%RANDOM%.txt
IF EXIST "%BUILD_LIST%" Del "%BUILD_LIST%"
FOR /D %%A IN ("%~dp0Source\Apps\*") DO (
	IF EXIST "%%A\Build.bat" CALL "%%A\Build.bat" || EXIT /B 1
)
"%APPLICATIONBUILDER%" "%~dp0." "%BUILD_LIST%" --all %CLEAN% || EXIT /B 1

CALL "%~dp0Images\Build.bat" || EXIT /B 1
EXIT /B 0

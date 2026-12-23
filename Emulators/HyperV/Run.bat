@ECHO OFF
REM Starts TediOS in the Hyper-V virtual machine "TediOS", without building it first, and displays its log:
REM   Run.bat                Starts from the CD, Images\TediOS.iso.
REM   Run.bat --from-disk    Starts from its hard disk, after "install".
REM   Run.bat --cpus 1       With one processor instead of 4.
REM   Run.bat --change-cd    Only gives the running machine the new CD.
REM   Run.bat --legacy-network  With the slow network adapter, to test its driver.
REM The options can be combined, see Tools\RunHyperV. The files of the machine are in this directory.
SETLOCAL

SET RUNHYPERV=%~dp0..\..\Tools\Bin\RunHyperV.exe
IF NOT EXIST "%RUNHYPERV%" CALL "%~dp0..\..\BuildTools.bat" || EXIT /B 1
"%RUNHYPERV%" "%~dp0." %*
EXIT /B %ERRORLEVEL%

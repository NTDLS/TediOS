@ECHO OFF
REM Common\UI has the drawing that the graphical applications share.
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" VIDTEST UI

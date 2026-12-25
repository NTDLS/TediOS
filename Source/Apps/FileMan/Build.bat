@ECHO OFF
REM Common\UI has the drawing and the dialogs that the graphical applications share.
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" FileMan UI

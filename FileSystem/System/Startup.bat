@ECHO OFF
REM Commands that run when TediOS starts. Remove the REM from a line to use it.
PATH C:\Tools;%PATH%
REM start webserv
REM start sshserv
REM start rdpserv
install /StartIfNotInstalled
start scheduler
desktop

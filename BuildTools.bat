@ECHO OFF
REM Builds the tools for Windows, Tools\TOSTools.slnx, into Tools\Bin. The other batch files use them there:
REM   ApplicationBuilder.exe Compiles the kernel and the applications, for Build.bat and the Build.bat of each application.
REM   ImageBuilder.exe   Creates the CD and the USB image, for Images\Build.bat, and the disks for Bochs.
REM   RunHyperV.exe      Starts TediOS in Hyper-V, for Emulators\HyperV\Run.bat.
REM   RunVirtualBox.exe  Starts TediOS in VirtualBox, for Emulators\VirtualBox\Run.bat.
REM   SendFile.exe       Sends a file to TediOS over a serial port, for SendFile.bat.
REM   tft.exe            Copies files to and from TediOS over the network.
REM   FileTransfer.exe   The same with windows.
REM Run it again after changing a tool. The other batch files only run it when their tool is missing.
REM It needs the .NET 10 SDK.
SETLOCAL

WHERE dotnet >NUL 2>NUL
IF ERRORLEVEL 1 (
	Echo The .NET 10 SDK is missing: https://dotnet.microsoft.com/download/dotnet/10.0
	EXIT /B 1
)

CALL :Build ApplicationBuilder\ApplicationBuilder.csproj || GOTO Failed
CALL :Build ImageBuilder\ImageBuilder.csproj || GOTO Failed
CALL :Build RunHyperV\RunHyperV.csproj || GOTO Failed
CALL :Build RunVirtualBox\RunVirtualBox.csproj || GOTO Failed
CALL :Build SendFile\SendFile.csproj || GOTO Failed
CALL :Build FileTransfer\Cli\FileTransfer.Cli.csproj || GOTO Failed
CALL :Build FileTransfer\App\FileTransfer.csproj || GOTO Failed

Echo Build succeeded: the tools are in Tools\Bin
EXIT /B 0

:Failed
Echo.
Echo *** BUILD FAILED *** Close the tool first if it is running.
EXIT /B 1

REM ----------------------------------------------------------------------------------------------------------------------
REM Builds one project as a single file in Tools\Bin.
:Build
Echo Building %~n1...
dotnet publish "%~dp0Tools\%~1" -nologo -v quiet -c Release -r win-x64 --no-self-contained -p:PublishSingleFile=true -p:DebugType=embedded -o "%~dp0Tools\Bin"
EXIT /B %ERRORLEVEL%

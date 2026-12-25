@ECHO OFF
REM Compiles the example in TediOS. SDK.rsp has the libraries, so it comes after the source.
g++ "%~dp0Hello.cpp" @\Development\SDK.rsp -o "%~dp0Hello.bxe"

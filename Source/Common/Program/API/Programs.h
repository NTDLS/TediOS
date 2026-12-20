////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PROGRAMS_H_
#define _API_PROGRAMS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starting applications, and what an application knows about itself: its arguments, directory and environment.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns a PROGRAMRESULT when the process exits. What its ProgramMain() returned is in *pExitCode.
uint RunProgram(const char *sPath, const char *sArguments, int *pExitCode = NULL);
const char *GetArguments(void);								//What was typed after the name of this application.

//Starts a process that runs at the same time, on a console of its own. Returns PROGRAM_EXITED and its id if it
//	started, see SYS_PROGRAM_START, WAIT, KILL, DISPLAY and LIST.
uint StartProgram(const char *sPath, const char *sArguments, uint *pId);
uint WaitProgram(uint uId, uint uTimeout, int *pExitCode);	//PROGRAM_RUNNING if the time was up or CTRL+C came.
bool KillProgram(uint uId);
bool ShowProgram(uint uId);	//Brings its console to the front, Alt+F1 goes back to the shell. False if there is no such application.
uint ListPrograms(PROGRAMINFO *pOut, uint uMaxCount);		//All of them, also those that did not fit.
uint GetProgramId(void);
bool IsWindowProgram(const char *sPath);	//The file is an application with windows, for a desktop: PROGRAMFLAG_WINDOWS.

//The file that this application was loaded from, like "C:\APPS\FILEMAN.BXE".
const char *GetProgramPath(void);

//The current directory, like "C:\Folder". An application starts in the directory of the application that started it, which for the
//	shell is the directory of its prompt. Empty if there is none.
const char *GetCurrentFolder(void);
bool SetCurrentFolder(const char *sPath);	//Must be a complete path of a directory that exists.

//Environment variables, like PATH. An application starts with a copy of those of the application that started it, changes only
//	change its own copy. Names are letters, digits and _, and are not case sensitive. An empty value removes it.
bool GetEnv(const char *sName, char *sOut, uint uMaxSize);	//False if there is no such variable.
bool SetEnv(const char *sName, const char *sValue);			//False if the name is not valid, or there is no room.
bool GetEnvAt(uint uIndex, char *sOut, uint uMaxSize);		//"NAME=value" of each, by index. False after the last.

//Takes the next word of the arguments, or the text between double quotes, and moves *sArguments past it. False if there is none.
//	A word that does not fit in uMaxSize characters is cut off.
bool NextArgument(const char **sArguments, char *sOut, uint uMaxSize);

//Finds an application: sName as a path, or the name in the current directory and then in each directory of PATH, separated by
//	";". PROGRAM_EXTENSION (".BXE") is added if the name has no extension. sOut must have room for PROGRAM_MAX_PATH characters.
bool FindProgram(const char *sName, char *sOut);

//Finds a file or directory that comes with TediOS, like "System\Icons": next to the directory of this application ("D:\Apps\EDIT.BXE"
//	gives "D:\System\Icons"), or else on C:, the CD or the boot disk. sOut must have room for PROGRAM_MAX_PATH characters.
bool FindSystemFile(const char *sName, char *sOut);

//Like FindProgram(), or else next to this application: for one that comes with TediOS, also when there is no PATH.
bool FindInstalledProgram(const char *sName, char *sOut);

//Makes a complete path ("C:\Folder\File.txt") of a path that can be relative to the current directory, with "." and "..".
//	sOut must have room for PROGRAM_MAX_PATH characters. Returns false if it would be too long.
bool FullPath(const char *sPath, char *sOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

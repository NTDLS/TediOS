////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_APPLICATIONS_H_
#define _API_APPLICATIONS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starting applications, and what an application knows about itself: its arguments, directory and environment.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns a PROCESSRESULT when the process exits. What its ApplicationMain() returned is in *pExitCode.
//	It has the same input as this process, if there is one, or that of a ProcessInput: see PipedProcess.h.
uint RunApplication(const char *sPath, const char *sArguments, int *pExitCode = NULL, uint uInputId = INPUT_OWN);
const char *GetArguments(void);								//What was typed after the name of this application, as one text.

//Starts a process that runs at the same time, on a console of its own. Returns PROCESS_EXITED and its id if it
//	started, see SYS_PROCESS_START, WAIT, KILL, DISPLAY and LIST.
uint StartApplication(const char *sPath, const char *sArguments, uint *pId);
uint WaitProcess(uint uId, uint uTimeout, int *pExitCode);	//PROCESS_RUNNING if the time was up or CTRL+C came. pExitCode can be NULL.
bool KillProcess(uint uId);
bool ShowProcess(uint uId);	//Brings its console to the front, Alt+F1 goes back to the shell. False if there is no such application.
uint ListProcesses(PROCESSINFO *pOut, uint uMaxCount);		//All of them, also those that did not fit.
uint GetProcessId(void);
bool IsFormApplication(const char *sPath);		//The file is an application with forms, for a desktop: it uses the library Forms.

//Why an application did not start, to put after its name: "was built for another version of TediOS". uResult is what RunApplication() or
//	StartApplication() returned. The text is replaced by the next call.
const char *StartErrorText(uint uResult);

uint ListLibraries(LIBRARYINFO *pOut, uint uMaxCount);	//The libraries in memory. Returns how many, also those that did not fit.
uint ListDrivers(DRIVERLISTITEM *pOut, uint uMaxCount);	//All in System\Drivers, also those that are not needed. The same.

//The file that this application was loaded from, like "C:\Apps\FileMan.bxe".
const char *GetApplicationPath(void);

//The current directory, like "C:\Folder". An application starts in the directory of the application that started it, which for the
//	shell is the directory of its prompt. Empty if there is none.
const char *GetCurrentDirectory(void);
bool SetCurrentDirectory(const char *sPath);	//Must be a complete path of a directory that exists. It gets the capitals that it has on the disk.

//Environment variables, like PATH. An application starts with a copy of those of the application that started it, changes only
//	change its own copy. Names are letters, digits and _, and are not case sensitive. An empty value removes it.
bool GetEnv(const char *sName, char *sOut, uint uMaxSize);	//False if there is no such variable.
char *GetEnv(const char *sName);							//The same, for free(). NULL if there is none, or not enough memory.
bool SetEnv(const char *sName, const char *sValue);			//False if the name is not valid, or there is no room.
char *GetEnvAt(uint uIndex);								//"NAME=value" of each, by index, for free(). NULL after the last, or without memory.

//The arguments of an application are one text, of any length up to PROCESS_MAX_ARGUMENTS. Words are separated by spaces or tabs. A word in double quotes
//	can contain spaces, and "" in there is one quote: "say ""hi""" is the word say "hi".

//Takes the next word of the arguments, and moves *sArguments past it. False if there is none. A word that does not fit in uMaxSize characters
//	is cut off: for a path, APPLICATION_MAX_PATH is enough. TakeArgument() is for words of any length.
bool NextArgument(const char **sArguments, char *sOut, uint uMaxSize);
char *TakeArgument(const char **sArguments);	//The same, for free(). NULL if there is none, or not enough memory.

//The other way around: adds a word to the arguments for another application, with quotes if it needs them. False if it does not fit, then
//	nothing was added. An empty sArguments with PATH_ARGUMENT_SIZE has room for every path.
#define PATH_ARGUMENT_SIZE	(2 * APPLICATION_MAX_PATH + 2)
bool AddArgument(char *sArguments, uint uMaxSize, const char *sWord);
char *JoinArguments(uint uCount, const char *const *psWords);	//All of them in one text, for free(). NULL if there is not enough memory.

//The only argument of an application that opens a file: a path, which can have spaces without quotes too. Empty if there is none. False if it
//	is too long, and cut off. sOut must have room for APPLICATION_MAX_PATH characters.
bool GetFileArgument(char *sOut);

//Finds an application: sName as a path, or the name in the current directory and then in each directory of PATH, separated by
//	";". APPLICATION_EXTENSION (".bxe") is added if the name has no extension. sOut must have room for APPLICATION_MAX_PATH characters.
//	The name of an application of Windows, like "C:\Tools\nasm.exe", is that of the same application here: "nasm".
bool FindApplication(const char *sName, char *sOut);

//The same for a batch file, which the shell runs. BATCH_EXTENSION (".BAT") is added if the name has no extension.
bool FindBatchFile(const char *sName, char *sOut);

//Finds a file or directory that comes with TediOS, like "System\Icons": next to the directory of this application ("D:\Apps\Edit.bxe"
//	gives "D:\System\Icons"), or next to one that it is in ("D:\Apps\VisualDev\IDE\VisualDev.bxe" gives the same), or else on C:, the CD or the
//	boot disk. sOut must have room for APPLICATION_MAX_PATH characters.
bool FindSystemFile(const char *sName, char *sOut);

//Like FindApplication(), or else next to this application: for one that comes with TediOS, also when there is no PATH.
bool FindInstalledApplication(const char *sName, char *sOut);

//Makes a complete path ("C:\Folder\File.txt") of a path that can be relative to the current directory, with "." and "..".
//	sOut must have room for APPLICATION_MAX_PATH characters. Returns false if it would be too long.
bool FullPath(const char *sPath, char *sOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CFILES_H_
#define _CFILES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The shell commands for files and directories: Dir, Cd, Md, Rd, Type, Write, Copy and Del. Also runs and starts applications.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../../../Common/Application/API/File.h"

#define MAX_PATH_SIZE APPLICATION_MAX_PATH
#define EXIT_FAILED		126		//The exit code for an application that could not start, crashed or was killed.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileCommands {
public:
	FileCommands(void);

	void PrintPrompt(void);
	bool Execute(const char *sCommand);
	bool RunApplication(const char *sCommand, bool bStart, int *pExitCode); //bStart: at the same time, on another console.

private:
	void CheckDirectory(void);
	bool FullPath(const char *sPath, char *sOut);
	bool NextWord(const char **sText, char *sOut);
	void PrintError(const char *sPath);
	bool MayReplace(const char *sPath);
	bool Confirm(const char *sQuestion, const char *sPath);
	bool CreateFile(const char *sPath, File *pFile);

	void List(const char *sPath);
	void ChangeDirectory(const char *sPath);
	void MakeDirectory(const char *sPath);
	void RemoveDirectory(const char *sPath);
	void Delete(const char *sPath);
	void Type(const char *sPath);
	void Write(const char *sPath);
	void Copy(const char *sSource, char *sTarget);
	void Move(const char *sSource, char *sTarget);

	char sDirectory[MAX_PATH_SIZE]; //The current directory, like "C:\Folder". Empty if there are no formatted disks.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CFILES_H_
#define _CFILES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The shell commands for files and directories: Dir, Tree, Cd, Md, Rd, Type, Write, Copy, Move, Ren and Del. Also runs and starts applications.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../../../Common/Application/API/File.h"
#include "../../../Common/Application/API/FileSystem.h"

#define MAX_PATH_SIZE APPLICATION_MAX_PATH
#define EXIT_FAILED		126		//The exit code for an application that could not start, crashed or was killed.
#define MAX_WORDS		64		//Of one command.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the shell prints starts on a line of its own. After Enter the cursor is still behind the command, but not in a batch file or a pipe.
void StartLine(void);
void StartResult(const char *sBetween);	//The same for a short answer that stays on the line of the command: sBetween is only for behind it.

class FileCommands {
public:
	FileCommands(void);

	void PrintPrompt(void);
	void RefreshDirectory(void);				//Something else has changed the current directory.
	static bool IsCommand(const char *sCommand);	//Would Execute() know it?
	static const char *CommandName(uint uIndex);	//Of each command, NULL after the last one.
	bool Execute(const char *sCommand);			//False if it is not one of the commands here.
	bool Failed(void) const { return this->bFailed; }	//The last one.

	bool RunApplication(const char *sCommand, bool bStart, int *pExitCode); //bStart: at the same time, on another console.
	bool FindInCommand(const char *sCommand, char *sPath, const char **sArguments);
	void PrintStartError(const char *sPath, uint uResult);

	//The commands. Their names and options are in pWords and uOptions.
	void List(void);
	void Tree(void);
	void ChangeDirectory(void);
	void MakeDirectory(void);
	void RemoveDirectory(void);
	void Delete(void);
	void Type(void);
	void Write(void);
	void CopyCommand(void);
	void MoveCommand(void);
	void Rename(void);

private:
	void CheckDirectory(void);
	bool FullPath(const char *sPath, char *sOut);
	bool NextWord(const char **sText, char *sOut);
	bool ReadWords(const char *sPos, uint uKnown);
	void PrintError(const char *sPath);
	void PrintError(const FILEOPERATION *pOperation);
	void Fail(const char *sText, const char *sPath = "");
	bool MayReplace(const char *sPath);
	bool Confirm(const char *sQuestion, const char *sPath, bool bMore);
	bool CreateFile(const char *sPath, File *pFile);
	SYSFILEINFO *FindFiles(const char *sWord, char *sPath, uint *pCount);
	bool SetName(char *sPath, const char *sName);
	bool AddNameToDirectory(const char *sSource, char *sTarget);
	void PrintTree(char *sPath, char *sPrefix, uint *pDirectories, uint *pFiles);
	bool PrintFile(const char *sPath);
	bool Copy(const char *sSource, const char *sTarget, bool bDirectory);
	bool Move(const char *sSource, const char *sTarget);
	void CopyOrMove(bool bMove);

	bool bFailed;
	bool bAll;							//No questions any more.
	uint uOptions;						//A bit for each letter.
	uint uWords;
	const char *pWords[MAX_WORDS];			//In sText.
	char sText[1024];
	char sDirectory[MAX_PATH_SIZE]; //The current directory, like "C:\Folder". Empty if there are no formatted disks.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

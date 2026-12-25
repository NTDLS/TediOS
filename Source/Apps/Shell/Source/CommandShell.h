////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SHELL_H_
#define _SHELL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The shell: reads commands and runs them. CommandShell.cpp has the commands, Statements.cpp what puts them together: blocks, if, for, and batch files.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NO_STARTUP_FILE	"NOSTARTUP"	//The argument that leaves out System\Startup.yaml, for a shell that another application starts, like Cmd.
#define STARTUP_WINDOWS	"STARTUPWINDOWS"	//The argument to only start its applications with windows, once there is a desktop.
#define ONE_COMMAND		"/C "		//Before a command: the shell only runs that, and returns its exit code. Like for SshServ.
#define EXIT_UNKNOWN	127			//The exit code for a command that does not exist, as elsewhere.
#define DEFAULT_DISKS	"CDX"		//The disks in PATH that the startup file adds to: installed, CD, boot disk.
#define DEFAULT_PATH	"%c:\\Apps;%c:\\Apps\\VisualDev\\IDE;%c:\\Apps\\VisualDev\\Compiler"	//Of each disk.

#include "BatchFile.h"
#include "Command.h"
#include "Completion.h"
#include "FileCommands.h"
#include "../../../Common/StartupFile/StartupFile.h"

//What runs after a command.
enum FLOW {
	FLOW_NEXT = 0,		//The next one.
	FLOW_GOTO,			//The batch file goes on at its sPos.
	FLOW_RETURN,		//The batch file has ended, or the label that was called.
	FLOW_STOP,			//All batch files have: CTRL+C, or an error in one.
	FLOW_EXIT			//The shell has.
};

class CommandShell {
public:
	CommandShell(void);
	int Run(void);

	static bool IsShellCommand(const char *sCommand);	//Does the shell know it itself, or would it be an application?
	static const char *CommandName(uint uIndex);		//Of everything that the shell knows itself, NULL after the last one.
	//The batch file in the first word of a command, also without its extension. psArguments becomes what follows, it can be NULL.
	static bool FindBatchFile(const char *sCommand, char *sPath, const char **psArguments);

private:
	void DisplayHelp(void);
	void SetDefaultPath(void);
	void RunStartupFile(bool bWindows);
	void RunStartupEntry(const StartupEntry *pEntry, const char *sPath, bool bBatch);
	uint ExecuteCommand(char *sCommand);	//One, with the variables replaced. Sets iResult.
	void EchoCommand(const char *sText);
	void EchoState(const char *sText);
	void SetCommand(const char *sArguments);
	void PathCommand(const char *sArguments);
	void WhereCommand(const char *sArguments);
	void PauseCommand(void);
	uint ExitCommand(const char *sArguments);
	void ChangeBatch(const char *sCommand);

	//In Statements.cpp. They return a FLOW:
	uint Execute(const char *sText);			//What was typed.
	uint RunCommand(Command *pCommand);
	uint RunBlock(Command *pCommand);
	uint RunSimple(Command *pCommand);
	uint RunIf(Command *pCommand);
	uint RunFor(Command *pCommand);
	uint RunForItems(Command *pCommand, const char *sSet);
	uint RunForNumbers(Command *pCommand, const char *sSet);
	uint RunForLines(Command *pCommand, const char *sSet);
	uint RunForText(Command *pCommand, char *sText, struct _tag_Line_Options *pOptions);
	uint RunWithValue(Command *pCommand, char cVariable, const char *sValue);
	uint RunBatchFile(const char *sPath, const char *sName, const char *sArguments);
	uint RunLines(BatchFile *pFile);
	uint GotoCommand(const char *sLabel);
	uint CallCommand(const char *sArguments);
	uint FailBatch(const char *sText, const char *sName);
	bool Test(Command *pCommand);
	bool Expand(Command *pCommand);
	char *ReadForSet(const char *sName, bool bCommand);

	FileCommands Files;
	Completion Completer;				//For Tab.
	bool bRaw;							//Started by a Pipeline.
	bool bEcho;							//A batch file displays its commands.
	int iResult;						//Of the last command, for "&&" and "||": 0 is good.
	int iErrorLevel;					//The same, but only of applications and commands that can fail.
	BatchFile *pBatch;					//That runs now, or NULL.
	LOOPVALUES Loops;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

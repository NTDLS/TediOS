////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SHELL_H_
#define _SHELL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Console Shell Functions.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONSOLE_CMD_SIZE 512

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STARTUP_FILE	"System\\Startup.sh"	//On the disk that TediOS started from, or else on C:.
#define STARTUP_MAX_SIZE	(1024 * 1024)
#define NO_STARTUP_FILE	"NOSTARTUP"	//The argument that leaves it out, for a shell that another application starts, like Cmd.
#define ONE_COMMAND		"/C "		//Before a command: the shell only runs that, and returns its exit code. Like for SshServ.
#define EXIT_UNKNOWN	127			//The exit code for a command that does not exist, as elsewhere.
#define DEFAULT_PATH	"C:\\Apps;D:\\Apps;X:\\Apps" //Until the startup file sets it: installed, CD, boot disk.

#include "FileCommands.h"

class CommandShell {
public:
	int Run(void);

	static bool IsShellCommand(const char *sCommand);	//Does the shell know it itself, or would it be an application?
	//Replaces %NAME% with the value of the variable, and %% with %. A variable that does not exist becomes nothing.
	static void ExpandVariables(const char *sIn, char *sOut, int iMaxSize);

private:
	void DisplayHelp(void);
	void RunStartupFile(void);
	static bool FindStartupFile(char *sOut, uint uMaxSize);
	bool Execute(const char *sLine);	//False for Exit. Sets iExitCode.
	bool ExecuteCommand(char *sCommand);	//One, with the variables replaced.
	void EchoCommand(const char *sText);
	void SetCommand(const char *sArguments);
	void PathCommand(const char *sArguments);

	FileCommands Files;
	bool bRaw;							//Started by a Pipeline.
	int iExitCode;						//Of the last application, or 1 if a command here failed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PIPELINE_H_
#define _PIPELINE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A command line with "|", "<", ">" or ">>", like "dir | find .txt | sort > list.txt". Each command between "|" is a stage. All of them run at the
        same time, each as a process of its own, and threads of the shell carry the text from one to the next. A command of the shell itself
        runs in another shell, with RAW_COMMAND, and so does a batch file.

    The last stage runs on the console of the shell if its text does not go to a file, so an application like More can still read the keyboard.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/Application/API/File.h"
#include "../../../Common/Application/API/PipedProcess.h"
#include "Command.h"
#include "FileCommands.h"

#define RAW_COMMAND			"/R "		//Before a command: like ONE_COMMAND, but "%", "|", "<" and ">" in it are just characters.
#define NO_FILE				"NUL"		//Text that goes here is gone.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Stage {
	char *sCommand;					//Allocated. NULL if the stage is not used.
	char sPath[APPLICATION_MAX_PATH];	//The application that runs it.
	const char *sArguments;			//A part of sCommand.
	bool bShell;					//It is a command of the shell, or a batch file.
	PipedProcess Process;			//Not used if it runs on the console of the shell.
	ProcessInput Input;				//What it gets, except for the first stage without "<".
	uint uResult;					//PROCESSRESULT
	int iExitCode;
} STAGE;

class Pipeline {
public:
	Pipeline(FileCommands *pFiles);
	~Pipeline(void);

	//The commands, with the values of the variables. sInputName and sOutputName are what is after "<" and ">", or NULL. Returns the exit code of the last stage.
	int Run(char *const *psTexts, uint uTexts, const char *sInputName, const char *sOutputName, bool bAppend);

private:
	Pipeline(const Pipeline &);
	Pipeline &operator=(const Pipeline &);
	bool Set(char *const *psTexts, uint uTexts, const char *sInputName, const char *sOutputName, bool bAppend);
	bool AddStage(const char *sText);
	bool SetFileName(const char *sName, char *sOut);
	bool Prepare(STAGE *pStage);
	bool CheckOutput(void);
	int RunStages(void);
	void SaveOutput(STAGE *pStage);
	void PrintResults(void);

	FileCommands *pFiles;
	STAGE Stages[PIPELINE_STAGES];
	uint uStages;
	char sInput[APPLICATION_MAX_PATH];		//Complete, empty for none.
	char sOutput[APPLICATION_MAX_PATH];
	bool bAppend;
	bool bDiscard;							//The output is NO_FILE.
	File InputFile;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

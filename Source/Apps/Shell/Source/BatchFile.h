////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BATCHFILE_H_
#define _BATCHFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A batch file that runs, or a label in it that was called: each call has arguments of its own. And everything that is written with a %: %NAME%, %1, %~dp0, and
        the %%A of a for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../../../Common/Text/TextBuffer.h"

#define BATCH_MAX_SIZE		(16 * 1024 * 1024)
#define BATCH_MAX_CALLS		200		//A file that calls itself.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What setlocal remembers, for endlocal or the end of the file.
class SavedVariables {
public:
	SavedVariables(SavedVariables *pPrevious);
	~SavedVariables(void);
	void Restore(void);			//The variables. The directory is for the shell.
	const char *Directory(void) const { return this->sDirectory; }

	SavedVariables *pPrevious;

private:
	SavedVariables(const SavedVariables &);
	SavedVariables &operator=(const SavedVariables &);
	char **psVariables;			//"NAME=value"
	uint uCount;
	char sDirectory[APPLICATION_MAX_PATH];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class BatchFile {
public:
	BatchFile(BatchFile *pCaller);
	~BatchFile(void);			//Also restores what setlocal has remembered.

	bool Load(const char *sPath, const char *sName, const char *sArguments);	//False if it can not be read, see FileSystem::LastErrorText().
	void CallLabel(const char *sName, const char *sArguments);	//In the file of the caller. GoTo() comes next.
	const char *FindLabel(const char *sName) const;	//The line after it. NULL if there is none. EOF is the end of the file.
	uint LineOf(const char *sPosition) const;

	void Shift(void);
	void SaveVariables(void);
	bool RestoreVariables(void);	//False if there are none.

	const char *Text(void) const { return this->sText; }
	const char *Path(void) const { return this->sPath; }
	const char *Argument(uint uIndex) const { return (uIndex < this->uArguments) ? this->psArguments[uIndex] : ""; }	//With its quotes. 0 is the name.
	const char *AllArguments(void) const { return this->sAll ? this->sAll : ""; }

	BatchFile *pCaller;
	uint uCalls;				//How many call each other.
	const char *sPos;			//The next line.

private:
	BatchFile(const BatchFile &);
	BatchFile &operator=(const BatchFile &);
	void SetArguments(const char *sName, const char *sArguments);
	void AddArgument(const char *pText, uint uLength);

	char *sFile;				//Allocated, NULL if the text is that of the caller.
	const char *sText;
	char sPath[APPLICATION_MAX_PATH];
	char **psArguments;
	uint uArguments;
	char *sAll;
	SavedVariables *pSaved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The values of the loops that run now, by their letter.
typedef struct _tag_Loop_Values {
	char *sValues[128];
} LOOPVALUES;

namespace Variables {
	//Replaces %NAME% and, in a batch file, its arguments: %1, %*, %~dp0. "%%" becomes "%". A variable that does not exist becomes nothing.
	//	The result is for free(), NULL if there is not enough memory.
	char *Expand(const char *sText, const BatchFile *pBatch, int iErrorLevel);
	//Replaces %A and %~nxA, for each loop that runs now.
	char *ExpandLoops(const char *sText, const LOOPVALUES *pLoops);
	//The value of a variable, for free(). NULL if there is none. Also those that the shell makes: ERRORLEVEL, CD, RANDOM, OS and TEMP.
	char *Get(const char *sName, int iErrorLevel);
	//Takes all quotes out, for the name of a file.
	void Unquote(char *sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

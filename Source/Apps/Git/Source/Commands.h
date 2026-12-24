////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_COMMANDS_H_
#define _GIT_COMMANDS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The commands. Each function is one word after "git", and returns the exit code of the process: 0 if it worked. When it returns
        COMMAND_FAILED, Fail() has the reason.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Remote.h"
#include "WorkTree.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COMMAND_OK		0
#define COMMAND_FAILED	1
#define COMMAND_NO		2		//It did not work, and everything about it is on the screen already.

//What the user typed after the name of the command. Options can be anywhere, those after "--" are paths.
class Arguments {
public:
	Arguments(void);
	void Parse(const char *sText);

	//Several short ones can be in one word, like "-am". Commands take those with a value first, then the value can look like an option.
	bool Option(const char *sShort, const char *sLong);			//Was it there? Either can be NULL.
	const char *Value(const char *sShort, const char *sLong);	//"-b name", "--branch name" or "--branch=name". NULL if it is not there. Next call: the next one.
	uint Number(const char *sShort, const char *sLong, uint uDefault);
	const char *Dashed(void);			//"5" of an option like "-5". NULL if there is none.

	//After all options were taken: false if one is left that the command does not know, or a value is missing.
	bool Check(uint uMin, uint uMax);
	uint Count(void) const { return this->Rest.Count(); }		//What is left, in front of "--".
	const char *operator[](uint uIndex) const { return this->Rest[uIndex]; }
	bool HasDashes(void) const { return this->iDashes >= 0; }
	const TextList *Paths(void) const { return &this->After; }	//After "--".

private:
	bool TakeLetter(uint uWord, const char *sShort, bool bLast);

	TextList Words;
	PodList<byte> Used;
	PodList<uint> Letters;		//Of each word that has several short options: the bits of those that were taken.
	TextList Rest;
	TextList After;
	int iDashes;
	bool bMissing;
	const char *sMissing;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef int (*COMMAND)(Arguments *pArguments);

//CloneCommands.cpp
int CommandInit(Arguments *pArguments);
int CommandClone(Arguments *pArguments);
int CommandFetch(Arguments *pArguments);
int CommandPull(Arguments *pArguments);
int CommandPush(Arguments *pArguments);
int CommandRemote(Arguments *pArguments);
int CommandLsRemote(Arguments *pArguments);
int CommandConfig(Arguments *pArguments);

//FileCommands.cpp
int CommandStatus(Arguments *pArguments);
int CommandAdd(Arguments *pArguments);
int CommandRemove(Arguments *pArguments);
int CommandMove(Arguments *pArguments);
int CommandRestore(Arguments *pArguments);
int CommandReset(Arguments *pArguments);
int CommandLsFiles(Arguments *pArguments);

//BranchCommands.cpp
int CommandBranch(Arguments *pArguments);
int CommandCheckout(Arguments *pArguments);
int CommandSwitch(Arguments *pArguments);
int CommandMerge(Arguments *pArguments);
int CommandTag(Arguments *pArguments);

//HistoryCommands.cpp
int CommandCommit(Arguments *pArguments);
int CommandLog(Arguments *pArguments);
int CommandShow(Arguments *pArguments);
int CommandDiff(Arguments *pArguments);
int CommandRevParse(Arguments *pArguments);
int CommandCatFile(Arguments *pArguments);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The repository of the current directory. pIndex can be NULL, otherwise it is read, and there must be files to work on.
bool OpenHere(Repository *pRepository, GitIndex *pIndex);
bool AddPaths(Repository *pRepository, const Arguments *pArguments, uint uFirst, PathFilter *pOut);	//Those from uFirst on, and after "--".

//Puts all changes of files that Git knows into the index. bNew: also files that it does not know. pFilter can be NULL.
bool AddChanges(Repository *pRepository, GitIndex *pIndex, PathFilter *pFilter, bool bNew);

//Writes these files as they are in the index, or in pSource, which also changes the index then.
bool RestoreFiles(Repository *pRepository, GitIndex *pIndex, PathFilter *pFilter, const FileList *pSource, bool bIndex, bool bFiles);

//Takes MERGE_HEAD and MERGE_MSG away, when the merge is over.
bool ForgetMerge(Repository *pRepository);
bool IsMerging(Repository *pRepository, OBJECTID *pTheirs);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

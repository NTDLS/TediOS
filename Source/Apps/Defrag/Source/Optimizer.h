////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OPTIMIZER_H_
#define _OPTIMIZER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Decides which blocks of a disk have to move where, and moves them, one piece of at most 64 KB at a time. It has no screen of its
        own. It works on what DiskChecker found, which must be a disk without problems.

    A full optimization goes through the disk from the start. First come the directories, then the files in the order that they are in
        now, so a disk that is already in order is left alone. What is in the way moves to the free space after the last file.
    Unfragmenting only moves each file that is in pieces to a free space that is large enough. That is quicker, but leaves gaps.
    Between two moves everything on the disk is complete, so it can stop at any time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SFSFormat.H"

#include "../../../Common/DiskTools/DiskChecker.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum {
	METHOD_FULL = 0,
	METHOD_UNFRAGMENT
};

//Results of Step().
enum {
	STEP_MORE = 0,		//Call it again. See LastMove().
	STEP_DONE,
	STEP_CHANGED,		//Another application has written to the disk: check it and start again.
	STEP_IN_USE,		//An application has a file open. Step() can be called again.
	STEP_FAILED			//See ErrorText().
};

//How the disk is now.
typedef struct _tag_Optimizer_Analysis {
	uint uItems;		//Files and directories that have blocks.
	uint uFragmented;	//Those that are in more than one piece. Going around a bad block does not count.
	uint uGaps;			//Free blocks before the last one in use.
} ANALYSIS;

//The place of one file or directory.
typedef struct _tag_Optimizer_Item {
	uint uFirstBlock;
	uint uBlocks;
	uint uEntryBlock;
	uint uEntryIndex;
} OPTIMIZERITEM;

class Optimizer {
public:
	Optimizer(void);
	~Optimizer(void);

	//After a check without problems. False if there is not enough memory.
	bool Start(DiskChecker *pChecker, uint uMethod);
	bool IsStarted(void);
	uint Step(void);						//STEP_*, with at most one move.

	void Analyze(ANALYSIS *pOut);
	static bool IsNecessary(const ANALYSIS *pNow, uint uMethod);
	uint Percent(void);
	uint MovedBlocks(void);					//Since the object was made.
	const SFSMOVE *LastMove(void);			//uCount is 0 if the last step did not move anything.
	const char *ErrorText(void);

	uint BlockState(uint uBlock);			//Its value in the map.
	uint Finished(void);					//METHOD_FULL: the blocks before this one are where they should be.

private:
	void Free(void);
	uint Fail(const char *sText);
	bool IsFragmented(uint uItem);
	void AddToOrder(bool bDirectories);

	bool NextItem(void);
	uint StepFull(void);
	uint StepUnfragment(void);
	uint MoveInPlace(uint uCount);
	uint MoveAway(uint uFrom);
	uint Move(uint uFrom, uint uTo, uint uCount);

	uint CountRun(uint uBlock, uint uMaxCount);
	uint CountFree(uint uBlock, uint uMaxCount);
	bool FindSpace(uint uStart, uint uEnd, uint uNeeded, uint *uBest, uint *uBestCount);
	uint FindBestFit(uint uNeeded);

	DiskChecker *pChecker;
	uint uMethod;
	const char *sError;
	uint uChanges;
	uint uRootBlock;
	uint uTotalBlocks;
	uint uMaxBlocks;		//In one move.

	uint *pMap;
	uint *pPrevious;		//The block before each one in its file, 0 for the first.
	uint *pOwners;			//The item + 1, or 0.
	OPTIMIZERITEM *pItems;
	uint uItems;
	uint *pOrder;			//The items in the order that they get on the disk.
	uint uOrdered;

	uint uOrder;			//The next one in pOrder.
	uint uItem;				//The current one.
	uint uLeft;				//Blocks of it that are not in place yet.
	uint uBlock;			//The first of those.
	uint uTarget;			//Where it has to go.
	uint uSpaceStart;		//The free space after everything, for METHOD_FULL.
	uint uSpace;			//Where to look in it.

	uint uTotalWork;		//Blocks.
	uint uDoneWork;
	uint uMoved;
	SFSMOVE Last;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

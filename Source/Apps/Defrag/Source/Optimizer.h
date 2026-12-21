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
    It does not keep anything for each block: the map is that of the checker (BlockMap.h), read in pieces, and which file has a block
        comes from a list of runs, sorted by where they are. A run is blocks of one file that are next to each other on the disk and in
        the file. A disk in order has about as many runs as files.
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

//Blocks of one file that follow each other, on the disk and in the file.
typedef struct _tag_Optimizer_Run {
	uint uStart;
	uint uCount;
	uint uItem;
	uint uPrevious;		//The block before uStart in the file, 0 if uStart is its first block.
} OPTIMIZERRUN;

#define NO_RUN	0xFFFFFFFFu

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
	uint Starts(void);						//How many times Start() worked: what was found before may be different now.
	uint Finished(void);					//METHOD_FULL: the blocks before this one are where they should be.

private:
	void Free(void);
	uint Fail(const char *sText);
	bool IsFragmented(uint uItem);
	void AddToOrder(bool bDirectories);

	bool FindRuns(void);
	void SortRuns(void);
	bool InsertRun(uint uIndex, uint uStart, uint uCount, uint uItem, uint uPrevious);
	void DeleteRun(uint uIndex);
	uint FindRun(uint uBlock);
	uint FirstRunAfter(uint uBlock);
	bool TakeBlocks(uint uFrom, uint uCount);
	bool AddBlocks(uint uStart, uint uCount, uint uItem, uint uPrevious);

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

	BlockMap *pMap;			//Of the checker.
	OPTIMIZERRUN *pRuns;	//By uStart.
	uint uRuns;
	uint uMaxRuns;
	uint uStarts;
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

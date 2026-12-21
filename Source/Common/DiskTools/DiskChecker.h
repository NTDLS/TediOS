////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISKCHECKER_H_
#define _DISKCHECKER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Checks the file system of a disk, in small steps so that the application can draw and read keys in between. It has no screen of its
        own. Checking only reads. Fix() repairs one of the problems that were found, see Repairs.cpp.
    It keeps two bits for each block, and reads the map in pieces (BlockMap.h), so that it also works on a disk of 2 TB.
    Other applications can use the disk meanwhile. When one of them writes to it, the check waits until that is done and starts
        again: what was read before would no longer match the rest.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"
#include "../SFSFormat.H"

#include "BlockMap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHECK_BUFFER_SIZE	65536	//Holds at least one block of the largest size.
#define CHECK_MAX_PROBLEMS	200		//More are counted, but not described.
#define CHECK_MAX_RESTARTS	20
#define CHECK_WAIT_TIME		100		//Milliseconds. Between looking if another application still writes.
#define CHECK_QUIET_WAITS	5		//So many without writing, and the check starts again.
#define CHECK_MAX_WAITS		600		//In total, a minute.
#define CHECK_NO_ITEM		0xFFFFFFFFu

//The areas, in the order that they are checked.
enum {
	CHECKAREA_SUPERBLOCK = 0,
	CHECKAREA_MAP,
	CHECKAREA_DIRECTORIES,
	CHECKAREA_LOST,
	CHECKAREA_SURFACE,	//Not by Step(), see SurfaceScan.h. Its result goes to SetBadBlocks().

	CHECKAREA_COUNT
};

//Results of Step().
enum {
	CHECK_MORE = 0,		//Call it again.
	CHECK_RESTARTED,	//The same, but it waits and starts from the first area again because the disk was changed.
	CHECK_DONE,			//Everything is checked, or as much as the damage allows.
	CHECK_FAILED		//It could not be checked, see ErrorText().
};

//Kinds of problems. What else a CHECKPROBLEM has depends on it.
enum {
	PROBLEM_NOT_FIXABLE = 0,
	PROBLEM_SUPERBLOCK,
	PROBLEM_NOT_RESERVED,	//Blocks of the boot area and the map.
	PROBLEM_RESERVED,		//Blocks for files.
	PROBLEM_NAME,			//uItem
	PROBLEM_SAME_NAME,		//uItem
	PROBLEM_ATTRIBUTES,		//uItem
	PROBLEM_NO_BLOCKS,		//uItem
	PROBLEM_SIZE,			//uItem
	PROBLEM_CHAIN,			//uItem, uPrevious: the last good block, or 0.
	PROBLEM_CROSSED,		//uItem, uPrevious, uBlock: the block that uOther also has.
	PROBLEM_BAD_BLOCK,		//uBlock
	PROBLEM_LOST
};

typedef struct _tag_Check_Problem {
	uint uArea;
	uint uKind;
	uint uItem;
	uint uBlock;
	uint uPrevious;
	uint uOther;
	char *sText;
} CHECKPROBLEM;

//Results of Fix().
enum {
	FIX_DONE = 0,
	FIX_CHECK_AGAIN,	//Also repaired, but check the disk again before anything else is repaired.
	FIX_CHANGED,		//Another application has changed the disk: check it again.
	FIX_FAILED			//See FixError().
};

//A file or directory that was found.
typedef struct _tag_Check_Item {
	uint uParent;		//Index of its directory. The root directory, 0, has itself.
	uint uEntryBlock;	//Where its directory entry is. The root directory has none.
	uint uEntryIndex;
	uint uFirstBlock;
	uint uBlocks;		//That belong to it and to nothing else.
	uint uNameHash;		//Of the name in capitals, to find two with the same name.
	bool bDirectory;
	char sName[FILE_MAX_NAME];
} CHECKITEM;

typedef struct _tag_Check_Totals {
	uint uBlockSize;
	uint uTotalBlocks;
	uint uFreeBlocks;
	uint uUsedBlocks;	//By files and directories, or lost.
	uint uBadBlocks;
	uint uFiles;
	uint uDirectories;	//Without the root directory.
	uint uLostBlocks;
} CHECKTOTALS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DiskChecker {
public:
	DiskChecker(void);
	~DiskChecker(void);

	bool Start(char cDrive);	//Also starts again. False if it can not be checked, see ErrorText().
	uint Step(void);			//CHECK_*

	void CheckAgain(void);		//From the first area, but remembers the bad blocks.

	//bSave: lost blocks become files in the directory "Found" of the disk, instead of free space.
	uint Fix(uint uProblem, bool bSave);	//FIX_*
	const char *FixText(uint uProblem);		//What Fix() will do, or NULL if this can not be repaired.
	const char *FixError(void);

	//The blocks that a surface scan could not read. Makes a copy.
	bool SetBadBlocks(const uint *pBlocks, uint uCount);
	const char *Root(void);					//Like "C:\\".
	uint BlockState(uint uBlock);			//Its value in the map.
	BlockMap *Map(void);					//For applications that move blocks: they Set() what they changed.

	//What was found, after a check without problems. For applications that move files.
	uint ItemCount(void);
	const CHECKITEM *GetItem(uint uItem);	//0 is the root directory.
	uint RootBlock(void);					//The first block that is not of the boot area or the map.
	uint Changes(void);						//Of SYS_SFS_GETCHANGES when the disk was checked.

	uint Area(void);			//CHECKAREA_* that it is working on, or CHECKAREA_COUNT at the end.
	bool IsChecked(uint uArea);	//False for the areas after damage that stopped the check.
	uint Percent(void);
	char Drive(void);
	const char *ErrorText(void);
	const CHECKTOTALS *Totals(void);

	uint ProblemCount(void);			//All of them.
	uint ProblemCount(uint uArea);
	uint DescribedProblems(void);		//Those that GetProblem() has, at most CHECK_MAX_PROBLEMS.
	const CHECKPROBLEM *GetProblem(uint uIndex);

private:
	void Reset(void);
	void Free(void);
	uint Fail(const char *sText);
	uint WaitForQuiet(void);
	uint StopAtDamage(void);
	void AddProblem(uint uArea, uint uKind, uint uItem, uint uBlock, uint uPrevious, uint uOther,
		const char *sFormat, ...) __attribute__((format(printf, 8, 9)));

	uint CheckSuperBlock(void);
	uint CheckMap(void);
	void CountMap(uint uFirst, uint uEnd);
	uint CheckDirectories(void);
	uint CheckLost(void);
	void CheckBadBlocks(void);

	bool IsFileBlock(uint uBlock);
	bool IsInUse(uint uBlock);
	bool IsLost(uint uBlock);
	bool IsClaimed(uint uBlock);
	void SetClaimed(uint uBlock);
	bool IsLinked(uint uBlock);
	void SetLinked(uint uBlock);
	bool ChainHas(uint uItem, uint uBlock);
	uint FindOwner(uint uBlock);
	uint MapFailed(void);
	void CheckEntry(const INDEXENTRY *pEntry, uint uBlock, uint uIndex);
	bool AddItem(uint uParent, const char *sName, bool bDirectory, uint uFirstBlock);
	bool ClaimBlocks(uint uItem);
	const char *GetPath(uint uItem, char *sOut, uint uMaxSize);

	//Repairs.cpp:
	uint Repair(SFSREPAIR *pRepair);
	uint FixLinks(uint uBlock, uint uCount, uint uValue);
	uint FixRuns(bool (DiskChecker::*Matches)(uint), uint uFrom, uint uTo, uint uValue);
	bool IsNotReserved(uint uBlock);
	bool IsReserved(uint uBlock);
	bool ReadEntry(uint uItem, INDEXENTRY *pOut);
	uint WriteEntry(uint uItem, const INDEXENTRY *pEntry);
	uint FindFreeBlock(void);
	bool IsKnownBad(uint uBlock);
	bool FindPrevious(uint uItem, uint uBlock, uint *uPrevious);
	uint LinkChain(uint uItem, uint uPrevious, uint uBlock);
	uint CutChain(uint uItem, uint uLastBlock);
	uint FixCrossed(const CHECKPROBLEM *pProblem);
	uint CopyChain(const CHECKPROBLEM *pProblem);
	uint FixBadBlock(uint uBlock);
	uint FixName(uint uItem);
	uint SaveLost(void);
	uint SaveChain(uint uFirstBlock, uint *uNumber);
	uint FindInDirectory(uint uDirectoryBlock, const char *sName, SFSREPAIR *pOut);

	char sRoot[4];			//"C:\"
	const char *sError;
	uint uChanges;			//Of the disk when the check started.
	uint uRestarts;
	uint uQuietWaits;		//Still to do, or 0 if it is not waiting.
	uint uWaits;			//All of them.

	uint uArea;
	uint uLastArea;			//The last one that could be checked.
	uint uPosition;			//In the area: the next block of the map, or the next block of the directory.
	uint uDirectory;		//The item whose entries are being read.
	uint uDirectoryBlock;	//How many of its blocks have been read.
	uint uDirectoryItems;	//The first item in it.
	uint uClaimed;			//Blocks of all files and directories so far.

	uint uNotReserved;		//While the map is read: blocks of the boot area and the map itself that a file could get.
	uint uReserved;			//Other blocks that no file can get.
	bool bLinksDone;		//Of the lost blocks: which ones others link to.
	uint uChains;			//Of lost blocks.

	BlockMap Blocks;
	byte *pClaimed;			//A bit for each block: a file or directory has it, or it was saved as a lost block.
	byte *pLinked;			//A bit for each block: it is lost, and another lost block links to it.
	byte *pBuffer;

	CHECKITEM *pItems;
	uint uItems;
	uint uMaxItems;

	CHECKPROBLEM Problems[CHECK_MAX_PROBLEMS];
	uint uDescribed;
	uint uProblems[CHECKAREA_COUNT];

	uint *pBad;				//Blocks that the surface scan could not read.
	uint uBad;
	bool bSurface;			//It has been done.
	const char *sFixError;
	uint uNextFree;			//Where to look for a free block.

	SUPERBLOCK SB;
	CHECKTOTALS Total;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

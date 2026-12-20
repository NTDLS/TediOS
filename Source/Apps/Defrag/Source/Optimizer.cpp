////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OPTIMIZER_CPP_
#define _OPTIMIZER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "Optimizer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SKIP	65536	//Blocks that are already in place, in one step.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Optimizer::Optimizer(void)
{
	this->pMap = NULL;
	this->pPrevious = NULL;
	this->pOwners = NULL;
	this->pItems = NULL;
	this->pOrder = NULL;
	this->uMoved = 0;
	this->uTotalWork = 0;
	this->uDoneWork = 0;
	this->sError = "";
	memset(&this->Last, 0, sizeof(this->Last));
}

Optimizer::~Optimizer(void)
{
	this->Free();
}

void Optimizer::Free(void)
{
	free(this->pMap);
	free(this->pPrevious);
	free(this->pOwners);
	free(this->pItems);
	free(this->pOrder);
	this->pMap = NULL;
	this->pPrevious = NULL;
	this->pOwners = NULL;
	this->pItems = NULL;
	this->pOrder = NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Optimizer::Fail(const char *sText)
{
	this->sError = sText;
	return STEP_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Optimizer::Start(DiskChecker *pChecker, uint uMethod)
{
	this->Free();
	this->pChecker = pChecker;
	this->uMethod = uMethod;
	this->sError = "";
	this->uChanges = pChecker->Changes();
	this->uRootBlock = pChecker->RootBlock();
	this->uTotalBlocks = pChecker->Totals()->uTotalBlocks;
	this->uMaxBlocks = SFS_MAX_MOVE_BYTES / pChecker->Totals()->uBlockSize;
	this->uItems = pChecker->ItemCount();
	this->Last.uCount = 0;

	const size_t uBytes = (size_t)this->uTotalBlocks * sizeof(uint);
	this->pMap = (uint *)malloc(uBytes);
	this->pPrevious = (uint *)malloc(uBytes);
	this->pOwners = (uint *)malloc(uBytes);
	this->pItems = (OPTIMIZERITEM *)malloc((size_t)this->uItems * sizeof(OPTIMIZERITEM));
	this->pOrder = (uint *)malloc((size_t)this->uItems * sizeof(uint));
	if(!this->pMap || !this->pPrevious || !this->pOwners || !this->pItems || !this->pOrder)
	{
		this->Free();
		this->sError = "There is not enough memory";
		return false;
	}

	memset(this->pPrevious, 0, uBytes);
	for(uint uIndex = 0; uIndex < this->uTotalBlocks; uIndex++)
	{
		this->pMap[uIndex] = pChecker->BlockState(uIndex);
		this->pOwners[uIndex] = pChecker->BlockOwner(uIndex);
	}
	for(uint uIndex = this->uRootBlock; uIndex < this->uTotalBlocks; uIndex++)
	{
		if(this->pOwners[uIndex] && this->pMap[uIndex] != SFSMAP_END)
		{
			this->pPrevious[this->pMap[uIndex]] = uIndex;
		}
	}
	for(uint uIndex = 0; uIndex < this->uItems; uIndex++)
	{
		const CHECKITEM *pItem = pChecker->GetItem(uIndex);
		this->pItems[uIndex].uFirstBlock = pItem->uFirstBlock;
		this->pItems[uIndex].uBlocks = pItem->uBlocks;
		this->pItems[uIndex].uEntryBlock = pItem->uEntryBlock;
		this->pItems[uIndex].uEntryIndex = pItem->uEntryIndex;
	}

	this->uOrdered = 0;
	this->AddToOrder(true);
	this->AddToOrder(false);

	this->uTotalWork = 0;
	this->uDoneWork = 0;
	for(uint uIndex = 0; uIndex < this->uOrdered; uIndex++)
	{
		const uint uItem = this->pOrder[uIndex];
		this->uTotalWork += (uMethod == METHOD_FULL || this->IsFragmented(uItem)) ? this->pItems[uItem].uBlocks : 0;
	}

	//Where everything ends when there are no gaps any more.
	uint uUsed = 0;
	for(uint uIndex = this->uRootBlock; uIndex < this->uTotalBlocks; uIndex++)
	{
		uUsed += (this->pOwners[uIndex] != 0);
	}
	this->uSpaceStart = this->uRootBlock;
	while(uUsed > 0 && this->uSpaceStart < this->uTotalBlocks)
	{
		uUsed -= (this->pMap[this->uSpaceStart++] != SFSMAP_BAD);
	}
	this->uSpace = this->uSpaceStart;

	this->uOrder = 0;
	this->uLeft = 0;
	this->uTarget = this->uRootBlock;
	return true;
}

bool Optimizer::IsStarted(void)
{
	return this->pOrder != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//By their place on the disk now. The root directory is the first one, because nothing can be before it.
void Optimizer::AddToOrder(bool bDirectories)
{
	for(uint uIndex = this->uRootBlock; uIndex < this->uTotalBlocks; uIndex++)
	{
		const uint uOwner = this->pOwners[uIndex];
		if(uOwner && this->pItems[uOwner - 1].uFirstBlock == uIndex && this->pChecker->GetItem(uOwner - 1)->bDirectory == bDirectories)
		{
			this->pOrder[this->uOrdered++] = uOwner - 1;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Optimizer::IsFragmented(uint uItem)
{
	uint uCurrent = this->pItems[uItem].uFirstBlock;
	for(uint uCount = 1; uCount < this->pItems[uItem].uBlocks; uCount++)
	{
		uint uExpected = uCurrent + 1;
		while(uExpected < this->uTotalBlocks && this->pMap[uExpected] == SFSMAP_BAD)
		{
			uExpected++;
		}
		uCurrent = this->pMap[uCurrent];
		if(uCurrent != uExpected)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Optimizer::Analyze(ANALYSIS *pOut)
{
	memset(pOut, 0, sizeof(ANALYSIS));
	for(uint uIndex = 0; uIndex < this->uOrdered; uIndex++)
	{
		pOut->uItems++;
		pOut->uFragmented += this->IsFragmented(this->pOrder[uIndex]);
	}
	uint uFree = 0;
	for(uint uIndex = this->uRootBlock; uIndex < this->uTotalBlocks; uIndex++)
	{
		uFree += (this->pMap[uIndex] == SFSMAP_FREE);
		pOut->uGaps = this->pOwners[uIndex] ? uFree : pOut->uGaps;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moving files only to get the directories first is not worth the time.
bool Optimizer::IsNecessary(const ANALYSIS *pNow, uint uMethod)
{
	return pNow->uFragmented || (pNow->uGaps && uMethod == METHOD_FULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Optimizer::Step(void)
{
	this->Last.uCount = 0;
	return (this->uMethod == METHOD_FULL) ? this->StepFull() : this->StepUnfragment();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//False after the last one.
bool Optimizer::NextItem(void)
{
	if(this->uOrder == this->uOrdered)
	{
		return false;
	}
	this->uItem = this->pOrder[this->uOrder++];
	this->uLeft = this->pItems[this->uItem].uBlocks;
	this->uBlock = this->pItems[this->uItem].uFirstBlock;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Optimizer::StepFull(void)
{
	//Go past everything that is already in place.
	for(uint uSkip = 0; ; uSkip++)
	{
		if(this->uLeft == 0 && !this->NextItem())
		{
			return STEP_DONE;
		}
		while(this->pMap[this->uTarget] == SFSMAP_BAD)
		{
			this->uTarget++;
		}
		if(this->uBlock != this->uTarget)
		{
			break;
		}
		if(uSkip == MAX_SKIP)
		{
			return STEP_MORE;
		}
		this->uBlock = this->pMap[this->uBlock];
		this->uTarget++;
		this->uLeft--;
		this->uDoneWork++;
	}

	//The next blocks of the file go to the places from uTarget on, up to a bad block.
	uint uWindow = 1;
	const uint uMaxWindow = (this->uLeft < this->uMaxBlocks) ? this->uLeft : this->uMaxBlocks;
	while(uWindow < uMaxWindow && this->pMap[this->uTarget + uWindow] != SFSMAP_BAD)
	{
		uWindow++;
	}
	const uint uRun = this->CountRun(this->uBlock, uWindow);
	const uint uFree = this->CountFree(this->uTarget, uRun);
	if(uFree == uRun)
	{
		return this->MoveInPlace(uRun);
	}

	//Something is in the way. Move that first, also if a part fits: small pieces take as long as large ones.
	const uint uResult = this->MoveAway(this->uTarget + uFree);
	if(uResult != STEP_DONE)
	{
		return uResult;
	}
	//The disk is almost full: go on in small pieces.
	if(uFree > 0)
	{
		return this->MoveInPlace(uFree);
	}
	return this->Fail("The disk is full. Defrag needs at least one free block");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Optimizer::StepUnfragment(void)
{
	if(this->uLeft == 0)
	{
		//Those that are in one piece are left alone.
		do {
			if(!this->NextItem())
			{
				return STEP_DONE;
			}
		} while(!this->IsFragmented(this->uItem));

		if(this->uItem == 0)
		{
			//The first block of the root directory can not move. The others can only come after it.
			this->uTarget = this->uBlock + 1;
			this->uBlock = this->pMap[this->uBlock];
			this->uLeft--;
			this->uDoneWork++;
			this->uTarget = (this->CountFree(this->uTarget, this->uLeft) == this->uLeft) ? this->uTarget : 0;
		}
		else{
			this->uTarget = this->FindBestFit(this->uLeft);
		}
		if(this->uTarget == 0)
		{
			this->uDoneWork += this->uLeft;
			this->uLeft = 0;
			return STEP_MORE;
		}
	}
	return this->MoveInPlace(this->CountRun(this->uBlock, (this->uLeft < this->uMaxBlocks) ? this->uLeft : this->uMaxBlocks));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next blocks of the file go to uTarget, where it is free.
uint Optimizer::MoveInPlace(uint uCount)
{
	const uint uNext = this->pMap[this->uBlock + uCount - 1];
	const uint uResult = this->Move(this->uBlock, this->uTarget, uCount);
	if(uResult == STEP_MORE)
	{
		this->uBlock = uNext;
		this->uTarget += uCount;
		this->uLeft -= uCount;
		this->uDoneWork += uCount;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moves the blocks from uFrom on to somewhere else, to make the places after uTarget free. STEP_DONE if there is no space for that.
uint Optimizer::MoveAway(uint uFrom)
{
	const uint uRun = this->CountRun(uFrom, this->uMaxBlocks);
	uint uEnd = this->uTarget + this->uMaxBlocks;
	uEnd = (uEnd < uFrom + uRun) ? uFrom + uRun : uEnd;

	//Best after all files, because it does not get in the way there again.
	const uint uStart = (this->uSpaceStart > uEnd) ? this->uSpaceStart : uEnd;
	const uint uLook = (this->uSpace > uStart) ? this->uSpace : uStart;
	uint uTo = 0;
	uint uCount = 0;
	if(!this->FindSpace(uLook, this->uTotalBlocks, uRun, &uTo, &uCount) && !this->FindSpace(uStart, uLook, uRun, &uTo, &uCount))
	{
		this->FindSpace(uEnd, uStart, uRun, &uTo, &uCount);
	}
	if(uCount == 0 && uFrom == this->uTarget)
	{
		//Only the places after uTarget have free blocks. One is enough to get uTarget itself free.
		this->FindSpace(uFrom + uRun, (uEnd < this->uTotalBlocks) ? uEnd : this->uTotalBlocks, uRun, &uTo, &uCount);
	}
	if(uCount == 0)
	{
		return STEP_DONE;
	}

	const uint uResult = this->Move(uFrom, uTo, uCount);
	this->uSpace = (uTo >= this->uSpaceStart) ? uTo + uCount : this->uSpace;
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One move on the disk, and the same in memory.
uint Optimizer::Move(uint uFrom, uint uTo, uint uCount)
{
	const uint uOwner = this->pOwners[uFrom];
	const uint uBefore = this->pPrevious[uFrom];
	OPTIMIZERITEM *pItem = &this->pItems[uOwner - 1];

	SFSMOVE Change;
	Change.uChanges = this->uChanges;
	Change.uFrom = uFrom;
	Change.uTo = uTo;
	Change.uCount = uCount;
	Change.uPrevious = uBefore;
	Change.uEntryBlock = pItem->uEntryBlock;
	Change.uEntryIndex = pItem->uEntryIndex;
	if(!FileSystem::MoveBlocks(this->pChecker->Root(), &Change))
	{
		switch(FileSystem::LastError())
		{
			case SFSERROR_CHANGED:
				return STEP_CHANGED;
			case SFSERROR_IN_USE:
				return STEP_IN_USE;
			case SFSERROR_DISK_ERROR:
				return this->Fail("The disk can not be read or written. A surface scan of ScanDisk finds the bad blocks");
		}
		return this->Fail(FileSystem::LastErrorText());
	}
	this->uChanges = Change.uChanges;
	this->uMoved += uCount;
	memcpy(&this->Last, &Change, sizeof(Change));

	const uint uNext = this->pMap[uFrom + uCount - 1];
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		this->pMap[uTo + uIndex] = (uIndex + 1 < uCount) ? uTo + uIndex + 1 : uNext;
		this->pPrevious[uTo + uIndex] = uIndex ? uTo + uIndex - 1 : uBefore;
		this->pOwners[uTo + uIndex] = uOwner;
		this->pMap[uFrom + uIndex] = SFSMAP_FREE;
		this->pPrevious[uFrom + uIndex] = 0;
		this->pOwners[uFrom + uIndex] = 0;
	}
	if(uNext != SFSMAP_END)
	{
		this->pPrevious[uNext] = uTo + uCount - 1;
	}
	if(uBefore)
	{
		this->pMap[uBefore] = uTo;
	}
	else{
		pItem->uFirstBlock = uTo;
	}

	//The current file can be the one that was in the way.
	if(this->uBlock >= uFrom && this->uBlock < uFrom + uCount)
	{
		this->uBlock = uTo + (this->uBlock - uFrom);
	}
	//With a directory, the entries of what is in it have moved.
	for(uint uIndex = 1; this->pChecker->GetItem(uOwner - 1)->bDirectory && uIndex < this->uItems; uIndex++)
	{
		if(this->pItems[uIndex].uEntryBlock >= uFrom && this->pItems[uIndex].uEntryBlock < uFrom + uCount)
		{
			this->pItems[uIndex].uEntryBlock += uTo - uFrom;
		}
	}
	return STEP_MORE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Blocks of a file from uBlock on that are next to each other, 1 to uMaxCount.
uint Optimizer::CountRun(uint uBlock, uint uMaxCount)
{
	uint uCount = 1;
	while(uCount < uMaxCount && this->pMap[uBlock + uCount - 1] == uBlock + uCount)
	{
		uCount++;
	}
	return uCount;
}

//0 to uMaxCount.
uint Optimizer::CountFree(uint uBlock, uint uMaxCount)
{
	uint uCount = 0;
	while(uCount < uMaxCount && uBlock + uCount < this->uTotalBlocks && this->pMap[uBlock + uCount] == SFSMAP_FREE)
	{
		uCount++;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Looks for uNeeded free blocks next to each other. If there are not so many it returns false, with the most that there are if that is
//	more than *uBestCount.
bool Optimizer::FindSpace(uint uStart, uint uEnd, uint uNeeded, uint *uBest, uint *uBestCount)
{
	uint uCount = 0;
	for(uint uBlock = uStart; uBlock < uEnd; uBlock++)
	{
		uCount = (this->pMap[uBlock] == SFSMAP_FREE) ? uCount + 1 : 0;
		if(uCount > *uBestCount)
		{
			*uBest = uBlock + 1 - uCount;
			*uBestCount = uCount;
			if(uCount == uNeeded)
			{
				return true;
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The smallest free space that is large enough, so that the large ones stay for large files. 0 if there is none.
uint Optimizer::FindBestFit(uint uNeeded)
{
	uint uBest = 0;
	uint uBestCount = 0xFFFFFFFFu;
	uint uBlock = this->uRootBlock;
	while(uBlock < this->uTotalBlocks && uBestCount != uNeeded)
	{
		const uint uCount = this->CountFree(uBlock, this->uTotalBlocks);
		if(uCount >= uNeeded && uCount < uBestCount)
		{
			uBest = uBlock;
			uBestCount = uCount;
		}
		uBlock += uCount + 1;
	}
	return uBest;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Optimizer::Percent(void)
{
	return this->uTotalWork ? (uint)((ui64)this->uDoneWork * 100 / this->uTotalWork) : 100;
}

uint Optimizer::MovedBlocks(void)
{
	return this->uMoved;
}

const SFSMOVE *Optimizer::LastMove(void)
{
	return &this->Last;
}

const char *Optimizer::ErrorText(void)
{
	return this->sError;
}

uint Optimizer::BlockState(uint uBlock)
{
	return this->pMap[uBlock];
}

uint Optimizer::Finished(void)
{
	return (this->uMethod == METHOD_FULL) ? this->uTarget : this->uRootBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

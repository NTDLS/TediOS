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
	this->pRuns = NULL;
	this->uRuns = 0;
	this->uMaxRuns = 0;
	this->uStarts = 0;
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
	free(this->pRuns);
	free(this->pItems);
	free(this->pOrder);
	this->pRuns = NULL;
	this->uRuns = 0;
	this->uMaxRuns = 0;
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

	this->pMap = pChecker->Map();
	this->pItems = (OPTIMIZERITEM *)malloc((size_t)this->uItems * sizeof(OPTIMIZERITEM));
	this->pOrder = (uint *)malloc((size_t)this->uItems * sizeof(uint));
	if(!this->pItems || !this->pOrder)
	{
		this->Free();
		this->sError = "There is not enough memory";
		return false;
	}
	uint uUsed = 0;
	for(uint uIndex = 0; uIndex < this->uItems; uIndex++)
	{
		const CHECKITEM *pItem = pChecker->GetItem(uIndex);
		this->pItems[uIndex].uFirstBlock = pItem->uFirstBlock;
		this->pItems[uIndex].uBlocks = pItem->uBlocks;
		this->pItems[uIndex].uEntryBlock = pItem->uEntryBlock;
		this->pItems[uIndex].uEntryIndex = pItem->uEntryIndex;
		uUsed += pItem->uBlocks;
	}
	if(!this->FindRuns())
	{
		this->Free();
		this->sError = this->pMap->Failed() ? "The block map can not be read" : "There is not enough memory";
		return false;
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
	this->uSpaceStart = this->uRootBlock;
	while(uUsed > 0 && this->uSpaceStart < this->uTotalBlocks)
	{
		uUsed -= (this->pMap->Get(this->uSpaceStart++) != SFSMAP_BAD);
	}
	this->uSpace = this->uSpaceStart;

	this->uOrder = 0;
	this->uLeft = 0;
	this->uTarget = this->uRootBlock;
	this->uStarts++;
	return true;
}

bool Optimizer::IsStarted(void)
{
	return this->pOrder != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//By their place on the disk now: the order of their first runs. The root directory is the first one, because nothing can be before it.
void Optimizer::AddToOrder(bool bDirectories)
{
	for(uint uIndex = 0; uIndex < this->uRuns; uIndex++)
	{
		const OPTIMIZERRUN *pRun = &this->pRuns[uIndex];
		if(pRun->uPrevious == 0 && this->pChecker->GetItem(pRun->uItem)->bDirectory == bDirectories)
		{
			this->pOrder[this->uOrdered++] = pRun->uItem;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes the list of runs from the chains of all files and directories, which the checker found without problems.
bool Optimizer::FindRuns(void)
{
	this->uRuns = 0;
	for(uint uItem = 0; uItem < this->uItems; uItem++)
	{
		uint uBlock = this->pItems[uItem].uFirstBlock;
		uint uPrevious = 0;
		uint uLeft = this->pItems[uItem].uBlocks;
		while(uLeft > 0)
		{
			uint uCount = 1;
			uint uNext = this->pMap->Get(uBlock);
			while(uCount < uLeft && uNext == uBlock + uCount)
			{
				uNext = this->pMap->Get(uBlock + uCount++);
			}
			if(this->pMap->Failed() || !this->InsertRun(this->uRuns, uBlock, uCount, uItem, uPrevious))
			{
				return false;
			}
			uPrevious = uBlock + uCount - 1;
			uBlock = uNext;
			uLeft -= uCount;
		}
	}
	this->SortRuns();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Heapsort by uStart: in place, and never slow.
void Optimizer::SortRuns(void)
{
	OPTIMIZERRUN *pRuns = this->pRuns;
	struct Heap {
		static void Sink(OPTIMIZERRUN *pRuns, uint uNode, uint uCount)
		{
			while(true)
			{
				uint uLargest = uNode;
				const uint uLeft = uNode * 2 + 1;
				const uint uRight = uLeft + 1;
				uLargest = (uLeft < uCount && pRuns[uLeft].uStart > pRuns[uLargest].uStart) ? uLeft : uLargest;
				uLargest = (uRight < uCount && pRuns[uRight].uStart > pRuns[uLargest].uStart) ? uRight : uLargest;
				if(uLargest == uNode)
				{
					return;
				}
				const OPTIMIZERRUN Swap = pRuns[uNode];
				pRuns[uNode] = pRuns[uLargest];
				pRuns[uLargest] = Swap;
				uNode = uLargest;
			}
		}
	};
	for(uint uNode = this->uRuns / 2; uNode > 0; uNode--)
	{
		Heap::Sink(pRuns, uNode - 1, this->uRuns);
	}
	for(uint uEnd = this->uRuns; uEnd > 1; uEnd--)
	{
		const OPTIMIZERRUN Swap = pRuns[0];
		pRuns[0] = pRuns[uEnd - 1];
		pRuns[uEnd - 1] = Swap;
		Heap::Sink(pRuns, 0, uEnd - 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Optimizer::InsertRun(uint uIndex, uint uStart, uint uCount, uint uItem, uint uPrevious)
{
	if(this->uRuns == this->uMaxRuns)
	{
		const uint uMax = this->uMaxRuns ? this->uMaxRuns * 2 : 1024;
		OPTIMIZERRUN *pNew = (OPTIMIZERRUN *)realloc(this->pRuns, (size_t)uMax * sizeof(OPTIMIZERRUN));
		if(!pNew)
		{
			return false;
		}
		this->pRuns = pNew;
		this->uMaxRuns = uMax;
	}
	memmove(&this->pRuns[uIndex + 1], &this->pRuns[uIndex], (size_t)(this->uRuns - uIndex) * sizeof(OPTIMIZERRUN));
	OPTIMIZERRUN *pRun = &this->pRuns[uIndex];
	pRun->uStart = uStart;
	pRun->uCount = uCount;
	pRun->uItem = uItem;
	pRun->uPrevious = uPrevious;
	this->uRuns++;
	return true;
}

void Optimizer::DeleteRun(uint uIndex)
{
	this->uRuns--;
	memmove(&this->pRuns[uIndex], &this->pRuns[uIndex + 1], (size_t)(this->uRuns - uIndex) * sizeof(OPTIMIZERRUN));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first run that starts after uBlock, or uRuns.
uint Optimizer::FirstRunAfter(uint uBlock)
{
	uint uLow = 0;
	uint uHigh = this->uRuns;
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(this->pRuns[uMiddle].uStart <= uBlock)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return uLow;
}

//The run that has the block, or NO_RUN if it is not part of a file.
uint Optimizer::FindRun(uint uBlock)
{
	const uint uIndex = this->FirstRunAfter(uBlock);
	if(uIndex == 0 || uBlock - this->pRuns[uIndex - 1].uStart >= this->pRuns[uIndex - 1].uCount)
	{
		return NO_RUN;
	}
	return uIndex - 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes blocks that have moved away out of the runs. They follow each other in one file, but can be in more than one run. What is
//	left of a run after them gets the right uPrevious from AddBlocks().
bool Optimizer::TakeBlocks(uint uFrom, uint uCount)
{
	while(uCount > 0)
	{
		const uint uIndex = this->FindRun(uFrom);
		if(uIndex == NO_RUN)
		{
			return false;
		}
		OPTIMIZERRUN *pRun = &this->pRuns[uIndex];
		const uint uEnd = pRun->uStart + pRun->uCount;
		const uint uPart = (uEnd - uFrom < uCount) ? uEnd - uFrom : uCount;
		if(uFrom == pRun->uStart && uPart == pRun->uCount)
		{
			this->DeleteRun(uIndex);
		}
		else if(uFrom == pRun->uStart)
		{
			pRun->uStart += uPart;
			pRun->uCount -= uPart;
			pRun->uPrevious = pRun->uStart - 1;
		}
		else if(uFrom + uPart == uEnd)
		{
			pRun->uCount -= uPart;
		}
		else{
			pRun->uCount = uFrom - pRun->uStart;
			if(!this->InsertRun(uIndex + 1, uFrom + uPart, uEnd - uFrom - uPart, pRun->uItem, uFrom + uPart - 1))
			{
				return false;
			}
		}
		uFrom += uPart;
		uCount -= uPart;
	}
	return true;
}

//Adds blocks that have moved here. Joins them with the runs before and after them, when they follow each other in the file.
bool Optimizer::AddBlocks(uint uStart, uint uCount, uint uItem, uint uPrevious)
{
	uint uIndex = this->FirstRunAfter(uStart);
	if(uIndex > 0)
	{
		OPTIMIZERRUN *pBefore = &this->pRuns[uIndex - 1];
		if(pBefore->uItem == uItem && pBefore->uStart + pBefore->uCount == uStart && uPrevious == uStart - 1)
		{
			pBefore->uCount += uCount;
			uIndex--;
		}
		else if(!this->InsertRun(uIndex, uStart, uCount, uItem, uPrevious))
		{
			return false;
		}
	}
	else if(!this->InsertRun(uIndex, uStart, uCount, uItem, uPrevious))
	{
		return false;
	}

	OPTIMIZERRUN *pRun = &this->pRuns[uIndex];
	const uint uEnd = pRun->uStart + pRun->uCount;
	if(uIndex + 1 < this->uRuns)
	{
		const OPTIMIZERRUN *pAfter = &this->pRuns[uIndex + 1];
		if(pAfter->uItem == uItem && pAfter->uStart == uEnd && pAfter->uPrevious == uEnd - 1)
		{
			pRun->uCount += pAfter->uCount;
			this->DeleteRun(uIndex + 1);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Optimizer::IsFragmented(uint uItem)
{
	uint uCurrent = this->pItems[uItem].uFirstBlock;
	for(uint uCount = 1; uCount < this->pItems[uItem].uBlocks; uCount++)
	{
		uint uExpected = uCurrent + 1;
		while(uExpected < this->uTotalBlocks && this->pMap->Get(uExpected) == SFSMAP_BAD)
		{
			uExpected++;
		}
		uCurrent = this->pMap->Get(uCurrent);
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
	//The free blocks before the last one that is used.
	const uint uEnd = this->uRuns ? this->pRuns[this->uRuns - 1].uStart + this->pRuns[this->uRuns - 1].uCount : 0;
	for(uint uIndex = this->uRootBlock; uIndex < uEnd; uIndex++)
	{
		pOut->uGaps += (this->pMap->Get(uIndex) == SFSMAP_FREE);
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
		while(this->pMap->Get(this->uTarget) == SFSMAP_BAD)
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
		this->uBlock = this->pMap->Get(this->uBlock);
		this->uTarget++;
		this->uLeft--;
		this->uDoneWork++;
	}

	//The next blocks of the file go to the places from uTarget on, up to a bad block.
	uint uWindow = 1;
	const uint uMaxWindow = (this->uLeft < this->uMaxBlocks) ? this->uLeft : this->uMaxBlocks;
	while(uWindow < uMaxWindow && this->pMap->Get(this->uTarget + uWindow) != SFSMAP_BAD)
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
			this->uBlock = this->pMap->Get(this->uBlock);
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
	const uint uNext = this->pMap->Get(this->uBlock + uCount - 1);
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
	const uint uRun = this->FindRun(uFrom);
	if(uRun == NO_RUN)
	{
		return this->Fail("A block to move belongs to no file");
	}
	const uint uOwner = this->pRuns[uRun].uItem;
	const uint uBefore = (uFrom > this->pRuns[uRun].uStart) ? uFrom - 1 : this->pRuns[uRun].uPrevious;
	const uint uNext = this->pMap->Get(uFrom + uCount - 1); //Before the move: after it, the disk has SFSMAP_FREE there.
	OPTIMIZERITEM *pItem = &this->pItems[uOwner];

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

	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		this->pMap->Set(uTo + uIndex, (uIndex + 1 < uCount) ? uTo + uIndex + 1 : uNext);
		this->pMap->Set(uFrom + uIndex, SFSMAP_FREE);
	}
	if(uBefore)
	{
		this->pMap->Set(uBefore, uTo);
	}
	else{
		pItem->uFirstBlock = uTo;
	}

	//The run after the blocks starts at uNext, also when it was the rest of theirs.
	if(!this->TakeBlocks(uFrom, uCount))
	{
		return this->Fail("The blocks that moved were not in the list of files");
	}
	const uint uAfter = (uNext != SFSMAP_END) ? this->FindRun(uNext) : NO_RUN;
	if(uAfter != NO_RUN && this->pRuns[uAfter].uStart == uNext)
	{
		this->pRuns[uAfter].uPrevious = uTo + uCount - 1;
	}
	if(!this->AddBlocks(uTo, uCount, uOwner, uBefore))
	{
		return this->Fail("There is not enough memory");
	}

	//The current file can be the one that was in the way.
	if(this->uBlock >= uFrom && this->uBlock < uFrom + uCount)
	{
		this->uBlock = uTo + (this->uBlock - uFrom);
	}
	//With a directory, the entries of what is in it have moved.
	for(uint uIndex = 1; this->pChecker->GetItem(uOwner)->bDirectory && uIndex < this->uItems; uIndex++)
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
	while(uCount < uMaxCount && this->pMap->Get(uBlock + uCount - 1) == uBlock + uCount)
	{
		uCount++;
	}
	return uCount;
}

//0 to uMaxCount.
uint Optimizer::CountFree(uint uBlock, uint uMaxCount)
{
	uint uCount = 0;
	while(uCount < uMaxCount && uBlock + uCount < this->uTotalBlocks && this->pMap->Get(uBlock + uCount) == SFSMAP_FREE)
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
		uCount = (this->pMap->Get(uBlock) == SFSMAP_FREE) ? uCount + 1 : 0;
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
	return this->pMap->Get(uBlock);
}

uint Optimizer::Starts(void)
{
	return this->uStarts;
}

uint Optimizer::Finished(void)
{
	return (this->uMethod == METHOD_FULL) ? this->uTarget : this->uRootBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

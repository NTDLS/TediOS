////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REPAIRS_CPP_
#define _REPAIRS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of DiskChecker that repairs. Every change is made with SYS_SFS_REPAIR, which refuses it when the disk is no longer as it
        was during the check.
    A repair can uncover something else: the blocks that a file loses become lost blocks, for example. So after a round of repairs
        the disk is always checked again, until nothing is left. Data is never thrown away by guessing: what does not belong
        to a file any more ends up with the lost blocks, which can be saved.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"

#include "DiskChecker.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FOUND_DIRECTORY		"Found"		//Where lost blocks are saved.
#define FOUND_MAX_FILES		9999

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *DiskChecker::FixText(uint uProblem)
{
	const CHECKPROBLEM *pProblem = &this->Problems[uProblem];
	switch(pProblem->uKind)
	{
		case PROBLEM_SUPERBLOCK:
			return "ScanDisk can write the superblock again.";
		case PROBLEM_NOT_RESERVED:
			return "ScanDisk can mark them as reserved, so that no file gets them.";
		case PROBLEM_RESERVED:
			return "ScanDisk can make them free, so that files can use them.";
		case PROBLEM_NAME:
			return "ScanDisk can give it a valid name.";
		case PROBLEM_SAME_NAME:
			return "ScanDisk can give it another name.";
		case PROBLEM_ATTRIBUTES:
			return "ScanDisk can remove those attributes.";
		case PROBLEM_NO_BLOCKS:
			return "ScanDisk can make it an empty file. What was in it may be among the lost blocks.";
		case PROBLEM_SIZE:
			return "ScanDisk can set the size to that of its blocks. There may be other data at its end then.";
		case PROBLEM_CHAIN:
			if(pProblem->uPrevious == 0 && pProblem->uItem != 0)
			{
				return this->pItems[pProblem->uItem].bDirectory
					? "Nothing of this directory can be found. ScanDisk can remove it. What was in it may be among the lost blocks."
					: "Nothing of this file can be found. ScanDisk can make it an empty file.";
			}
			return "ScanDisk can end it after the last good block. The rest may be among the lost blocks.";
		case PROBLEM_CROSSED:
			if(this->pItems[pProblem->uItem].bDirectory && this->pItems[pProblem->uOther].bDirectory)
			{
				return "ScanDisk can take the blocks away from the second one, or remove it if it has no others.";
			}
			if(this->pItems[pProblem->uItem].bDirectory || this->pItems[pProblem->uOther].bDirectory)
			{
				return "ScanDisk can give the blocks to the directory, and end the file before them.";
			}
			return "ScanDisk can give the second file a copy of the blocks. One of the two files probably has the wrong contents.";
		case PROBLEM_BAD_BLOCK:
			return "ScanDisk can mark it as bad. If a file or directory has it, what can still be read moves to another block.";
		case PROBLEM_LOST:
			return "ScanDisk can save them as files in the directory " FOUND_DIRECTORY ", or make them free.";
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *DiskChecker::FixError(void)
{
	return this->sFixError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::Fix(uint uProblem, bool bSave)
{
	const CHECKPROBLEM *pProblem = &this->Problems[uProblem];
	const uint uItem = pProblem->uItem;
	INDEXENTRY Entry;
	this->sFixError = "";

	switch(pProblem->uKind)
	{
		case PROBLEM_SUPERBLOCK:
		{
			SYSSFSDISKINFO Info;
			if(!FileSystem::GetDisk(this->sRoot, &Info) || !FileSystem::Recover(Info.uChannel, Info.uDisk, true))
			{
				this->sFixError = FileSystem::LastErrorText();
				return FIX_FAILED;
			}
			return FIX_CHECK_AGAIN;
		}

		case PROBLEM_NOT_RESERVED:
			return this->FixRuns(&DiskChecker::IsNotReserved, 0, this->SB.uRootBlock, SFSMAP_RESERVED);
		case PROBLEM_RESERVED:
			return this->FixRuns(&DiskChecker::IsReserved, this->SB.uRootBlock + 1, this->SB.uTotalBlocks, SFSMAP_FREE);

		case PROBLEM_NAME:
		case PROBLEM_SAME_NAME:
			return this->FixName(uItem);

		case PROBLEM_ATTRIBUTES:
		case PROBLEM_NO_BLOCKS:
		case PROBLEM_SIZE:
			if(!this->ReadEntry(uItem, &Entry))
			{
				return FIX_FAILED;
			}
			if(pProblem->uKind == PROBLEM_ATTRIBUTES)
			{
				Entry.uAttributes &= FILEATTRIB_USED | FILEATTRIB_DIRECTORY | FILEATTRIB_READONLY;
			}
			else{
				Entry.uSize = (ui64)this->pItems[uItem].uBlocks * this->SB.uBlockSize; //0 without blocks.
			}
			return this->WriteEntry(uItem, &Entry);

		case PROBLEM_CHAIN:
			return this->CutChain(uItem, pProblem->uPrevious);
		case PROBLEM_CROSSED:
			return this->FixCrossed(pProblem);
		case PROBLEM_BAD_BLOCK:
			return this->FixBadBlock(pProblem->uBlock);

		case PROBLEM_LOST:
			if(bSave)
			{
				return this->SaveLost();
			}
			return this->FixRuns(&DiskChecker::IsLost, this->SB.uRootBlock + 1, this->SB.uTotalBlocks, SFSMAP_FREE);
	}

	this->sFixError = "This can not be repaired";
	return FIX_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Tools: one change each. They return FIX_DONE if it was made.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::Repair(SFSREPAIR *pRepair)
{
	pRepair->uChanges = this->uChanges;
	if(FileSystem::Repair(this->sRoot, pRepair))
	{
		this->uChanges = pRepair->uChanges;
		return FIX_DONE;
	}
	if(FileSystem::LastError() == SFSERROR_CHANGED)
	{
		return FIX_CHANGED;
	}
	this->uChanges = pRepair->uChanges; //A part can have been written.
	this->sFixError = (FileSystem::LastError() == SFSERROR_IN_USE)
		? "An application has a file on this disk open. Close it first" : FileSystem::LastErrorText();
	return FIX_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::FixLinks(uint uBlock, uint uCount, uint uValue)
{
	SFSREPAIR Change;
	memset(&Change, 0, sizeof(Change));
	Change.uAction = SFSREPAIR_LINKS;
	Change.uBlock = uBlock;
	Change.uCount = uCount;
	Change.uValue = uValue;

	const uint uResult = this->Repair(&Change);
	for(uint uIndex = 0; uResult == FIX_DONE && uIndex < uCount; uIndex++)
	{
		this->Blocks.Set(uBlock + uIndex, uValue);
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Changes all blocks that match. Neighbours go together: that is one write for up to 128 of them.
uint DiskChecker::FixRuns(bool (DiskChecker::*Matches)(uint), uint uFrom, uint uTo, uint uValue)
{
	uint uBlock = uFrom;
	while(uBlock < uTo)
	{
		uint uCount = 0;
		while(uBlock + uCount < uTo && (this->*Matches)(uBlock + uCount))
		{
			uCount++;
		}
		if(uCount)
		{
			const uint uResult = this->FixLinks(uBlock, uCount, uValue);
			if(uResult != FIX_DONE)
			{
				return uResult;
			}
		}
		uBlock += uCount + 1;
	}
	return FIX_DONE;
}

bool DiskChecker::IsNotReserved(uint uBlock)
{
	return this->Blocks.Get(uBlock) != SFSMAP_RESERVED;
}

bool DiskChecker::IsReserved(uint uBlock)
{
	return this->Blocks.Get(uBlock) == SFSMAP_RESERVED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//As it is on the disk now: an earlier repair can have changed it.
bool DiskChecker::ReadEntry(uint uItem, INDEXENTRY *pOut)
{
	const CHECKITEM *pItem = &this->pItems[uItem];
	if(!FileSystem::ReadBlocks(this->sRoot, pItem->uEntryBlock, 1, this->pBuffer))
	{
		this->sFixError = FileSystem::LastErrorText();
		return false;
	}
	memcpy(pOut, &((const INDEXENTRY *)this->pBuffer)[pItem->uEntryIndex], sizeof(INDEXENTRY));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::WriteEntry(uint uItem, const INDEXENTRY *pEntry)
{
	SFSREPAIR Change;
	memset(&Change, 0, sizeof(Change));
	Change.uAction = SFSREPAIR_ENTRY;
	Change.uBlock = this->pItems[uItem].uEntryBlock;
	Change.uIndex = this->pItems[uItem].uEntryIndex;
	memcpy(&Change.Entry, pEntry, sizeof(INDEXENTRY));
	return this->Repair(&Change);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A free block to copy to, or 0 if there is none.
uint DiskChecker::FindFreeBlock(void)
{
	const uint uFirst = this->SB.uRootBlock + 1;
	const uint uCount = this->SB.uTotalBlocks - uFirst;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		const uint uBlock = uFirst + (this->uNextFree + uIndex) % uCount;
		if(this->Blocks.Get(uBlock) == SFSMAP_FREE && !this->IsKnownBad(uBlock))
		{
			this->uNextFree = uBlock - uFirst + 1;
			return uBlock;
		}
	}
	this->sFixError = "The disk is full";
	return 0;
}

bool DiskChecker::IsKnownBad(uint uBlock)
{
	for(uint uIndex = 0; uIndex < this->uBad; uIndex++)
	{
		if(this->pBad[uIndex] == uBlock)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the block before uBlock in a chain, 0 if it is the first. False if the chain does not have it (any more).
bool DiskChecker::FindPrevious(uint uItem, uint uBlock, uint *uPrevious)
{
	*uPrevious = 0;
	uint uCurrent = this->pItems[uItem].uFirstBlock;
	for(uint uCount = 0; uCount < this->SB.uTotalBlocks; uCount++)
	{
		if(uCurrent == uBlock)
		{
			return true;
		}
		if(uCurrent < this->SB.uRootBlock || uCurrent >= this->SB.uTotalBlocks || !this->IsInUse(uCurrent))
		{
			return false;
		}
		*uPrevious = uCurrent;
		uCurrent = this->Blocks.Get(uCurrent);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes uBlock the one after uPrevious, or the first one if that is 0.
uint DiskChecker::LinkChain(uint uItem, uint uPrevious, uint uBlock)
{
	if(uPrevious)
	{
		return this->FixLinks(uPrevious, 1, uBlock);
	}

	INDEXENTRY Entry;
	if(!this->ReadEntry(uItem, &Entry))
	{
		return FIX_FAILED;
	}
	Entry.uFirstBlock = uBlock;
	this->pItems[uItem].uFirstBlock = uBlock;
	return this->WriteEntry(uItem, &Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Repairs
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Ends a chain after uLastBlock, or takes all blocks away if that is 0. A file gets smaller if it no longer fits.
uint DiskChecker::CutChain(uint uItem, uint uLastBlock)
{
	const CHECKITEM *pItem = &this->pItems[uItem];

	if(uItem == 0)
	{
		const uint uRootResult = this->FixLinks(uLastBlock ? uLastBlock : this->SB.uRootBlock, 1, SFSMAP_END);
		return (uRootResult == FIX_DONE) ? (uint)FIX_CHECK_AGAIN : uRootResult;
	}

	uint uBlocks = 0;
	if(uLastBlock)
	{
		uint uPrevious;
		if(!this->FindPrevious(uItem, uLastBlock, &uPrevious))
		{
			return FIX_CHECK_AGAIN; //Another repair has already changed this chain.
		}
		for(uint uBlock = pItem->uFirstBlock; uBlock != uLastBlock; uBlock = this->Blocks.Get(uBlock))
		{
			uBlocks++;
		}
		uBlocks++;
	}

	INDEXENTRY Entry;
	if(!this->ReadEntry(uItem, &Entry))
	{
		return FIX_FAILED;
	}
	if(uBlocks == 0 && pItem->bDirectory)
	{
		memset(&Entry, 0, sizeof(Entry)); //A directory always has a block, so it has to go.
	}
	else if(!pItem->bDirectory)
	{
		const ui64 uMaxSize = (ui64)uBlocks * this->SB.uBlockSize;
		Entry.uSize = (Entry.uSize > uMaxSize) ? uMaxSize : Entry.uSize;
		Entry.uFirstBlock = uBlocks ? Entry.uFirstBlock : 0;
	}

	uint uResult = this->WriteEntry(uItem, &Entry);
	if(uResult == FIX_DONE && uBlocks)
	{
		uResult = this->FixLinks(uLastBlock, 1, SFSMAP_END);
	}
	return (uResult == FIX_DONE && pItem->bDirectory) ? (uint)FIX_CHECK_AGAIN : uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::FixCrossed(const CHECKPROBLEM *pProblem)
{
	const bool bItemDirectory = this->pItems[pProblem->uItem].bDirectory;
	const bool bOtherDirectory = this->pItems[pProblem->uOther].bDirectory;

	if(!bItemDirectory && !bOtherDirectory)
	{
		return this->CopyChain(pProblem);
	}

	//A directory must never be shared: changing one would damage the other. A file has no use for the blocks of a directory.
	uint uResult;
	if(bItemDirectory && !bOtherDirectory)
	{
		uint uPrevious;
		uResult = this->FindPrevious(pProblem->uOther, pProblem->uBlock, &uPrevious)
			? this->CutChain(pProblem->uOther, uPrevious) : (uint)FIX_DONE;
	}
	else{
		uResult = this->CutChain(pProblem->uItem, pProblem->uPrevious);
	}
	return (uResult == FIX_DONE) ? (uint)FIX_CHECK_AGAIN : uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives a file its own copy of the blocks that it shares with another, as many as its size needs.
uint DiskChecker::CopyChain(const CHECKPROBLEM *pProblem)
{
	const uint uItem = pProblem->uItem;
	INDEXENTRY Entry;
	if(!this->ReadEntry(uItem, &Entry))
	{
		return FIX_FAILED;
	}
	const uint uNeeds = (uint)((Entry.uSize / this->SB.uBlockSize) + ((Entry.uSize % this->SB.uBlockSize) ? 1 : 0));

	//The copy is complete before the file gets it, so stopping halfway only leaves lost blocks.
	uint uFirstCopy = 0;
	uint uLastCopy = 0;
	uint uSource = pProblem->uBlock;
	uint uResult = FIX_DONE;
	for(uint uCount = this->pItems[uItem].uBlocks;
		uCount < uNeeds && this->IsFileBlock(uSource) && this->IsInUse(uSource); uCount++)
	{
		SFSREPAIR Change;
		memset(&Change, 0, sizeof(Change));
		Change.uAction = SFSREPAIR_COPY;
		Change.uBlock = uSource;
		Change.uValue = this->FindFreeBlock();
		if(!Change.uValue)
		{
			uResult = FIX_FAILED;
			break;
		}
		if((uResult = this->Repair(&Change)) != FIX_DONE || (uResult = this->FixLinks(Change.uValue, 1, SFSMAP_END)) != FIX_DONE)
		{
			break;
		}
		this->SetClaimed(Change.uValue);
		if(uLastCopy && (uResult = this->FixLinks(uLastCopy, 1, Change.uValue)) != FIX_DONE)
		{
			break;
		}
		uFirstCopy = uFirstCopy ? uFirstCopy : Change.uValue;
		uLastCopy = Change.uValue;
		uSource = this->Blocks.Get(uSource);
	}

	if(uResult == FIX_FAILED)
	{
		//Give back what was copied, for example when the disk is full.
		for(uint uBlock = uFirstCopy; uBlock && uBlock != SFSMAP_END; )
		{
			const uint uNext = this->Blocks.Get(uBlock);
			if(this->FixLinks(uBlock, 1, SFSMAP_FREE) != FIX_DONE)
			{
				break;
			}
			uBlock = uNext;
		}
		return FIX_FAILED;
	}
	if(uResult != FIX_DONE)
	{
		return uResult;
	}
	return uFirstCopy ? this->LinkChain(uItem, pProblem->uPrevious, uFirstCopy) : this->CutChain(uItem, pProblem->uPrevious);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Marks a block as bad. What a file or directory had in it moves to another block first.
uint DiskChecker::FixBadBlock(uint uBlock)
{
	if(!this->IsInUse(uBlock) || this->IsLost(uBlock))
	{
		return this->FixLinks(uBlock, 1, SFSMAP_BAD);
	}

	const uint uItem = this->FindOwner(uBlock);
	uint uPrevious;
	if(uItem == CHECK_NO_ITEM)
	{
		return FIX_CHECK_AGAIN;
	}
	if(!this->FindPrevious(uItem, uBlock, &uPrevious))
	{
		return FIX_CHECK_AGAIN;
	}
	if(uItem == 0 && uPrevious == 0)
	{
		this->sFixError = "The start of the root directory can not move";
		return FIX_FAILED;
	}

	SFSREPAIR Change;
	memset(&Change, 0, sizeof(Change));
	Change.uAction = SFSREPAIR_COPY;
	Change.uBlock = uBlock;
	Change.uValue = this->FindFreeBlock();
	if(!Change.uValue)
	{
		return FIX_FAILED;
	}

	uint uResult = this->Repair(&Change);
	if(uResult == FIX_DONE)
	{
		uResult = this->FixLinks(Change.uValue, 1, this->Blocks.Get(uBlock));
	}
	if(uResult == FIX_DONE)
	{
		this->SetClaimed(Change.uValue);
		uResult = this->LinkChain(uItem, uPrevious, Change.uValue);
	}
	if(uResult == FIX_DONE)
	{
		uResult = this->FixLinks(uBlock, 1, SFSMAP_BAD);
	}
	//What is in a directory has now moved too.
	return (uResult == FIX_DONE && this->pItems[uItem].bDirectory) ? (uint)FIX_CHECK_AGAIN : uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes the name valid, and different from the others in the directory: "File.txt" becomes "File~1.txt".
uint DiskChecker::FixName(uint uItem)
{
	INDEXENTRY Entry;
	if(!this->ReadEntry(uItem, &Entry))
	{
		return FIX_FAILED;
	}

	char sName[FILE_MAX_NAME];
	uint uLength = 0;
	while(uLength < FILE_MAX_NAME - 1 && Entry.sName[uLength])
	{
		const uchar cChar = Entry.sName[uLength];
		sName[uLength++] = (cChar < ' ' || cChar == '\\' || cChar == '/' || cChar == ':') ? '_' : cChar;
	}
	sName[uLength] = '\0';
	if(uLength == 0 || strcmp(sName, ".") == 0 || strcmp(sName, "..") == 0)
	{
		strcpy(sName, "NoName");
		uLength = strlen(sName);
	}

	const int iDot = LastIndexOf(sName, '.');
	const uint uBase = (iDot > 0 && uLength - iDot < 16) ? iDot : uLength;
	char sNew[FILE_MAX_NAME];
	strcpy(sNew, sName);
	for(uint uNumber = 1; ; uNumber++)
	{
		bool bTaken = false;
		for(uint uOther = 1; uOther < this->uItems && !bTaken; uOther++)
		{
			bTaken = (uOther != uItem && this->pItems[uOther].uParent == this->pItems[uItem].uParent
				&& strcmpi(this->pItems[uOther].sName, sNew) == 0);
		}
		if(!bTaken)
		{
			break;
		}

		char sEnd[32];
		snprintf(sEnd, sizeof(sEnd), "~%u%s", uNumber, sName + uBase);
		const uint uRoom = FILE_MAX_NAME - 1 - strlen(sEnd);
		const uint uKeep = (uBase > uRoom) ? uRoom : uBase;
		memcpy(sNew, sName, uKeep);
		strcpy(sNew + uKeep, sEnd);
	}

	memset(Entry.sName, 0, sizeof(Entry.sName));
	strcpy(Entry.sName, sNew);
	strcpy(this->pItems[uItem].sName, sNew); //For the next name that has to be different.
	return this->WriteEntry(uItem, &Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Lost blocks
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a file of each chain of lost blocks. Nobody else can use them meanwhile: they are not free.
uint DiskChecker::SaveLost(void)
{
	char sPath[32];
	SYSFILEINFO Info;
	snprintf(sPath, sizeof(sPath), "%s%s", this->sRoot, FOUND_DIRECTORY);
	if(!FileSystem::GetFileInfo(sPath, &Info) && !FileSystem::CreateDirectory(sPath))
	{
		this->sFixError = FileSystem::LastErrorText();
		return FIX_FAILED;
	}

	//First the chains with a start: a block that no other lost block links to. What is left then are circles.
	uint uNumber = 1;
	for(uint uRound = 0; uRound < 2; uRound++)
	{
		for(uint uBlock = this->SB.uRootBlock + 1; uBlock < this->SB.uTotalBlocks; uBlock++)
		{
			if(this->IsLost(uBlock) && (uRound == 1 || !this->IsLinked(uBlock)))
			{
				const uint uResult = this->SaveChain(uBlock, &uNumber);
				if(uResult != FIX_DONE)
				{
					return uResult;
				}
			}
		}
	}
	return FIX_CHECK_AGAIN;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::SaveChain(uint uFirstBlock, uint *uNumber)
{
	uint uCount = 0;
	uint uLast = uFirstBlock;
	for(uint uBlock = uFirstBlock; this->IsFileBlock(uBlock) && this->IsLost(uBlock); uBlock = this->Blocks.Get(uBlock))
	{
		this->SetClaimed(uBlock); //Saved: it is not lost any more.
		uLast = uBlock;
		uCount++;
	}

	char sPath[64];
	char sName[32];
	SYSFILEINFO Info;
	do {
		snprintf(sName, sizeof(sName), "File%u.chk", (*uNumber)++);
		snprintf(sPath, sizeof(sPath), "%s%s\\%s", this->sRoot, FOUND_DIRECTORY, sName);
		if(*uNumber > FOUND_MAX_FILES)
		{
			this->sFixError = "There are too many files in the directory " FOUND_DIRECTORY;
			return FIX_FAILED;
		}
	} while(FileSystem::GetFileInfo(sPath, &Info));

	{
		File Empty(sPath, FILE_WRITE | FILE_CREATE);
		if(!Empty.IsOpen())
		{
			this->sFixError = FileSystem::LastErrorText();
			return FIX_FAILED;
		}
	}

	//The kernel has made the entry of an empty file. Give it the blocks, after making sure that their chain ends.
	this->uChanges = FileSystem::GetChanges(this->sRoot);
	uint uResult = FIX_DONE;
	if(this->Blocks.Get(uLast) != SFSMAP_END)
	{
		uResult = this->FixLinks(uLast, 1, SFSMAP_END);
	}

	SFSREPAIR Change;
	memset(&Change, 0, sizeof(Change));
	if(uResult == FIX_DONE)
	{
		uResult = this->FindInDirectory(this->SB.uRootBlock, FOUND_DIRECTORY, &Change);
	}
	if(uResult == FIX_DONE)
	{
		uResult = this->FindInDirectory(Change.Entry.uFirstBlock, sName, &Change);
	}
	if(uResult != FIX_DONE)
	{
		return uResult;
	}
	Change.uAction = SFSREPAIR_ENTRY;
	Change.Entry.uFirstBlock = uFirstBlock;
	Change.Entry.uSize = (ui64)uCount * this->SB.uBlockSize;
	return this->Repair(&Change);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds an entry in a directory on the disk, as it is now: uBlock, uIndex and Entry of pOut.
uint DiskChecker::FindInDirectory(uint uDirectoryBlock, const char *sName, SFSREPAIR *pOut)
{
	const uint uEntriesPerBlock = this->SB.uBlockSize / sizeof(uint);
	uint uBlock = uDirectoryBlock;
	for(uint uCount = 0; this->IsFileBlock(uBlock) || uBlock == this->SB.uRootBlock; uCount++)
	{
		if(uCount > this->SB.uTotalBlocks || !FileSystem::ReadBlocks(this->sRoot, uBlock, 1, this->pBuffer))
		{
			break;
		}
		const INDEXENTRY *pEntries = (const INDEXENTRY *)this->pBuffer;
		for(uint uIndex = 0; uIndex < this->SB.uBlockSize / sizeof(INDEXENTRY); uIndex++)
		{
			if((pEntries[uIndex].uAttributes & FILEATTRIB_USED) && strcmpi(pEntries[uIndex].sName, sName) == 0)
			{
				pOut->uBlock = uBlock;
				pOut->uIndex = uIndex;
				memcpy(&pOut->Entry, &pEntries[uIndex], sizeof(INDEXENTRY));
				return FIX_DONE;
			}
		}

		//The directory can have grown since the check, so do not use the map in memory.
		if(!FileSystem::ReadBlocks(this->sRoot, this->SB.uStartingBlock + uBlock / uEntriesPerBlock, 1, this->pBuffer))
		{
			break;
		}
		uBlock = ((const uint *)this->pBuffer)[uBlock % uEntriesPerBlock];
	}
	this->sFixError = "The directory " FOUND_DIRECTORY " is damaged";
	return FIX_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

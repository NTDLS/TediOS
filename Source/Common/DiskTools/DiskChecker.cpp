////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISKCHECKER_CPP_
#define _DISKCHECKER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See "DiskChecker.h", and "Documentation/Kernel/SFS-Format.md" for what is on a disk.

    The map is read completely first. Then the directories are read, starting at the root directory, and each file and directory claims the
        blocks of its chain. A block that is claimed twice is cross-linked, and one that is in use but never claimed is lost.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"

#include "DiskChecker.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOST_LINKED		0xFFFFFFFFu	//In pOwners: a lost block that another lost block links to.
#define PATH_SIZE		512			//Longer paths are cut off in messages.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DiskChecker::DiskChecker(void)
{
	memset(this->sRoot, 0, sizeof(this->sRoot));
	this->sError = "";
	this->uRestarts = 0;
	this->uQuietWaits = 0;
	this->uWaits = 0;
	this->pMap = NULL;
	this->pOwners = NULL;
	this->pBuffer = NULL;
	this->pItems = NULL;
	this->uMaxItems = 0;
	this->uDescribed = 0;
	this->pBad = NULL;
	this->uBad = 0;
	this->bSurface = false;
	this->sFixError = "";
	this->Reset();
}

DiskChecker::~DiskChecker(void)
{
	this->Free();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskChecker::Free(void)
{
	this->Reset();
	free(this->pMap);
	free(this->pOwners);
	free(this->pBuffer);
	free(this->pItems);
	free(this->pBad);
	this->pMap = NULL;
	this->pOwners = NULL;
	this->pBuffer = NULL;
	this->pItems = NULL;
	this->uMaxItems = 0;
	this->pBad = NULL;
	this->uBad = 0;
	this->bSurface = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Forgets what was found, to start from the first area.
void DiskChecker::Reset(void)
{
	for(uint uIndex = 0; uIndex < this->uDescribed; uIndex++)
	{
		free(this->Problems[uIndex].sText);
	}
	this->uDescribed = 0;
	memset(this->uProblems, 0, sizeof(this->uProblems));
	memset(&this->Total, 0, sizeof(this->Total));

	this->uArea = CHECKAREA_SUPERBLOCK;
	this->uLastArea = CHECKAREA_COUNT;
	this->uPosition = 0;
	this->uDirectory = 0;
	this->uDirectoryBlock = 0;
	this->uDirectoryItems = 0;
	this->uClaimed = 0;
	this->uMapBlocks = 0;
	this->uItems = 0;
	this->uNextFree = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskChecker::Start(char cDrive)
{
	this->Free();
	this->uRestarts = 0;
	this->uQuietWaits = 0;
	this->uWaits = 0;
	this->sError = "";
	snprintf(this->sRoot, sizeof(this->sRoot), "%c:\\", ToUpper(cDrive));

	SYSSFSDISKINFO Info;
	if(!FileSystem::GetDisk(this->sRoot, &Info))
	{
		this->Fail("There is no TediOS disk with this letter");
		return false;
	}
	if(!(this->pBuffer = (byte *)malloc(CHECK_BUFFER_SIZE)))
	{
		this->Fail("There is not enough memory");
		return false;
	}
	this->uChanges = FileSystem::GetChanges(this->sRoot);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskChecker::CheckAgain(void)
{
	this->Reset();
	this->uRestarts = 0;
	this->uQuietWaits = 0;
	this->uWaits = 0;
	this->uChanges = FileSystem::GetChanges(this->sRoot);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::Step(void)
{
	if(this->uQuietWaits)
	{
		return this->WaitForQuiet();
	}

	uint uResult = CHECK_DONE;
	switch(this->uArea)
	{
		case CHECKAREA_SUPERBLOCK:	uResult = this->CheckSuperBlock(); break;
		case CHECKAREA_MAP:			uResult = this->CheckMap(); break;
		case CHECKAREA_DIRECTORIES:	uResult = this->CheckDirectories(); break;
		case CHECKAREA_LOST:		uResult = this->CheckLost(); break;
	}

	//Compared after reading: if nothing was written since the start, then everything that was read belongs together.
	const uint uNow = FileSystem::GetChanges(this->sRoot);
	if(uNow != this->uChanges)
	{
		if(++this->uRestarts > CHECK_MAX_RESTARTS)
		{
			return this->Fail("Another application keeps changing the disk");
		}
		this->Reset();
		this->uChanges = uNow;
		this->uQuietWaits = CHECK_QUIET_WAITS;
		return CHECK_RESTARTED;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Starting again at once would only fail again: an application that copies files writes many times a second.
uint DiskChecker::WaitForQuiet(void)
{
	if(++this->uWaits > CHECK_MAX_WAITS)
	{
		return this->Fail("Another application keeps changing the disk");
	}

	Sleep(CHECK_WAIT_TIME);
	const uint uNow = FileSystem::GetChanges(this->sRoot);
	if(uNow != this->uChanges)
	{
		this->uChanges = uNow;
		this->uQuietWaits = CHECK_QUIET_WAITS;
	}
	else{
		this->uQuietWaits--;
	}
	return CHECK_MORE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::Fail(const char *sText)
{
	this->sError = sText;
	return CHECK_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For damage in this area that makes it impossible to check the others.
uint DiskChecker::StopAtDamage(void)
{
	this->uLastArea = this->uArea;
	this->uArea = CHECKAREA_COUNT;
	return CHECK_DONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskChecker::AddProblem(uint uArea, uint uKind, uint uItem, uint uBlock, uint uPrevious, uint uOther, const char *sFormat, ...)
{
	this->uProblems[uArea]++;
	if(this->uDescribed == CHECK_MAX_PROBLEMS)
	{
		return;
	}

	//FormatText() gives the text in pieces, so collect them here.
	struct Collector {
		char sText[PATH_SIZE * 2 + 256];
		uint uLength;
		static void Add(const char *sPart, void *pContext)
		{
			Collector *pThis = (Collector *)pContext;
			while(*sPart && pThis->uLength < sizeof(pThis->sText) - 1)
			{
				pThis->sText[pThis->uLength++] = *sPart++;
			}
		}
	} Text;
	Text.uLength = 0;

	va_list args;
	va_start(args, sFormat);
	FormatText(Collector::Add, &Text, sFormat, args);
	va_end(args);
	Text.sText[Text.uLength] = '\0';

	char *sCopy = (char *)malloc(Text.uLength + 1);
	if(sCopy)
	{
		strcpy(sCopy, Text.sText);
		CHECKPROBLEM *pProblem = &this->Problems[this->uDescribed++];
		pProblem->uArea = uArea;
		pProblem->uKind = uKind;
		pProblem->uItem = uItem;
		pProblem->uBlock = uBlock;
		pProblem->uPrevious = uPrevious;
		pProblem->uOther = uOther;
		pProblem->sText = sCopy;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Can this block be part of a file, or of a directory other than the root directory?
bool DiskChecker::IsFileBlock(uint uBlock)
{
	return uBlock > this->SB.uRootBlock && uBlock < this->SB.uTotalBlocks;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The kernel has checked most of this when it found the disk, but it can have been damaged since then.
uint DiskChecker::CheckSuperBlock(void)
{
	if(!FileSystem::ReadBlocks(this->sRoot, 0, 1, this->pBuffer))
	{
		this->AddProblem(CHECKAREA_SUPERBLOCK, PROBLEM_SUPERBLOCK, 0, 0, 0, 0, "The superblock can not be read. Nothing else can be checked.");
		return this->StopAtDamage();
	}
	memcpy(&this->SB, this->pBuffer, sizeof(this->SB));

	const SUPERBLOCK *pSB = &this->SB;
	const uint uEntriesPerBlock = pSB->uBlockSize / sizeof(uint);
	const char *sDamage = NULL;

	if(pSB->uMagicNumber != SFS_MAGICNUMBER || strncmp(pSB->sSignature, SFS_SIGNATURE, sizeof(pSB->sSignature)) != 0)
	{
		sDamage = "its signature is wrong";
	}
	else if(pSB->uVersion != SFS_CURRENTVERSION)
	{
		sDamage = "its version is wrong";
	}
	else if(pSB->uChecksum != SuperBlockChecksum(pSB))
	{
		sDamage = "its checksum is wrong";
	}
	else if(pSB->uBlockSize < 512 || pSB->uBlockSize > SFS_MAX_BLOCK_SIZE
		|| (pSB->uBlockSize & (pSB->uBlockSize - 1)) != 0 || pSB->uSectorsPerBlock != pSB->uBlockSize / 512)
	{
		sDamage = "its block size is wrong";
	}
	else if(pSB->uStartingBlock < 1 || pSB->uStartingBlock >= pSB->uTotalBlocks || pSB->uMapBlocks >= pSB->uTotalBlocks
		|| pSB->uTotalBlocks > 0xFFFFFFFFu / pSB->uSectorsPerBlock
		|| pSB->uMapBlocks < (pSB->uTotalBlocks + uEntriesPerBlock - 1) / uEntriesPerBlock
		|| pSB->uRootBlock != pSB->uStartingBlock + pSB->uMapBlocks || pSB->uRootBlock >= pSB->uTotalBlocks)
	{
		sDamage = "the places of the block map and the root directory are wrong";
	}

	if(sDamage)
	{
		this->AddProblem(CHECKAREA_SUPERBLOCK, PROBLEM_SUPERBLOCK, 0, 0, 0, 0, "The superblock is damaged: %s. Nothing else can be checked.", sDamage);
		return this->StopAtDamage();
	}
	if(pSB->uBootSignature != 0 && pSB->uBootSignature != SFS_BOOT_SIGNATURE)
	{
		this->AddProblem(CHECKAREA_SUPERBLOCK, PROBLEM_SUPERBLOCK, 0, 0, 0, 0,
			"The boot signature in the superblock is wrong, so the PC can not start from this disk.");
	}

	this->uMapBlocks = (pSB->uTotalBlocks + uEntriesPerBlock - 1) / uEntriesPerBlock;
	this->Total.uBlockSize = pSB->uBlockSize;
	this->Total.uTotalBlocks = pSB->uTotalBlocks;

	free(this->pMap);
	free(this->pOwners);
	this->pMap = (uint *)malloc((size_t)this->uMapBlocks * pSB->uBlockSize);
	this->pOwners = (uint *)calloc(pSB->uTotalBlocks, sizeof(uint));
	if(!this->pMap || !this->pOwners)
	{
		return this->Fail("There is not enough memory");
	}

	this->uArea = CHECKAREA_MAP;
	this->uPosition = 0;
	return CHECK_MORE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads one piece of the map. After the last one, looks at the values.
uint DiskChecker::CheckMap(void)
{
	if(this->uPosition < this->uMapBlocks)
	{
		uint uCount = CHECK_BUFFER_SIZE / this->SB.uBlockSize;
		uCount = (uCount > SFS_MAX_READ_BLOCKS) ? SFS_MAX_READ_BLOCKS : uCount;
		uCount = (uCount > this->uMapBlocks - this->uPosition) ? this->uMapBlocks - this->uPosition : uCount;
		if(!FileSystem::ReadBlocks(this->sRoot, this->SB.uStartingBlock + this->uPosition, uCount,
			(byte *)this->pMap + (size_t)this->uPosition * this->SB.uBlockSize))
		{
			this->AddProblem(CHECKAREA_MAP, PROBLEM_NOT_FIXABLE, 0, 0, 0, 0,
				"The block map can not be read, near block %u. Nothing else can be checked.",
				this->SB.uStartingBlock + this->uPosition);
			return this->StopAtDamage();
		}
		this->uPosition += uCount;
		return CHECK_MORE;
	}

	uint uNotReserved = 0;	//Blocks of the boot area and the map itself that a file could get.
	uint uReserved = 0;		//Other blocks that no file can get.
	for(uint uBlock = 0; uBlock < this->SB.uTotalBlocks; uBlock++)
	{
		const uint uValue = this->pMap[uBlock];
		if(uBlock < this->SB.uRootBlock)
		{
			uNotReserved += (uValue != SFSMAP_RESERVED);
		}
		else if(uValue == SFSMAP_FREE)
		{
			this->Total.uFreeBlocks++;
		}
		else if(uValue == SFSMAP_BAD)
		{
			this->Total.uBadBlocks++;
		}
		else if(uValue == SFSMAP_RESERVED)
		{
			uReserved += (uBlock > this->SB.uRootBlock); //The root directory is checked with the other directories.
		}
		else{
			this->Total.uUsedBlocks++; //A wrong link is found with the file that has it, or with the lost blocks.
		}
	}

	if(uNotReserved)
	{
		this->AddProblem(CHECKAREA_MAP, PROBLEM_NOT_RESERVED, 0, 0, 0, 0,
			"%u block(s) of the boot area and the block map are not marked as reserved.", uNotReserved);
	}
	if(uReserved)
	{
		this->AddProblem(CHECKAREA_MAP, PROBLEM_RESERVED, 0, 0, 0, 0,
			"%u block(s) are marked as reserved, but they are for files.", uReserved);
	}
	this->uArea = CHECKAREA_DIRECTORIES;
	if(!this->AddItem(0, "", true, this->SB.uRootBlock))
	{
		return this->Fail("There is not enough memory");
	}
	this->ClaimBlocks(0);
	this->uDirectoryItems = this->uItems;
	this->uPosition = this->SB.uRootBlock;
	return CHECK_MORE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads one block of a directory. The items are also the list of the directories that still have to be read.
uint DiskChecker::CheckDirectories(void)
{
	if(this->uDirectoryBlock >= this->pItems[this->uDirectory].uBlocks)
	{
		do {
			if(++this->uDirectory >= this->uItems)
			{
				this->uArea = CHECKAREA_LOST;
				return CHECK_MORE;
			}
		} while(!this->pItems[this->uDirectory].bDirectory);

		this->uDirectoryBlock = 0;
		this->uDirectoryItems = this->uItems;
		this->uPosition = this->pItems[this->uDirectory].uFirstBlock;
		return CHECK_MORE;
	}

	if(FileSystem::ReadBlocks(this->sRoot, this->uPosition, 1, this->pBuffer))
	{
		const INDEXENTRY *pEntries = (const INDEXENTRY *)this->pBuffer;
		for(uint uIndex = 0; uIndex < this->SB.uBlockSize / sizeof(INDEXENTRY); uIndex++)
		{
			if(pEntries[uIndex].uAttributes & FILEATTRIB_USED)
			{
				this->CheckEntry(&pEntries[uIndex], this->uPosition, uIndex);
				if(this->sError[0])
				{
					return CHECK_FAILED;
				}
			}
		}
	}
	else{
		char sPath[PATH_SIZE];
		this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_BAD_BLOCK, this->uDirectory, this->uPosition, 0, 0,
			"%s: block %u of this directory can not be read.",
			this->GetPath(this->uDirectory, sPath, sizeof(sPath)), this->uPosition);
	}

	this->uPosition = this->pMap[this->uPosition]; //Only used if the directory has another block.
	this->uDirectoryBlock++;
	return CHECK_MORE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An entry of the directory that is being read.
void DiskChecker::CheckEntry(const INDEXENTRY *pEntry, uint uBlock, uint uIndex)
{
	//Display a damaged name without the characters that would disturb the screen or look like part of the path.
	char sName[FILE_MAX_NAME];
	bool bValid = (pEntry->sName[0] != '\0');
	uint uLength = 0;
	while(uLength < FILE_MAX_NAME && pEntry->sName[uLength])
	{
		const uchar cChar = pEntry->sName[uLength];
		const bool bGood = (cChar >= ' ' && cChar != '\\' && cChar != '/' && cChar != ':');
		if(uLength < FILE_MAX_NAME - 1)
		{
			sName[uLength] = bGood ? cChar : '?';
		}
		bValid = bValid && bGood;
		uLength++;
	}
	bValid = bValid && uLength < FILE_MAX_NAME; //It must end with a null.
	sName[(uLength < FILE_MAX_NAME) ? uLength : FILE_MAX_NAME - 1] = '\0';
	bValid = bValid && strcmp(sName, ".") != 0 && strcmp(sName, "..") != 0;

	const bool bDirectory = (pEntry->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	if(!this->AddItem(this->uDirectory, sName, bDirectory, pEntry->uFirstBlock))
	{
		this->Fail("There is not enough memory");
		return;
	}
	const uint uItem = this->uItems - 1;
	this->pItems[uItem].uEntryBlock = uBlock;
	this->pItems[uItem].uEntryIndex = uIndex;
	if(bDirectory)
	{
		this->Total.uDirectories++;
	}
	else{
		this->Total.uFiles++;
	}

	char sBuffer[PATH_SIZE];
	const char *sPath = this->GetPath(uItem, sBuffer, sizeof(sBuffer));

	if(!bValid)
	{
		this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_NAME, uItem, 0, 0, 0, "%s: the name is not valid.", sPath);
	}
	if(pEntry->uAttributes & ~(FILEATTRIB_USED | FILEATTRIB_DIRECTORY | FILEATTRIB_READONLY))
	{
		this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_ATTRIBUTES, uItem, 0, 0, 0, "%s: it has attributes that do not exist.", sPath);
	}
	for(uint uOther = this->uDirectoryItems; uOther < uItem; uOther++)
	{
		if(this->pItems[uOther].uNameHash == this->pItems[uItem].uNameHash && strcmpi(this->pItems[uOther].sName, sName) == 0)
		{
			this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_SAME_NAME, uItem, 0, 0, 0, "%s: the directory has this name twice.", sPath);
			break;
		}
	}

	if(!bDirectory && pEntry->uFirstBlock == 0)
	{
		if(pEntry->uSize != 0)
		{
			this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_NO_BLOCKS, uItem, 0, 0, 0, "%s: the size is %u bytes, but it has no blocks.", sPath, pEntry->uSize);
		}
		return;
	}
	if(!this->ClaimBlocks(uItem) || bDirectory)
	{
		return; //With a damaged chain, the size is wrong for that reason.
	}

	const uint uNeeded = (pEntry->uSize / this->SB.uBlockSize) + ((pEntry->uSize % this->SB.uBlockSize) ? 1 : 0);
	const uint uBlocks = this->pItems[uItem].uBlocks;
	if(uBlocks != uNeeded)
	{
		this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_SIZE, uItem, 0, 0, 0, "%s: the size is %u bytes, which needs %u block(s), but it has %u.",
			sPath, pEntry->uSize, uNeeded, uBlocks);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskChecker::AddItem(uint uParent, const char *sName, bool bDirectory, uint uFirstBlock)
{
	if(this->uItems == this->uMaxItems)
	{
		const uint uMax = this->uMaxItems ? this->uMaxItems * 2 : 256;
		CHECKITEM *pNew = (CHECKITEM *)realloc(this->pItems, (size_t)uMax * sizeof(CHECKITEM));
		if(!pNew)
		{
			return false;
		}
		this->pItems = pNew;
		this->uMaxItems = uMax;
	}

	CHECKITEM *pItem = &this->pItems[this->uItems++];
	pItem->uParent = uParent;
	pItem->uFirstBlock = uFirstBlock;
	pItem->uBlocks = 0;
	pItem->bDirectory = bDirectory;
	strcpy(pItem->sName, sName);
	pItem->uNameHash = 5381;
	for(uint uPos = 0; sName[uPos]; uPos++)
	{
		pItem->uNameHash = pItem->uNameHash * 33 + (uchar)ToUpper(sName[uPos]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Follows the chain of a file or directory, up to its end or the first problem. False if there is one.
bool DiskChecker::ClaimBlocks(uint uItem)
{
	CHECKITEM *pItem = &this->pItems[uItem];
	uint uBlock = pItem->uFirstBlock;
	char sPath[PATH_SIZE];
	char sOther[PATH_SIZE];
	uint uPrevious = 0;

	while(true)
	{
		if(!this->IsFileBlock(uBlock) && !(uItem == 0 && pItem->uBlocks == 0))
		{
			this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_CHAIN, uItem, uBlock, uPrevious, 0,
				"%s: after %u block(s) its chain goes to block %u, which can not be part of a file.",
				this->GetPath(uItem, sPath, sizeof(sPath)), pItem->uBlocks, uBlock);
			return false;
		}

		const uint uOwner = this->pOwners[uBlock];
		const uint uNext = this->pMap[uBlock];
		if(uOwner == uItem + 1)
		{
			this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_CHAIN, uItem, uBlock, uPrevious, 0,
				"%s: its chain has no end, after %u block(s) it goes back to block %u.",
				this->GetPath(uItem, sPath, sizeof(sPath)), pItem->uBlocks, uBlock);
			return false;
		}
		if(uOwner)
		{
			this->AddProblem(CHECKAREA_LOST, PROBLEM_CROSSED, uItem, uBlock, uPrevious, uOwner - 1,
				"%s and %s are cross-linked at block %u.",
				this->GetPath(uOwner - 1, sOther, sizeof(sOther)), this->GetPath(uItem, sPath, sizeof(sPath)), uBlock);
			return false;
		}
		if(uNext == SFSMAP_FREE || uNext == SFSMAP_BAD || uNext == SFSMAP_RESERVED)
		{
			this->AddProblem(CHECKAREA_DIRECTORIES, PROBLEM_CHAIN, uItem, uBlock, uPrevious, 0,
				"%s: after %u block(s) its chain goes to block %u, which is marked as %s.",
				this->GetPath(uItem, sPath, sizeof(sPath)), pItem->uBlocks, uBlock,
				(uNext == SFSMAP_FREE) ? "free" : (uNext == SFSMAP_BAD) ? "bad" : "reserved");
			return false;
		}

		this->pOwners[uBlock] = uItem + 1;
		pItem->uBlocks++;
		this->uClaimed++;
		if(uNext == SFSMAP_END)
		{
			return true;
		}
		uPrevious = uBlock;
		uBlock = uNext;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The path of an item, like "C:\Folder\File.txt". The start of one that does not fit is left out.
const char *DiskChecker::GetPath(uint uItem, char *sOut, uint uMaxSize)
{
	uint uStart = uMaxSize - 1;
	sOut[uStart] = '\0';
	while(uItem != 0)
	{
		const CHECKITEM *pItem = &this->pItems[uItem];
		const uint uLength = strlen(pItem->sName);
		if(uLength + 1 + 3 > uStart) //And room for "C:" or "...".
		{
			uStart -= 3;
			memcpy(sOut + uStart, "...", 3);
			return sOut + uStart;
		}
		uStart -= uLength;
		memcpy(sOut + uStart, pItem->sName, uLength);
		sOut[--uStart] = '\\';
		uItem = pItem->uParent;
	}

	if(sOut[uStart] == '\0')
	{
		sOut[--uStart] = '\\'; //The root directory itself.
	}
	sOut[--uStart] = ':';
	sOut[--uStart] = this->sRoot[0];
	return sOut + uStart;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Counts the blocks that are in use but that nothing has claimed.
uint DiskChecker::CheckLost(void)
{
	for(uint uBlock = this->SB.uRootBlock; uBlock < this->SB.uTotalBlocks; uBlock++)
	{
		const uint uValue = this->pMap[uBlock];
		if(this->IsLost(uBlock))
		{
			this->Total.uLostBlocks++;
			if(this->IsFileBlock(uValue) && this->pOwners[uValue] == 0)
			{
				this->pOwners[uValue] = LOST_LINKED;
			}
		}
	}

	if(this->Total.uLostBlocks)
	{
		//A chain starts with a lost block that no other links to.
		uint uChains = 0;
		for(uint uBlock = this->SB.uRootBlock; uBlock < this->SB.uTotalBlocks; uBlock++)
		{
			uChains += (this->IsInUse(uBlock) && this->pOwners[uBlock] == 0);
		}

		char sSize[32];
		FriendlySize(this->Total.uLostBlocks * this->SB.uBlockSize, sSize, sizeof(sSize), 1);
		this->AddProblem(CHECKAREA_LOST, PROBLEM_LOST, 0, 0, 0, 0,
			"%u lost block(s) in %u chain(s) (%s): they are in use, but no file or directory has them.",
			this->Total.uLostBlocks, uChains ? uChains : 1, sSize);
	}

	this->CheckBadBlocks();
	this->uArea = CHECKAREA_COUNT;
	return CHECK_DONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is the block part of something, also when that is lost?
bool DiskChecker::IsInUse(uint uBlock)
{
	const uint uValue = this->pMap[uBlock];
	return uValue != SFSMAP_FREE && uValue != SFSMAP_BAD && uValue != SFSMAP_RESERVED;
}

bool DiskChecker::IsLost(uint uBlock)
{
	return this->IsInUse(uBlock) && (this->pOwners[uBlock] == 0 || this->pOwners[uBlock] == LOST_LINKED);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the surface scan has found, with the files that have those blocks now.
void DiskChecker::CheckBadBlocks(void)
{
	for(uint uIndex = 0; uIndex < this->uBad; uIndex++)
	{
		const uint uBlock = this->pBad[uIndex];
		if(uBlock <= this->SB.uRootBlock)
		{
			this->AddProblem(CHECKAREA_SURFACE, PROBLEM_NOT_FIXABLE, 0, uBlock, 0, 0,
				"Block %u can not be read. It is part of the %s, which can not move. Save your files on another disk.", uBlock,
				(uBlock == this->SB.uRootBlock) ? "root directory" : "boot area or the block map");
		}
		else if(this->pMap[uBlock] == SFSMAP_BAD)
		{
			continue; //Nothing uses it.
		}
		else if(this->IsInUse(uBlock) && !this->IsLost(uBlock))
		{
			char sPath[PATH_SIZE];
			const uint uItem = this->pOwners[uBlock] - 1;
			this->AddProblem(CHECKAREA_SURFACE, PROBLEM_BAD_BLOCK, uItem, uBlock, 0, 0, "Block %u can not be read. It is part of %s.",
				uBlock, this->GetPath(uItem, sPath, sizeof(sPath)));
		}
		else{
			this->AddProblem(CHECKAREA_SURFACE, PROBLEM_BAD_BLOCK, 0, uBlock, 0, 0, "Block %u can not be read. No file has it.", uBlock);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskChecker::SetBadBlocks(const uint *pBlocks, uint uCount)
{
	uint *pCopy = (uint *)malloc((uCount + 1) * sizeof(uint));
	if(!pCopy)
	{
		return false;
	}
	memcpy(pCopy, pBlocks, uCount * sizeof(uint));
	free(this->pBad);
	this->pBad = pCopy;
	this->uBad = uCount;
	this->bSurface = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *DiskChecker::Root(void)
{
	return this->sRoot;
}

uint DiskChecker::BlockState(uint uBlock)
{
	return this->pMap[uBlock];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::ItemCount(void)
{
	return this->uItems;
}

const CHECKITEM *DiskChecker::GetItem(uint uItem)
{
	return &this->pItems[uItem];
}

uint DiskChecker::BlockOwner(uint uBlock)
{
	return this->pOwners[uBlock];
}

uint DiskChecker::RootBlock(void)
{
	return this->SB.uRootBlock;
}

uint DiskChecker::Changes(void)
{
	return this->uChanges;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::Area(void)
{
	return this->uArea;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskChecker::IsChecked(uint uArea)
{
	if(uArea == CHECKAREA_SURFACE)
	{
		return this->bSurface && this->uArea == CHECKAREA_COUNT && this->uLastArea == CHECKAREA_COUNT;
	}
	return uArea < this->uArea && uArea <= this->uLastArea;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reading the map is the first part. The directories are done when all blocks that are in use have been claimed.
uint DiskChecker::Percent(void)
{
	switch(this->uArea)
	{
		case CHECKAREA_SUPERBLOCK:
			return 0;
		case CHECKAREA_MAP:
			return (uint)((ui64)this->uPosition * 30 / this->uMapBlocks);
		case CHECKAREA_DIRECTORIES:
			return 30 + (this->Total.uUsedBlocks ? (uint)((ui64)this->uClaimed * 65 / this->Total.uUsedBlocks) : 0);
		case CHECKAREA_LOST:
			return 95;
	}
	return 100;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char DiskChecker::Drive(void)
{
	return this->sRoot[0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *DiskChecker::ErrorText(void)
{
	return this->sError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const CHECKTOTALS *DiskChecker::Totals(void)
{
	return &this->Total;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::ProblemCount(void)
{
	uint uCount = 0;
	for(uint uArea = 0; uArea < CHECKAREA_COUNT; uArea++)
	{
		uCount += this->uProblems[uArea];
	}
	return uCount;
}

uint DiskChecker::ProblemCount(uint uArea)
{
	return this->uProblems[uArea];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskChecker::DescribedProblems(void)
{
	return this->uDescribed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const CHECKPROBLEM *DiskChecker::GetProblem(uint uIndex)
{
	return &this->Problems[uIndex];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

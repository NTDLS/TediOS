////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLOCKMAP_CPP_
#define _BLOCKMAP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See "BlockMap.h". A piece is as many blocks of the map as one SYS_SFS_READBLOCKS reads, at most BLOCKMAP_PIECE bytes. The memory
        of a slot is only taken when a piece needs it, so a small disk does not take BLOCKMAP_MEMORY.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"

#include "BlockMap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BlockMap::BlockMap(void)
{
	memset(this->sRoot, 0, sizeof(this->sRoot));
	this->pSlotOf = NULL;
	this->pSlots = NULL;
	this->uSlots = 0;
	this->uMaxSlots = 0;
	this->uPieces = 0;
	this->uShift = 0;
	this->uMask = 0;
	this->uClock = 0;
	this->bFailed = false;
	this->uFailedBlock = 0;
}

BlockMap::~BlockMap(void)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BlockMap::Open(const char *sRoot, const SUPERBLOCK *pSB)
{
	this->Close();
	strncpy(this->sRoot, sRoot, sizeof(this->sRoot) - 1);
	this->uStartingBlock = pSB->uStartingBlock;
	this->uTotalBlocks = pSB->uTotalBlocks;
	this->uBlockSize = pSB->uBlockSize;
	const uint uEntriesPerBlock = pSB->uBlockSize / sizeof(uint);
	this->uMapBlocks = (pSB->uTotalBlocks + uEntriesPerBlock - 1) / uEntriesPerBlock;

	//Block sizes are powers of 2, so the entries of a piece are too.
	this->uPieceBlocks = BLOCKMAP_PIECE / pSB->uBlockSize;
	this->uPieceBlocks = (this->uPieceBlocks > SFS_MAX_READ_BLOCKS) ? SFS_MAX_READ_BLOCKS : this->uPieceBlocks;
	const uint uEntries = this->uPieceBlocks * uEntriesPerBlock;
	this->uShift = 0;
	while((1u << this->uShift) < uEntries)
	{
		this->uShift++;
	}
	this->uMask = uEntries - 1;
	this->uPieces = (uint)(((ui64)pSB->uTotalBlocks + uEntries - 1) / uEntries);

	const uint uPieceBytes = uEntries * sizeof(uint);
	this->uMaxSlots = BLOCKMAP_MEMORY / uPieceBytes;
	this->uMaxSlots = (this->uMaxSlots > this->uPieces) ? this->uPieces : this->uMaxSlots;
	this->pSlotOf = (uint *)malloc((size_t)this->uPieces * sizeof(uint));
	this->pSlots = (MAPSLOT *)calloc(this->uMaxSlots, sizeof(MAPSLOT));
	if(!this->pSlotOf || !this->pSlots)
	{
		this->Close();
		return false;
	}
	memset(this->pSlotOf, 0xFF, (size_t)this->uPieces * sizeof(uint));

	//At least one slot, or nothing could be read.
	if(!(this->pSlots[0].pEntries = (uint *)malloc(uPieceBytes)))
	{
		this->Close();
		return false;
	}
	this->pSlots[0].uPiece = BLOCKMAP_NO_SLOT;
	this->uSlots = 1;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BlockMap::Close(void)
{
	for(uint uSlot = 0; uSlot < this->uSlots; uSlot++)
	{
		free(this->pSlots[uSlot].pEntries);
	}
	free(this->pSlots);
	free(this->pSlotOf);
	this->pSlots = NULL;
	this->pSlotOf = NULL;
	this->uSlots = 0;
	this->uMaxSlots = 0;
	this->uPieces = 0;
	this->bFailed = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Keeps the memory, for the next check.
void BlockMap::Forget(void)
{
	if(this->pSlotOf)
	{
		memset(this->pSlotOf, 0xFF, (size_t)this->uPieces * sizeof(uint));
	}
	for(uint uSlot = 0; uSlot < this->uSlots; uSlot++)
	{
		this->pSlots[uSlot].uPiece = BLOCKMAP_NO_SLOT;
		this->pSlots[uSlot].uUsed = 0;
	}
	this->uClock = 0;
	this->bFailed = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BlockMap::Set(uint uBlock, uint uValue)
{
	const uint uSlot = this->pSlotOf[uBlock >> this->uShift];
	if(uSlot != BLOCKMAP_NO_SLOT)
	{
		this->pSlots[uSlot].pEntries[uBlock & this->uMask] = uValue;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Get() for a piece that is not in memory.
uint BlockMap::Load(uint uBlock)
{
	if(!this->ReadPiece(uBlock >> this->uShift))
	{
		return SFSMAP_RESERVED;
	}
	return this->Get(uBlock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A slot for another piece: a new one while there is room, or else the one that was used longest ago.
uint BlockMap::FreeSlot(void)
{
	if(this->uSlots < this->uMaxSlots)
	{
		MAPSLOT *pNew = &this->pSlots[this->uSlots];
		if((pNew->pEntries = (uint *)malloc((this->uMask + 1) * sizeof(uint))) != NULL)
		{
			pNew->uPiece = BLOCKMAP_NO_SLOT;
			return this->uSlots++;
		}
		this->uMaxSlots = this->uSlots; //What there is will have to do.
	}

	uint uOldest = 0;
	for(uint uSlot = 1; uSlot < this->uSlots; uSlot++)
	{
		if(this->pSlots[uSlot].uUsed < this->pSlots[uOldest].uUsed)
		{
			uOldest = uSlot;
		}
	}
	if(this->pSlots[uOldest].uPiece != BLOCKMAP_NO_SLOT)
	{
		this->pSlotOf[this->pSlots[uOldest].uPiece] = BLOCKMAP_NO_SLOT;
		this->pSlots[uOldest].uPiece = BLOCKMAP_NO_SLOT;
	}
	return uOldest;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BlockMap::ReadPiece(uint uPiece)
{
	if(this->pSlotOf[uPiece] != BLOCKMAP_NO_SLOT)
	{
		return true;
	}
	const uint uSlot = this->FreeSlot();
	MAPSLOT *pSlot = &this->pSlots[uSlot];
	const uint uFirst = uPiece * this->uPieceBlocks;
	const uint uCount = (this->uMapBlocks - uFirst < this->uPieceBlocks) ? this->uMapBlocks - uFirst : this->uPieceBlocks;
	if(!FileSystem::ReadBlocks(this->sRoot, this->uStartingBlock + uFirst, uCount, pSlot->pEntries))
	{
		this->bFailed = true;
		this->uFailedBlock = this->uStartingBlock + uFirst;
		return false;
	}
	pSlot->uPiece = uPiece;
	pSlot->uUsed = ++this->uClock;
	this->pSlotOf[uPiece] = uSlot;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint BlockMap::PieceCount(void)
{
	return this->uPieces;
}

uint BlockMap::PieceEntries(void)
{
	return this->uMask + 1;
}

bool BlockMap::Failed(void)
{
	return this->bFailed;
}

uint BlockMap::FailedBlock(void)
{
	return this->uFailedBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

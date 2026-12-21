////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLOCKMAP_H_
#define _BLOCKMAP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The block map of a disk for ScanDisk and Defrag, read in pieces when they are needed. A disk of 2 TB has a map of 1 GB, so only
        BLOCKMAP_MEMORY of it is kept in memory: the pieces that were used last. A small disk fits completely.
    It only reads the disk. Set() is for what an application has just written with SYS_SFS_REPAIR or SYS_SFS_MOVE, so that a piece
        in memory stays the same as the disk. Pieces that are not in memory are read again when they are needed.
    When another application has written to the disk, Forget() throws away everything.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SFSFormat.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLOCKMAP_MEMORY		(16 * 1024 * 1024)	//Bytes of the map in memory at most.
#define BLOCKMAP_PIECE		65536				//Bytes, at most. One read of the disk.
#define BLOCKMAP_NO_SLOT	0xFFFFFFFFu

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class BlockMap {
public:
	BlockMap(void);
	~BlockMap(void);

	//False if there is not enough memory. The superblock must have been checked.
	bool Open(const char *sRoot, const SUPERBLOCK *pSB);
	void Close(void);
	void Forget(void);

	//The value of a block in the map. When the disk can not be read, Failed() is true and this returns SFSMAP_RESERVED.
	inline uint Get(uint uBlock)
	{
		const uint uSlot = this->pSlotOf[uBlock >> this->uShift];
		if(uSlot == BLOCKMAP_NO_SLOT)
		{
			return this->Load(uBlock);
		}
		this->pSlots[uSlot].uUsed = ++this->uClock;
		return this->pSlots[uSlot].pEntries[uBlock & this->uMask];
	}
	void Set(uint uBlock, uint uValue);

	bool ReadPiece(uint uPiece);		//Reads it now, false if the disk can not be read. For reading the whole map in order.
	uint PieceCount(void);
	uint PieceEntries(void);			//Blocks in a piece, a power of 2.
	bool Failed(void);
	uint FailedBlock(void);				//The block of the map that could not be read.

private:
	uint Load(uint uBlock);
	uint FreeSlot(void);

	typedef struct _tag_Map_Slot {
		uint *pEntries;
		uint uPiece;		//BLOCKMAP_NO_SLOT when it has none.
		uint uUsed;			//uClock when it was used last.
	} MAPSLOT;

	char sRoot[4];
	uint uStartingBlock;	//Of the map, from the superblock.
	uint uMapBlocks;		//That have entries of blocks that exist.
	uint uTotalBlocks;
	uint uBlockSize;

	uint uShift;			//A block number >> uShift is its piece.
	uint uMask;
	uint uPieceBlocks;		//Blocks of the map in a piece.
	uint uPieces;
	uint *pSlotOf;			//For each piece, the slot that has it, or BLOCKMAP_NO_SLOT.
	MAPSLOT *pSlots;
	uint uSlots;			//Made so far.
	uint uMaxSlots;
	uint uClock;

	bool bFailed;
	uint uFailedBlock;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

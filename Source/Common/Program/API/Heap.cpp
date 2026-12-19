////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_HEAP_CPP_
#define _API_HEAP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The heap of the program. The kernel only hands out whole pages, this divides them into blocks.

    All memory received from the kernel is one contiguous range, completely filled with blocks. Each block is a
        HEAPBLOCK followed by its data. Two free blocks are never next to each other, they are always joined.
    The public functions hold the mutex of the heap, so that threads can use it at the same time. The *Locked()
        functions expect it held.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "Heap.h"
#include "Mutex.h"
#include "MutexGuard.h"
#include "System.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The only one. All memory comes from the kernel when needed, so it needs no constructor: it starts zeroed.
class Heap {
public:
	void *Alloc(uint uBytes);
	void *AllocZ(uint uElementCount, uint uElementSize);
	void *ReAlloc(void *pAddress, uint uTotalBytes);
	bool Free(void *pAddress);

private:
	struct HEAPBLOCK *GetBlock(void *pAddress);
	bool Grow(uint uBytes);
	void *AllocLocked(uint uBytes);
	bool FreeLocked(void *pAddress);

	Mutex Lock;

	struct HEAPBLOCK *pFirst;
	struct HEAPBLOCK *pLast;
};

static Heap gHeap;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLOCK_USED			0x44455355ul //"USED"
#define BLOCK_FREE			0x45455246ul //"FREE"
#define BLOCK_ALIGNMENT		16ul
#define MAX_ALLOCATION		(PROGRAM_HEAP_LIMIT - PROGRAM_HEAP_ADDRESS)
#define MIN_GROW_PAGES		16ul //Ask the kernel for at least this much.

struct HEAPBLOCK { //The size must be a multiple of BLOCK_ALIGNMENT.
	uint uState;	//BLOCK_USED or BLOCK_FREE, anything else means that the heap is damaged.
	uint uBytes;	//Size of the data.
	HEAPBLOCK *pPrevious;
	HEAPBLOCK *pNext;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes pBlock one block with the one after it.
static void JoinWithNext(HEAPBLOCK *pBlock, HEAPBLOCK **pLast)
{
	HEAPBLOCK *pNext = pBlock->pNext;

	pBlock->uBytes += sizeof(HEAPBLOCK) + pNext->uBytes;
	pBlock->pNext = pNext->pNext;
	if(pBlock->pNext)
	{
		pBlock->pNext->pPrevious = pBlock;
	}
	else{
		*pLast = pBlock;
	}
	pNext->uState = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reduces pBlock to uBytes and makes a free block of what is left, if that is large enough to be useful.
static void SplitBlock(HEAPBLOCK *pBlock, uint uBytes, HEAPBLOCK **pLast)
{
	if(pBlock->uBytes < uBytes + sizeof(HEAPBLOCK) + BLOCK_ALIGNMENT)
	{
		return;
	}

	HEAPBLOCK *pRest = (HEAPBLOCK *)(((byte *)(pBlock + 1)) + uBytes);
	pRest->uState = BLOCK_FREE;
	pRest->uBytes = pBlock->uBytes - uBytes - sizeof(HEAPBLOCK);
	pRest->pPrevious = pBlock;
	pRest->pNext = pBlock->pNext;

	if(pRest->pNext)
	{
		pRest->pNext->pPrevious = pRest;
	}
	else{
		*pLast = pRest;
	}

	pBlock->uBytes = uBytes;
	pBlock->pNext = pRest;

	if(pRest->pNext && pRest->pNext->uState == BLOCK_FREE)
	{
		JoinWithNext(pRest, pLast);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the block of an address returned by Alloc(). Ends the program if it is not one.
HEAPBLOCK *Heap::GetBlock(void *pAddress)
{
	HEAPBLOCK *pBlock = ((HEAPBLOCK *)pAddress) - 1;

	if(!this->pFirst || pBlock < this->pFirst || pBlock > this->pLast
		|| ((uint)pAddress % BLOCK_ALIGNMENT) != 0 || pBlock->uState != BLOCK_USED)
	{
		Abort("Invalid or already freed memory address, or damaged heap");
	}

	return pBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a free block of at least uBytes to the end of the heap.
bool Heap::Grow(uint uBytes)
{
	uint uPages = (uBytes + sizeof(HEAPBLOCK) + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

	uint uAddress = 0;
	if(uPages < MIN_GROW_PAGES && (uAddress = SysCall(SYS_MEM_GROWHEAP, MIN_GROW_PAGES)))
	{
		uPages = MIN_GROW_PAGES;
	}
	else if(!(uAddress = SysCall(SYS_MEM_GROWHEAP, uPages)))
	{
		return false;
	}

	HEAPBLOCK *pBlock = (HEAPBLOCK *)uAddress;
	pBlock->uState = BLOCK_FREE;
	pBlock->uBytes = (uPages * MEMORY_PAGE_SIZE) - sizeof(HEAPBLOCK);
	pBlock->pPrevious = this->pLast;
	pBlock->pNext = NULL;

	if(this->pLast)
	{
		this->pLast->pNext = pBlock;
	}
	else{
		this->pFirst = pBlock;
	}
	this->pLast = pBlock;

	if(pBlock->pPrevious && pBlock->pPrevious->uState == BLOCK_FREE)
	{
		JoinWithNext(pBlock->pPrevious, &this->pLast);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Heap::Alloc(uint uBytes)
{
	MutexGuard Guard(&this->Lock);
	return this->AllocLocked(uBytes);
}

void *Heap::AllocLocked(uint uBytes)
{
	if(uBytes < 1 || uBytes > MAX_ALLOCATION)
	{
		return NULL;
	}

	uBytes = (uBytes + BLOCK_ALIGNMENT - 1) & ~(BLOCK_ALIGNMENT - 1);

	do {
		for(HEAPBLOCK *pBlock = this->pFirst; pBlock; pBlock = pBlock->pNext)
		{
			if(pBlock->uState == BLOCK_FREE && pBlock->uBytes >= uBytes)
			{
				SplitBlock(pBlock, uBytes, &this->pLast);
				pBlock->uState = BLOCK_USED;
				return pBlock + 1;
			}
			else if(pBlock->uState != BLOCK_FREE && pBlock->uState != BLOCK_USED)
			{
				Abort("Damaged heap");
			}
		}
	} while(this->Grow(uBytes));

	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Heap::AllocZ(uint uElementCount, uint uElementSize)
{
	if(uElementSize > 0 && uElementCount > MAX_ALLOCATION / uElementSize)
	{
		return NULL;
	}

	uint uBytes = uElementCount * uElementSize;
	void *pMemory = this->Alloc(uBytes);
	if(pMemory)
	{
		memset(pMemory, 0, uBytes);
	}
	return pMemory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Heap::ReAlloc(void *pAddress, uint uTotalBytes)
{
	MutexGuard Guard(&this->Lock);
	if(!pAddress)
	{
		return this->AllocLocked(uTotalBytes);
	}

	HEAPBLOCK *pBlock = this->GetBlock(pAddress);
	if(uTotalBytes <= pBlock->uBytes)
	{
		return pAddress; //It is already large enough.
	}

	void *pNewAddress = this->AllocLocked(uTotalBytes);
	if(pNewAddress)
	{
		memcpy(pNewAddress, pAddress, pBlock->uBytes);
		this->FreeLocked(pAddress);
	}
	return pNewAddress; //If this is NULL, the old address is still valid.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Heap::Free(void *pAddress)
{
	MutexGuard Guard(&this->Lock);
	return this->FreeLocked(pAddress);
}

bool Heap::FreeLocked(void *pAddress)
{
	if(!pAddress)
	{
		return false;
	}

	HEAPBLOCK *pBlock = this->GetBlock(pAddress);
	pBlock->uState = BLOCK_FREE;

	if(pBlock->pNext && pBlock->pNext->uState == BLOCK_FREE)
	{
		JoinWithNext(pBlock, &this->pLast);
	}
	if(pBlock->pPrevious && pBlock->pPrevious->uState == BLOCK_FREE)
	{
		JoinWithNext(pBlock->pPrevious, &this->pLast);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *malloc(uint uBytes)
{
	return gHeap.Alloc(uBytes);
}

void *calloc(uint uElementCount, uint uElementSize)
{
	return gHeap.AllocZ(uElementCount, uElementSize);
}

void *realloc(void *pAddress, uint uTotalBytes)
{
	return gHeap.ReAlloc(pAddress, uTotalBytes);
}

void free(void *pAddress)
{
	gHeap.Free(pAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_HEAP_CPP_
#define _API_HEAP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The heap of the application. The kernel only hands out whole pages, this divides them into blocks.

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
	void *Alloc(size_t uBytes);
	void *AllocZ(size_t uElementCount, size_t uElementSize);
	void *ReAlloc(void *pAddress, size_t uTotalBytes);
	bool Free(void *pAddress);

private:
	struct HEAPBLOCK *GetBlock(void *pAddress);
	bool Grow(size_t uBytes);
	void *AllocLocked(size_t uBytes);
	bool FreeLocked(void *pAddress);

	Mutex Lock;

	struct HEAPBLOCK *pFirst;
	struct HEAPBLOCK *pLast;
};

static Heap gHeap;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLOCK_USED			0x44455355u //"USED"
#define BLOCK_FREE			0x45455246u //"FREE"
#define BLOCK_ALIGNMENT		((size_t)16) //As wide as the sizes: they are rounded with ~(BLOCK_ALIGNMENT - 1).
#define MAX_ALLOCATION		(PROCESS_HEAP_LIMIT - PROCESS_HEAP_ADDRESS)
#define MIN_GROW_PAGES		16u //Ask the kernel for at least this much.

struct HEAPBLOCK { //The size must be a multiple of BLOCK_ALIGNMENT.
	uint uState;	//BLOCK_USED or BLOCK_FREE, anything else means that the heap is damaged.
	size_t uBytes;	//Size of the data.
	HEAPBLOCK *pPrevious;
	HEAPBLOCK *pNext;
};
typedef char HEAPBLOCK_SIZE_IS_WRONG[(sizeof(HEAPBLOCK) % BLOCK_ALIGNMENT == 0) ? 1 : -1]; //Does not compile otherwise.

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
static void SplitBlock(HEAPBLOCK *pBlock, size_t uBytes, HEAPBLOCK **pLast)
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

//Finds the block of an address returned by Alloc(). Terminates the process if it is not one.
HEAPBLOCK *Heap::GetBlock(void *pAddress)
{
	HEAPBLOCK *pBlock = ((HEAPBLOCK *)pAddress) - 1;

	if(!this->pFirst || pBlock < this->pFirst || pBlock > this->pLast
		|| ((uintptr_t)pAddress % BLOCK_ALIGNMENT) != 0 || pBlock->uState != BLOCK_USED)
	{
		Abort("Invalid or already freed memory address, or damaged heap");
	}

	return pBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a free block of at least uBytes to the end of the heap.
bool Heap::Grow(size_t uBytes)
{
	size_t uPages = (uBytes + sizeof(HEAPBLOCK) + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

	uintptr_t uAddress = 0;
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

void *Heap::Alloc(size_t uBytes)
{
	MutexGuard Guard(&this->Lock);
	return this->AllocLocked(uBytes);
}

void *Heap::AllocLocked(size_t uBytes)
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

void *Heap::AllocZ(size_t uElementCount, size_t uElementSize)
{
	if(uElementSize > 0 && uElementCount > MAX_ALLOCATION / uElementSize)
	{
		return NULL;
	}

	const size_t uBytes = uElementCount * uElementSize;
	void *pMemory = this->Alloc(uBytes);
	if(pMemory)
	{
		memset(pMemory, 0, uBytes);
	}
	return pMemory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Heap::ReAlloc(void *pAddress, size_t uTotalBytes)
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

void *malloc(size_t uBytes)
{
	return gHeap.Alloc(uBytes);
}

void *calloc(size_t uElementCount, size_t uElementSize)
{
	return gHeap.AllocZ(uElementCount, uElementSize);
}

void *realloc(void *pAddress, size_t uTotalBytes)
{
	return gHeap.ReAlloc(pAddress, uTotalBytes);
}

void free(void *pAddress)
{
	gHeap.Free(pAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

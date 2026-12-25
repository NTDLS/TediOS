////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_HEAP_CPP_
#define _API_HEAP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The heap of the application. The kernel only hands out whole pages, this divides them into blocks.

    All memory received from the kernel is one contiguous range, completely filled with blocks. Each block is a
        HEAPBLOCK followed by its data. Two free blocks are never next to each other, they are always joined.
    The free blocks are also in lists, one for each range of sizes. So Alloc() only looks at free blocks that can be large enough, and
        takes as long with a hundred thousand blocks in use as with none. The links of the lists are in the data of the free blocks,
        which nobody uses.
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

//The lists of free blocks: one for each size up to HEAP_SMALL, and above it 4 for each power of 2.
#define HEAP_SMALL			((size_t)1024)
#define HEAP_SMALL_BITS		10
#define HEAP_SMALL_LISTS	64		//HEAP_SMALL / BLOCK_ALIGNMENT
#define HEAP_LISTS			192		//Up to 2^42 bytes, more than a heap can have.
#define HEAP_QUICK_SEARCH	16		//So many blocks of a list are tried before a larger one is split.

//The only one. All memory comes from the kernel when needed, so it needs no constructor: it starts zeroed.
class Heap {
public:
	void *Alloc(size_t uBytes);
	void *AllocZ(size_t uElementCount, size_t uElementSize);
	void *AllocAligned(size_t uAlignment, size_t uBytes);
	size_t SizeOf(void *pAddress);
	void *ReAlloc(void *pAddress, size_t uTotalBytes);
	bool Free(void *pAddress);

private:
	struct HEAPBLOCK *GetBlock(void *pAddress);
	bool IsFreeBlock(struct HEAPBLOCK *pBlock);
	void AddFree(struct HEAPBLOCK *pBlock);
	void RemoveFree(struct HEAPBLOCK *pBlock);
	struct HEAPBLOCK *FindFree(size_t uBytes);
	struct HEAPBLOCK *SearchList(uint uList, size_t uBytes, uint uMaxBlocks);
	void JoinWithNext(struct HEAPBLOCK *pBlock);
	void JoinAndAdd(struct HEAPBLOCK *pBlock);
	void SplitBlock(struct HEAPBLOCK *pBlock, size_t uBytes);
	struct HEAPBLOCK *CutBlock(struct HEAPBLOCK *pBlock, size_t uBytes);
	bool Grow(size_t uBytes);
	void *AllocLocked(size_t uBytes);
	bool FreeLocked(void *pAddress);

	Mutex Lock;

	struct HEAPBLOCK *pFirst;
	struct HEAPBLOCK *pLast;

	struct HEAPBLOCK *pFree[HEAP_LISTS];	//The first of each list of free blocks, see ListOf().
	ui64 uFilled[(HEAP_LISTS + 63) / 64];	//A bit for each list that is not empty.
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

struct FREELINKS { //In the data of a free block, so it must fit in the smallest one.
	HEAPBLOCK *pPreviousFree;
	HEAPBLOCK *pNextFree;
};
typedef char FREELINKS_SIZE_IS_WRONG[(sizeof(FREELINKS) <= BLOCK_ALIGNMENT) ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The list for a free block of this size. All blocks in a list after it are larger than all in this one.
static uint ListOf(size_t uBytes)
{
	if(uBytes <= HEAP_SMALL)
	{
		return (uint)(uBytes / BLOCK_ALIGNMENT) - 1;
	}
	const uint uPower = 63 - __builtin_clzll(uBytes); //The highest bit, and the two after it say which of the 4.
	const uint uList = HEAP_SMALL_LISTS + (uPower - HEAP_SMALL_BITS) * 4 + (uint)((uBytes >> (uPower - 2)) & 3);
	return (uList < HEAP_LISTS) ? uList : HEAP_LISTS - 1;
}

//Where a free block has its links.
static FREELINKS *LinksOf(HEAPBLOCK *pBlock)
{
	return (FREELINKS *)(pBlock + 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//True if a link can be followed. If something wrote to memory after it was freed, the links there can point anywhere.
bool Heap::IsFreeBlock(HEAPBLOCK *pBlock)
{
	return pBlock >= this->pFirst && pBlock <= this->pLast && ((uintptr_t)pBlock % BLOCK_ALIGNMENT) == 0 && pBlock->uState == BLOCK_FREE;
}

//Puts a free block in the list for its size. First, because its memory was used last and is probably still in the cache of the CPU.
void Heap::AddFree(HEAPBLOCK *pBlock)
{
	const uint uList = ListOf(pBlock->uBytes);
	HEAPBLOCK *pNext = this->pFree[uList];
	LinksOf(pBlock)->pPreviousFree = NULL;
	LinksOf(pBlock)->pNextFree = pNext;
	if(pNext)
	{
		if(!this->IsFreeBlock(pNext))
		{
			Abort("Damaged heap");
		}
		LinksOf(pNext)->pPreviousFree = pBlock;
	}
	this->pFree[uList] = pBlock;
	this->uFilled[uList / 64] |= (ui64)1 << (uList % 64);
}

//Takes a free block out of its list. Its size must still be the one that it had in AddFree().
void Heap::RemoveFree(HEAPBLOCK *pBlock)
{
	const uint uList = ListOf(pBlock->uBytes);
	HEAPBLOCK *pPrevious = LinksOf(pBlock)->pPreviousFree;
	HEAPBLOCK *pNext = LinksOf(pBlock)->pNextFree;

	//Both neighbors must know it, else something wrote to memory that it had freed.
	if((pPrevious ? (!this->IsFreeBlock(pPrevious) || LinksOf(pPrevious)->pNextFree != pBlock) : this->pFree[uList] != pBlock)
		|| (pNext && (!this->IsFreeBlock(pNext) || LinksOf(pNext)->pPreviousFree != pBlock)))
	{
		Abort("Damaged heap");
	}

	if(pNext)
	{
		LinksOf(pNext)->pPreviousFree = pPrevious;
	}
	if(pPrevious)
	{
		LinksOf(pPrevious)->pNextFree = pNext;
	}
	else{
		this->pFree[uList] = pNext;
		if(!pNext)
		{
			this->uFilled[uList / 64] &= ~((ui64)1 << (uList % 64));
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first block of a list with at least uBytes, NULL if there is none in the first uMaxBlocks.
HEAPBLOCK *Heap::SearchList(uint uList, size_t uBytes, uint uMaxBlocks)
{
	HEAPBLOCK *pBlock = this->pFree[uList];
	for(uint uBlock = 0; pBlock && uBlock < uMaxBlocks; uBlock++)
	{
		if(!this->IsFreeBlock(pBlock))
		{
			Abort("Damaged heap");
		}
		if(pBlock->uBytes >= uBytes)
		{
			return pBlock;
		}
		pBlock = LinksOf(pBlock)->pNextFree;
	}
	return NULL;
}

//A free block with at least uBytes, NULL if the heap has to grow.
HEAPBLOCK *Heap::FindFree(size_t uBytes)
{
	//In its own list a block can be a little too small, if it is not one of the lists with a single size.
	const uint uList = ListOf(uBytes);
	HEAPBLOCK *pBlock = this->SearchList(uList, uBytes, HEAP_QUICK_SEARCH);
	if(pBlock)
	{
		return pBlock;
	}

	//Every block of the lists after it is large enough: the first list that has any.
	for(uint uNext = uList + 1; uNext < HEAP_LISTS; uNext = (uNext / 64 + 1) * 64)
	{
		const ui64 uLists = this->uFilled[uNext / 64] >> (uNext % 64);
		if(uLists)
		{
			return this->SearchList(uNext + __builtin_ctzll(uLists), uBytes, 1);
		}
	}

	//Before it asks for more memory: the rest of its own list.
	return this->SearchList(uList, uBytes, 0xFFFFFFFFu);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes pBlock one block with the free one after it. pBlock itself is in no list.
void Heap::JoinWithNext(HEAPBLOCK *pBlock)
{
	HEAPBLOCK *pNext = pBlock->pNext;
	this->RemoveFree(pNext);

	pBlock->uBytes += sizeof(HEAPBLOCK) + pNext->uBytes;
	pBlock->pNext = pNext->pNext;
	if(pBlock->pNext)
	{
		pBlock->pNext->pPrevious = pBlock;
	}
	else{
		this->pLast = pBlock;
	}
	pNext->uState = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For a block that just became free: joins it with the free ones next to it, and puts the result in its list.
void Heap::JoinAndAdd(HEAPBLOCK *pBlock)
{
	if(pBlock->pNext && pBlock->pNext->uState == BLOCK_FREE)
	{
		this->JoinWithNext(pBlock);
	}
	HEAPBLOCK *pPrevious = pBlock->pPrevious;
	if(pPrevious && pPrevious->uState == BLOCK_FREE)
	{
		this->RemoveFree(pPrevious); //Its size changes, so it can be in another list after this.
		pPrevious->uBytes += sizeof(HEAPBLOCK) + pBlock->uBytes;
		pPrevious->pNext = pBlock->pNext;
		if(pPrevious->pNext)
		{
			pPrevious->pNext->pPrevious = pPrevious;
		}
		else{
			this->pLast = pPrevious;
		}
		pBlock->uState = 0;
		pBlock = pPrevious;
	}
	this->AddFree(pBlock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reduces pBlock to uBytes and makes a free block of what is left, if that is large enough to be useful. pBlock is in no list.
void Heap::SplitBlock(HEAPBLOCK *pBlock, size_t uBytes)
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
		this->pLast = pRest;
	}

	pBlock->uBytes = uBytes;
	pBlock->pNext = pRest;
	this->AddFree(pRest); //The block after it is in use: two free ones are never next to each other, and pBlock was free.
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
	//If something wrote past the end of the block, it hit the header of the next one.
	if(pBlock->pNext ? ((pBlock->pNext->uState != BLOCK_USED && pBlock->pNext->uState != BLOCK_FREE) || pBlock->pNext->pPrevious != pBlock)
		: pBlock != this->pLast)
	{
		Abort("Damaged heap: something wrote past the end of its memory");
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

	this->JoinAndAdd(pBlock);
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

	HEAPBLOCK *pBlock;
	while(!(pBlock = this->FindFree(uBytes)))
	{
		if(!this->Grow(uBytes))
		{
			return NULL;
		}
	}
	this->RemoveFree(pBlock);
	this->SplitBlock(pBlock, uBytes);
	pBlock->uState = BLOCK_USED;
	return pBlock + 1;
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
	this->JoinAndAdd(pBlock);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes two used blocks of one: the first keeps uBytes, and this returns the second. The caller made sure that it is large enough for that.
HEAPBLOCK *Heap::CutBlock(HEAPBLOCK *pBlock, size_t uBytes)
{
	HEAPBLOCK *pRest = (HEAPBLOCK *)(((byte *)(pBlock + 1)) + uBytes);
	pRest->uState = BLOCK_USED;
	pRest->uBytes = pBlock->uBytes - uBytes - sizeof(HEAPBLOCK);
	pRest->pPrevious = pBlock;
	pRest->pNext = pBlock->pNext;
	if(pRest->pNext)
	{
		pRest->pNext->pPrevious = pRest;
	}
	else{
		this->pLast = pRest;
	}
	pBlock->uBytes = uBytes;
	pBlock->pNext = pRest;
	return pRest;
}

//Takes a block with room to move the start to the right place, and gives back what is before and after it.
void *Heap::AllocAligned(size_t uAlignment, size_t uBytes)
{
	if(uAlignment <= BLOCK_ALIGNMENT)
	{
		return this->Alloc(uBytes);
	}
	const size_t uSmallest = sizeof(HEAPBLOCK) + BLOCK_ALIGNMENT;
	if((uAlignment & (uAlignment - 1)) || uAlignment > MAX_ALLOCATION / 4 || uBytes < 1 || uBytes > MAX_ALLOCATION / 4)
	{
		return NULL;
	}
	uBytes = (uBytes + BLOCK_ALIGNMENT - 1) & ~(BLOCK_ALIGNMENT - 1);

	MutexGuard Guard(&this->Lock);
	byte *pMemory = (byte *)this->AllocLocked(uBytes + uAlignment + uSmallest);
	if(!pMemory)
	{
		return NULL;
	}
	if((uintptr_t)pMemory & (uAlignment - 1))
	{
		//What is before it becomes a free block of its own, so it needs room for that.
		byte *pStart = (byte *)(((uintptr_t)pMemory + uSmallest + uAlignment - 1) & ~(uintptr_t)(uAlignment - 1));
		HEAPBLOCK *pBefore = this->GetBlock(pMemory);
		this->CutBlock(pBefore, (size_t)(pStart - pMemory) - sizeof(HEAPBLOCK));
		pBefore->uState = BLOCK_FREE;
		this->JoinAndAdd(pBefore);
		pMemory = pStart;
	}
	HEAPBLOCK *pBlock = this->GetBlock(pMemory);
	if(pBlock->uBytes >= uBytes + uSmallest)
	{
		HEAPBLOCK *pAfter = this->CutBlock(pBlock, uBytes);
		pAfter->uState = BLOCK_FREE;
		this->JoinAndAdd(pAfter);
	}
	return pMemory;
}

size_t Heap::SizeOf(void *pAddress)
{
	MutexGuard Guard(&this->Lock);
	return pAddress ? this->GetBlock(pAddress)->uBytes : 0;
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

char *DuplicateText(const char *sText)
{
	const uint uSize = strlen(sText) + 1;
	char *sCopy = (char *)malloc(uSize);
	if(sCopy)
	{
		memcpy(sCopy, sText, uSize);
	}
	return sCopy;
}

void *AllocateAligned(size_t uAlignment, size_t uBytes)
{
	return gHeap.AllocAligned(uAlignment, uBytes);
}

size_t GetAllocationSize(void *pAddress)
{
	return gHeap.SizeOf(pAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

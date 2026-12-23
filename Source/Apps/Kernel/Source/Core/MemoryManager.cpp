////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MEMORYMANAGER_CPP_
#define _MEMORYMANAGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The memory manager of the kernel. Finds out how much memory is installed, and allocates it in pages of 128 bytes.
    Processes do not use this directly, see "Paging.cpp", and "Common/Application/API/Heap.cpp" for their heap.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"


#include "MemoryManager.h"
#include "BSOD.h"
#include "Locks.h"
#include "Ports.h"
#include "Startup.h"

#include "../Drivers/Console.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ALL_EIGHT_USED	(0x0101010101010101ull * MEMORY_PAGE_ATTRIB_USED) //The attributes of eight pages at once.

//For the attributes of the pages, how many are used and where the searches start. Every CPU can allocate and free, with or without the kernel
//	lock. Interrupts are off meanwhile, so what takes long (clearing and copying memory) happens without it: the pages belong to one caller then.
static KLOCK gMemoryLock;

MemoryManager gMem;
MemoryManager *Mem = (MemoryManager *) &gMem;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////



int MemoryManager::PortByteExch(int iPort)
{
    outportb(0x70, iPort);
    return(inportb(0x71));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MemoryManager::GetStatusInfo(MEMORYSTATUSINFO *pMSI)
{
	pMSI->uBytesTotal = MPI.uTotal;
	//The manager only accounts for pages at/above the 4MB base, so "used" is measured from there.
	pMSI->uBytesUsed = (Pages.uUsed * Pages.uSize);
	pMSI->uBytesFree = pMSI->uBytesTotal - pMSI->uBytesUsed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MemoryManager::GetPhysicalInfo(MEMORYPHYSICALINFO *pMPI)
{
	memcpy(pMPI, &MPI, sizeof(MEMORYPHYSICALINFO));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MemoryManager::GetPageInfo(MEMORYMANAGERPAGES *pMMP)
{
	memcpy(pMMP, &this->Pages, sizeof(MEMORYMANAGERPAGES));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where a range of the memory map ends.
static ui64 RangeEnd(const BOOTMEMORY *pRange)
{
	const ui64 uStart = ((ui64)pRange->uBaseHigh << 32) | pRange->uBaseLow;
	const ui64 uLength = ((ui64)pRange->uLengthHigh << 32) | pRange->uLengthLow;
	return (uLength > ~(ui64)0 - uStart) ? ~(ui64)0 : uStart + uLength;
}

static ui64 RangeStart(const BOOTMEMORY *pRange)
{
	return ((ui64)pRange->uBaseHigh << 32) | pRange->uBaseLow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where the memory ends that can be used without a gap from uAddress up, from the memory map of the BIOS. Its ranges can be in
//	any order.
static ui64 UsableTo(const BOOTINFO *pBoot, ui64 uAddress)
{
	ui64 uEnd = uAddress;
	for(bool bGrown = true; bGrown; )
	{
		bGrown = false;
		for(uint uRange = 0; uRange < pBoot->uMemoryCount; uRange++)
		{
			const BOOTMEMORY *pRange = &pBoot->Memory[uRange];
			if(pRange->uType == BOOT_MEMORY_USABLE && RangeStart(pRange) <= uEnd && RangeEnd(pRange) > uEnd)
			{
				uEnd = RangeEnd(pRange);
				bGrown = true;
			}
		}
	}

	//Some maps have the same memory twice. Then it is not for us.
	for(uint uRange = 0; uRange < pBoot->uMemoryCount; uRange++)
	{
		const BOOTMEMORY *pRange = &pBoot->Memory[uRange];
		if(pRange->uType != BOOT_MEMORY_USABLE && RangeStart(pRange) < uEnd && RangeEnd(pRange) > uAddress)
		{
			uEnd = (RangeStart(pRange) > uAddress) ? RangeStart(pRange) : uAddress;
		}
	}
	return uEnd;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Initialize the memory manager. It has one attribute for each of its pages, from the base up to the end of the memory. Most
		PCs with more than 3 GB have a hole in their memory, for the devices below 4 GB: the rest of the memory is above that.
		The pages in such a hole are marked, and never given out.
*/
bool MemoryManager::Initialize(BootStatusMsg bootStatusMsg, const BOOTINFO *pBoot)
{
    char sText[255];
    char sBuf[64];

	KLock_Init(&gMemoryLock, "memory", LOCK_RANK_MEMORY);

	// Place the starting address of all usable "user mode" memory at the "2 megabyte barrier".
	pBaseMemAddress = (byte *) BASE_MEMORY_ADDRESS;
	pKernelEndAddress = (byte *) &_end;

	memset(&this->MPI, 0, sizeof(MEMORYPHYSICALINFO));
	MPI.uShadow = SHADOW_RAM;

	const bool bHaveMap = pBoot && pBoot->uMemoryCount;
	ui64 uFirstEnd = 0; //Where the memory at the base ends, and where all of it ends.
	ui64 uEnd = 0;
	if(!bHaveMap)
	{
	    bootStatusMsg(BMS_FAIL, "Memory map is unavailable.");
        return false;
	}

	MPI.uBase = pBoot->uLowMemory;
	uFirstEnd = UsableTo(pBoot, BASE_MEMORY_ADDRESS);
	for(uint uRange = 0; uRange < pBoot->uMemoryCount; uRange++)
	{
		const BOOTMEMORY *pRange = &pBoot->Memory[uRange];
		if(pRange->uType == BOOT_MEMORY_USABLE && RangeEnd(pRange) > uEnd)
		{
			uEnd = RangeEnd(pRange);
		}
	}

	/*
	else{
		MPI.uBase = (this->PortByteExch(BASELO) + (this->PortByteExch(BASEHI) << 8)) * 1024u; //the memory up to 640 kB
		MPI.uExtended = (this->PortByteExch(EXTLO) + (this->PortByteExch(EXTHI) << 8)) * 1024u;
		MPI.uTotal = (MPI.uBase + MPI.uExtended + MPI.uShadow);

		if(MPI.uTotal <= BASE_MEMORY_ADDRESS + ONEMEGABYTE) //Too little above the base to manage.
		{
			return false;
		}

		if(MPI.uTotal >= 16777216u)
		{
			MPI.uTotal = this->SearchForUpperLimit();
		}
		else {
			INITSTATTEXT IST;
			BeginInitText(&IST, "Testing RAM");
			if(!EndInitText(&IST, this->TestPhysical()))
			{
				return false;
			}
		}
		uFirstEnd = uEnd = MPI.uTotal;
	}
	*/

	uFirstEnd = (uFirstEnd < BOOT_MAPPED_MEMORY) ? uFirstEnd : BOOT_MAPPED_MEMORY;
	if(uFirstEnd < BASE_MEMORY_ADDRESS + ONEMEGABYTE)
	{
        bootStatusMsg(BMS_FAIL, "Critically insufficient memory.");
		return false;
	}

	//The attributes are at the base. They may take half of the memory there, which is enough for 100 times as much. With UEFI, the memory
	//	there can end after a few megabytes: then they go to the start of the largest range.
	ui64 uAttributes = BASE_MEMORY_ADDRESS;
	ui64 uRoom = uFirstEnd - BASE_MEMORY_ADDRESS;
	for(uint uRange = 0; uRange < pBoot->uMemoryCount && uRoom / 2 * MEMORY_MANAGER_PAGE_SIZE < uEnd; uRange++)
	{
		const ui64 uStart = (RangeStart(&pBoot->Memory[uRange]) + MEMORY_PAGE_SIZE - 1) & ~(ui64)(MEMORY_PAGE_SIZE - 1);
		if(pBoot->Memory[uRange].uType != BOOT_MEMORY_USABLE || uStart < BASE_MEMORY_ADDRESS)
		{
			continue;
		}
		ui64 uRangeEnd = UsableTo(pBoot, uStart);
		uRangeEnd = (uRangeEnd < BOOT_MAPPED_MEMORY) ? uRangeEnd : BOOT_MAPPED_MEMORY;
		if(uRangeEnd > uStart && uRangeEnd - uStart > uRoom)
		{
			uAttributes = uStart;
			uRoom = uRangeEnd - uStart;
		}
	}
	const ui64 uMost = BASE_MEMORY_ADDRESS + (uRoom / 2) * MEMORY_MANAGER_PAGE_SIZE;
	uEnd = (uEnd < uMost) ? uEnd : uMost;
	uEnd = (uEnd < MAX_MEMORY) ? uEnd : MAX_MEMORY;
	uEnd -= uEnd % MEMORY_PAGE_SIZE;

	//Initialize the global memory manager structure.
	memset(&this->Pages, 0, sizeof(MEMORYMANAGERPAGES));
	Pages.uSize = MEMORY_MANAGER_PAGE_SIZE;
	Pages.uCount = (uEnd - BASE_MEMORY_ADDRESS) / Pages.uSize;
	Pages.uBaseAddress = (uintptr_t)pBaseMemAddress;
	Pages.uAttribs = (byte *)(uintptr_t)uAttributes;
	Pages.uManagerPages = ((sizeof(byte) * Pages.uCount) / Pages.uSize);
	if(((sizeof(byte) * Pages.uCount) % Pages.uSize) > 0)
	{
		Pages.uManagerPages++;
	}

	//Only what the map says is memory can be used, and what it also has as something else is not.
	this->SetRange(BASE_MEMORY_ADDRESS, uEnd, !bHaveMap);
	for(uint uPass = 0; bHaveMap && uPass < 2; uPass++)
	{
		for(uint uRange = 0; uRange < pBoot->uMemoryCount; uRange++)
		{
			const BOOTMEMORY *pRange = &pBoot->Memory[uRange];
			const bool bUsable = pRange->uType == BOOT_MEMORY_USABLE;
			if(bUsable == (uPass == 0))
			{
				this->SetRange(RangeStart(pRange), RangeEnd(pRange), bUsable);
			}
		}
	}
	for(uint uPage = 0; uPage < Pages.uCount; uPage += MEMORY_PAGE_SIZE / MEMORY_MANAGER_PAGE_SIZE) //SetRange() marks whole ones.
	{
		if(Pages.uAttribs[uPage] & MEMORY_PAGE_ATTRIB_HARDWARE)
		{
			Pages.uHardware += MEMORY_PAGE_SIZE / MEMORY_MANAGER_PAGE_SIZE;
		}
	}

	MPI.uUnreserved = (Pages.uCount - Pages.uHardware) * Pages.uSize;
	MPI.uExtended = (BASE_MEMORY_ADDRESS - ONEMEGABYTE) + MPI.uUnreserved;
	MPI.uTotal = (MPI.uBase + MPI.uExtended + MPI.uShadow);

	//Reserve memory for internal use by the manager.
	const uint uFirstPage = (uAttributes - BASE_MEMORY_ADDRESS) / Pages.uSize;
	for(uint uPage = uFirstPage; uPage < uFirstPage + Pages.uManagerPages; uPage++)
	{
		Pages.uAttribs[uPage] = MEMORY_PAGE_ATTRIB_USED | MEMORY_PAGE_ATTRIB_MANAGER;
		Pages.uUsed++;
	}
	for(uint uSize = 0; uSize < MEMORY_SEARCH_SIZES; uSize++)
	{
		this->uSearchFrom[uSize] = 0;
	}

	//Mark the last block in a chain of pages as the "End of Chain".
	Pages.uAttribs[uFirstPage + Pages.uManagerPages - 1] |= MEMORY_PAGE_ATTRIB_ENDOFCHAIN;

	strcpy(sText, FriendlySize(sBuf, sizeof(sBuf), Mem->MPI.uTotal, 0));
	strcat(sText, " available memory in ");
	strcat(sText, FormatNumeric(sBuf, sizeof(sBuf), Pages.uCount));
	strcat(sText, " pages.");
    bootStatusMsg(BMS_VERBOSE, sText);

    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Marks the memory from uStart up to uEnd as free or as not usable. Whole pages of MEMORY_PAGE_SIZE only: one that is partly
//	usable is not.
void MemoryManager::SetRange(ui64 uStart, ui64 uEnd, bool bUsable)
{
	const ui64 uLimit = this->EndAddress();
	const ui64 uRound = MEMORY_PAGE_SIZE - 1;
	uStart = (uStart < Pages.uBaseAddress) ? Pages.uBaseAddress : (uStart < uLimit) ? uStart : uLimit;
	uEnd = (uEnd < Pages.uBaseAddress) ? Pages.uBaseAddress : (uEnd < uLimit) ? uEnd : uLimit;
	uStart = (bUsable ? uStart + uRound : uStart) & ~uRound;
	uEnd = (bUsable ? uEnd : uEnd + uRound) & ~uRound;
	if(uStart < uEnd)
	{
		//Like something that is in use, so the searches need not know about it. Each page is a block of its own.
		memset(&Pages.uAttribs[(uStart - Pages.uBaseAddress) / Pages.uSize],
			bUsable ? 0 : (MEMORY_PAGE_ATTRIB_USED | MEMORY_PAGE_ATTRIB_ENDOFCHAIN | MEMORY_PAGE_ATTRIB_HARDWARE),
			(uEnd - uStart) / Pages.uSize);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool MemoryManager::IsMemory(uintptr_t uPhysicalAddress) const
{
	if(uPhysicalAddress < Pages.uBaseAddress)
	{
		return true; //The kernel, and the first megabyte.
	}
	return uPhysicalAddress < this->EndAddress()
		&& !(Pages.uAttribs[(uPhysicalAddress - Pages.uBaseAddress) / Pages.uSize] & MEMORY_PAGE_ATTRIB_HARDWARE);
}

uintptr_t MemoryManager::EndAddress(void) const
{
	return Pages.uBaseAddress + (Pages.uCount * Pages.uSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Free allocated RAM.
*/
bool MemoryManager::Free(void *pAddress)
{
	const uint uFlags = KLock_Acquire(&gMemoryLock);
	const char *sError = this->FreeLocked(pAddress);
	KLock_Release(&gMemoryLock, uFlags);
	if(sError)
	{
		BSOD(sError);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Free() with gMemoryLock held. Returns what is wrong with the address, or NULL.
const char *MemoryManager::FreeLocked(void *pAddress)
{
	//Check the address is at or above the base BEFORE subtracting, otherwise the
	//unsigned subtraction wraps and the "uPage < 0" test below can never be true.
	if(((uintptr_t)pAddress) < Pages.uBaseAddress)
	{
		return "Attempt to free sub-base memory page!";
	}

	uint uPage = (((uintptr_t)pAddress) - Pages.uBaseAddress) / Pages.uSize;
	if(uPage >= Pages.uCount)
	{
		return "Attempt to free memory above the last page!";
	}

	//Perform a few basic checks and basic memory protection.
	if(!(Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_USED))
	{
		return "Attempt to free unused memory page!";
	}
	else if((Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_MANAGER))
	{
		return "Attempt to free memory manager page!";
	}
	else if((Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_HARDWARE))
	{
		return "Attempt to free reserved hardware memory page!";
	}
	else if((Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_POTECTED))
	{
		return "Attempt to free protected memory page!";
	}
	else if(uPage > 0
		&& (Pages.uAttribs[uPage - 1] &MEMORY_PAGE_ATTRIB_USED)
		&& !(Pages.uAttribs[uPage - 1] &MEMORY_PAGE_ATTRIB_ENDOFCHAIN))
	{
		return "Attempt to free non-root memory page in page chain!";
	}

	//2^n free pages in a row that did not exist before have one of these pages in them, so they start less than 2^n below.
	for(uint uSize = 0; uSize < MEMORY_SEARCH_SIZES; uSize++)
	{
		const uint uLowest = (uPage > (1u << uSize)) ? uPage - (1u << uSize) : 0;
		if(this->uSearchFrom[uSize] > uLowest)
		{
			this->uSearchFrom[uSize] = uLowest;
		}
	}

	//Free the allocated pages.
	for(; uPage < Pages.uCount; uPage++)
	{
		Pages.uUsed--;
		if(Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_ENDOFCHAIN)
		{
			Pages.uAttribs[uPage] = 0;
			return NULL;
		}
		Pages.uAttribs[uPage] = 0;
	}

	return "Attempt to free a page chain without an end!";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Re-Allocate RAM / Resize allocated block (Will relocate the pages if necessary).
*/
void *MemoryManager::ReAlloc(void *pAddress, size_t uTotalBytes)
{
	return this->ReAlloc(pAddress, uTotalBytes, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Re-Allocate RAM / Resize allocated block (Will relocate the pages if necessary).
*/
void *MemoryManager::ReAlloc(void *pAddress, size_t uTotalBytes, uint uAttributes)
{
	if(!pAddress)
	{
		return this->Alloc(uTotalBytes, uAttributes);
	}

	size_t uOldBytes = 0;
	const uint uFlags = KLock_Acquire(&gMemoryLock);
	const char *sError = this->GrowLocked(pAddress, uTotalBytes, uAttributes, &uOldBytes);
	KLock_Release(&gMemoryLock, uFlags);
	if(sError)
	{
		BSOD(sError);
	}
	if(!uOldBytes)
	{
		return pAddress;
	}

	//We did not find the required number of contiguous pages, we have to relocate the memory.
	byte *pNewAddress = (byte *)this->Alloc(uTotalBytes, uAttributes);
	if(!pNewAddress)
	{
		return NULL; //Failed to find a large enough block of pages. The old address is still valid.
	}
	memcpy(pNewAddress, pAddress, uOldBytes);
	this->Free(pAddress);
	return pNewAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Makes a block larger where it is, with gMemoryLock held. *pOldBytes stays 0 if it has the size then, else it gets the
		size that the block has: there is no room behind it. Returns what is wrong with the address, or NULL.
*/
const char *MemoryManager::GrowLocked(void *pAddress, size_t uTotalBytes, uint uAttributes, size_t *pOldBytes)
{
	//Check the address against the base BEFORE subtracting, so a sub-base pointer
	//hits this BSOD instead of wrapping around in the unsigned subtraction below.
	if((uintptr_t)pAddress < Pages.uBaseAddress)
	{
		return "Attempt to realloc sub-base memory page!";
	}

	uint uFirstPage = (((uintptr_t)pAddress) - Pages.uBaseAddress) / Pages.uSize;
	uint uLastPage = uFirstPage;
	if(uFirstPage >= Pages.uCount)
	{
		return "Attempt to realloc memory above the last page!";
	}

	//Perform a few basic checks and basic memory protection.
	if(!(Pages.uAttribs[uFirstPage] &MEMORY_PAGE_ATTRIB_USED))
	{
		return "Attempt to realloc unused memory page!";
	}
	else if((Pages.uAttribs[uFirstPage] &MEMORY_PAGE_ATTRIB_MANAGER))
	{
		return "Attempt to realloc memory manager page!";
	}
	else if((Pages.uAttribs[uFirstPage] &MEMORY_PAGE_ATTRIB_HARDWARE))
	{
		return "Attempt to realloc reserved hardware memory page!";
	}
	else if(uFirstPage > 0
		&& (Pages.uAttribs[uFirstPage - 1] &MEMORY_PAGE_ATTRIB_USED)
		&& !(Pages.uAttribs[uFirstPage - 1] &MEMORY_PAGE_ATTRIB_ENDOFCHAIN))
	{
		return "Attempt to realloc non-root memory page in page chain!";
	}

	//Find the end of the chain of pages.
	for(uLastPage = uFirstPage; uLastPage < Pages.uCount; uLastPage++)
	{
		if(Pages.uAttribs[uLastPage] &MEMORY_PAGE_ATTRIB_ENDOFCHAIN)
		{
			break;
		}
	}

	//Figure out how many pages we need.
	uint uCurrentPages = (uLastPage - uFirstPage) + 1;
	uint uPagesRequired = (uTotalBytes / Pages.uSize) + ((uTotalBytes % Pages.uSize) > 0);

	//If we already have enough pages, just return the old address.
	if(uPagesRequired <= uCurrentPages)
	{
		return NULL; //Nothing to do, currently allocated page count is sufficient.
	}

	//Check to see of we can add pages to our current block of pages.
	uint uAddPages = (uPagesRequired - uCurrentPages); //How many more pages do we need?
	uint uAddPagesFound = 0;
	for(uint uOffset = 1; uOffset <= uAddPages; uOffset++)
	{
		if(uLastPage + uOffset >= Pages.uCount || (Pages.uAttribs[uLastPage + uOffset] &MEMORY_PAGE_ATTRIB_USED))
		{
			break; //Not enough contiguous pages after our currently allocated block.
		}

		uAddPagesFound++;
	}

	if(uAddPagesFound == uAddPages)
	{
		//We found contiguous pages after our currently allocated pages.

		//Unflag what used to be the last page.
		Pages.uAttribs[uLastPage] &= ~MEMORY_PAGE_ATTRIB_ENDOFCHAIN;

		//Reserve the additonal pages.
		for(uint uOffset = 1; uOffset <= uAddPages; uOffset++)
		{
			Pages.uAttribs[uLastPage + uOffset] = MEMORY_PAGE_ATTRIB_USED | uAttributes;
			Pages.uUsed++;
		}
		Pages.uAttribs[uLastPage + uAddPages] |= (MEMORY_PAGE_ATTRIB_ENDOFCHAIN | uAttributes);
	}
	else{
		*pOldBytes = uCurrentPages * Pages.uSize;
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Finds the lowest uRequired free pages in a row, of which the first is a multiple of uAlignment. Returns Pages.uCount
		if there are none. gMemoryLock must be held.
	Remembers for each power of two how far down such a number of free pages can start, so that a search does not look
		at everything below that again: most of it is in use, and the holes in it are too small. Free() moves these down.
*/
uint MemoryManager::FindFree(uint uRequired, uint uAlignment)
{
	uint uSize = 0; //The largest power of two that is not above uRequired.
	while(uSize + 1 < MEMORY_SEARCH_SIZES && (2u << uSize) <= uRequired)
	{
		uSize++;
	}

	bool bRemembered = false;
	uint uFree = 0; //Free pages in a row, up to this one.
	for(uint uPage = this->uSearchFrom[uSize]; uPage < Pages.uCount; uPage++)
	{
		//Eight at a time through what is in use: with a lot of memory that can be millions.
		if(uPage % 8 == 0 && uPage + 8 <= Pages.uCount
			&& (*(const ui64 *)&Pages.uAttribs[uPage] & ALL_EIGHT_USED) == ALL_EIGHT_USED)
		{
			uFree = 0;
			uPage += 7;
			continue;
		}
		if(Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_USED)
		{
			uFree = 0;
			continue;
		}
		uFree++;

		if(!bRemembered && uFree >= (1u << uSize))
		{
			this->uSearchFrom[uSize] = uPage + 1 - uFree;
			bRemembered = true;
		}
		if(uFree >= uRequired)
		{
			const uint uFirst = ((uPage + 1 - uFree + uAlignment - 1) / uAlignment) * uAlignment;
			if(uFirst + uRequired <= uPage + 1)
			{
				return uFirst;
			}
		}
	}

	if(!bRemembered)
	{
		this->uSearchFrom[uSize] = Pages.uCount;
	}
	return Pages.uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Allocate RAM.
*/
void *MemoryManager::Alloc(size_t uBytes)
{
	return this->Alloc(uBytes, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Allocate RAM.
*/
void *MemoryManager::Alloc(size_t uBytes, uint uAttributes)
{
	if(uBytes <= 0 || uBytes / Pages.uSize >= Pages.uCount)
	{
		return NULL; //Requested an invalid number of bytes, or more than there is.
	}

	//Figure out how many pages we need.
	uint uPagesRequired = (uBytes / Pages.uSize) + ((uBytes % Pages.uSize) > 0);
	const uint uFlags = KLock_Acquire(&gMemoryLock);
	const uint uFirst = this->FindFree(uPagesRequired, 1);
	if(uFirst >= Pages.uCount)
	{
		KLock_Release(&gMemoryLock, uFlags);
		return NULL; //Insufficient memory or contiguous pages.
	}

	//Reserve the memory pages. The last page in the block is not chained to the next page.
	for(uint uOffset = 0; uOffset < uPagesRequired; uOffset++)
	{
		Pages.uAttribs[uFirst + uOffset] = MEMORY_PAGE_ATTRIB_USED | uAttributes;
	}
	Pages.uAttribs[uFirst + uPagesRequired - 1] |= MEMORY_PAGE_ATTRIB_ENDOFCHAIN;
	Pages.uUsed += uPagesRequired;
	KLock_Release(&gMemoryLock, uFlags);

	return ((byte *)Pages.uBaseAddress) + (uFirst * Pages.uSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Allocate RAM and clear the reserved pages.
*/
void *MemoryManager::AllocZ(size_t uElementCount, size_t uElementSize)
{
	return this->AllocZ(uElementCount, uElementSize, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Allocate RAM and clear the reserved pages.
*/
void *MemoryManager::AllocZ(size_t uElementCount, size_t uElementSize, uint uAttributes)
{
	if(uElementSize > 0 && uElementCount > ~(size_t)0 / uElementSize)
	{
		return NULL; //The product would not fit.
	}

	const size_t uBytes = uElementCount * uElementSize;
	void *pMemory = this->Alloc(uBytes, uAttributes);
	if(pMemory)
	{
		memset(pMemory, 0, uBytes);
	}
	return pMemory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *MemoryManager::AllocPage(uint uAttributes)
{
	const uint uStep = MEMORY_PAGE_SIZE / Pages.uSize; //The base address is aligned, so every uStep pages are too.

	const uint uSteps = Pages.uCount / uStep;

	static uint uNextStep = 0; //Continue after the last page, searching from the start every time is very slow.

	const uint uFlags = KLock_Acquire(&gMemoryLock);
	for(uint uSearched = 0; uSearched < uSteps; uSearched++)
	{
		uint uFirst = uNextStep * uStep;
		uNextStep = (uNextStep + 1) % uSteps;

		uint uOffset = 0;
		while(uOffset < uStep && !(Pages.uAttribs[uFirst + uOffset] &MEMORY_PAGE_ATTRIB_USED))
		{
			uOffset++;
		}

		if(uOffset == uStep)
		{
			for(uOffset = 0; uOffset < uStep; uOffset++)
			{
				Pages.uAttribs[uFirst + uOffset] = MEMORY_PAGE_ATTRIB_USED | uAttributes;
				Pages.uUsed++;
			}
			Pages.uAttribs[uFirst + uStep - 1] |= MEMORY_PAGE_ATTRIB_ENDOFCHAIN;
			KLock_Release(&gMemoryLock, uFlags);

			void *pPage = ((byte *)Pages.uBaseAddress) + (uFirst * Pages.uSize);
			memset(pPage, 0, MEMORY_PAGE_SIZE);
			return pPage;
		}
	}

	KLock_Release(&gMemoryLock, uFlags);
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *MemoryManager::AllocPages(uint uPages, uint uAttributes)
{
	const uint uStep = MEMORY_PAGE_SIZE / Pages.uSize; //The base address is aligned, so every uStep pages are too.
	if(uPages < 1 || uPages > Pages.uCount / uStep)
	{
		return NULL;
	}

	const uint uRequired = uPages * uStep;
	const uint uFlags = KLock_Acquire(&gMemoryLock);
	const uint uFirst = this->FindFree(uRequired, uStep);
	if(uFirst >= Pages.uCount)
	{
		KLock_Release(&gMemoryLock, uFlags);
		return NULL; //Insufficient memory or contiguous pages.
	}

	for(uint uOffset = 0; uOffset < uRequired; uOffset++)
	{
		const bool bLast = (uOffset % uStep) == uStep - 1;
		Pages.uAttribs[uFirst + uOffset] = MEMORY_PAGE_ATTRIB_USED | uAttributes | (bLast ? MEMORY_PAGE_ATTRIB_ENDOFCHAIN : 0);
	}
	Pages.uUsed += uRequired;
	KLock_Release(&gMemoryLock, uFlags);

	void *pMemory = ((byte *)Pages.uBaseAddress) + (uFirst * Pages.uSize);
	memset(pMemory, 0, uPages * MEMORY_PAGE_SIZE);
	return pMemory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Do not call after user space memory is being used
		This function will clear data stored in RAM.
*/
uint MemoryManager::SearchForUpperLimit(void)
{
    BSOD("SearchForUpperLimit is not implemented.");
    return 0;
    /*
	char sText[64];
    const char sStatChars[5] = {'/', '-', '\\', '|', '\0'};

    ushort iStatChar = 0;
	uint uStatTick = ONEMEGABYTE * 10;
    uint uStatCount = uStatTick;

    INITSTATTEXT IST;
    BeginInitText(&IST, "Upper Memory Limit");

    uint iAddr = 0;

    for(iAddr = 0; iAddr < SEARCH_LIMIT - BASE_MEMORY_ADDRESS; iAddr++)
    {
        (*(pBaseMemAddress + iAddr)) = (unsigned char)iAddr;
        if((*(pBaseMemAddress + iAddr)) != (unsigned char)iAddr)
        {
            break;
        }

        (*(pBaseMemAddress + iAddr)) = 0; //Rest unused RAM to Zero!

        if(uStatCount++ == uStatTick)
        {
            if(!sStatChars[iStatChar])
            {
                iStatChar = 0;
            }
            Console->PutCh(sStatChars[iStatChar++]);
            Console->PutCh('\b');
            uStatCount = 0;
        }
    }

    iAddr += (uintptr_t)pBaseMemAddress;

    printf("     (%s)\n", FriendlySize(sText, sizeof(sText), iAddr, 2));

    EndInitText(&IST, true);

    return iAddr;
    */
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Do not call after user space memory is being used
		This function will clear data stored in RAM.
*/
bool MemoryManager::TestPhysical(void)
{
    BSOD("TestPhysical is not implemented.");

    /*
    const char sStatChars[5] = {'/', '-', '\\', '|', '\0'};

    ushort iStatChar = 0;
	uint uStatTick = ONEMEGABYTE * 10;
    uint uStatCount = uStatTick;

    bool bResut = true;

    Console->PutCh('\n');

    INITSTATTEXT IST;

    BeginInitText(&IST, "RAM Write");

    //Fill and Test RAM. Only test up to the reported total (not beyond), to avoid
    //writing into the BIOS/video hole or non-existent memory above uTotal.
    uint uTestLimit = (MPI.uTotal >= (uintptr_t)pBaseMemAddress) ? (MPI.uTotal - (uintptr_t)pBaseMemAddress) : 0;
    for(uint iAddr = 0; iAddr < uTestLimit; iAddr++)
    {
        (*(pBaseMemAddress + iAddr)) = (unsigned char)iAddr;
        if((*(pBaseMemAddress + iAddr)) != (unsigned char)iAddr)
        {
            printf("\nWrite fail at 0x%p\n", (pBaseMemAddress + iAddr));
            bResut = false;
            break;
        }

        if(uStatCount++ == uStatTick)
        {
            if(!sStatChars[iStatChar])
            {
                iStatChar = 0;
            }
            Console->PutCh(sStatChars[iStatChar++]);
            Console->PutCh('\b');
            uStatCount = 0;
        }
    }

    EndInitText(&IST, bResut);

    if(bResut)
    {
        BeginInitText(&IST, "RAM Read");

        //Read and Test RAM. Same limit as the write pass above.
        for(uint iAddr = 0; iAddr < uTestLimit; iAddr++)
        {
            if((*(pBaseMemAddress + iAddr)) != (unsigned char)iAddr)
            {
                printf("\nRead fail at 0x%p\n", (pBaseMemAddress + iAddr));
                bResut = false;
                break;
            }

			//After debugging, we will want to init ram to zero - but for bebugging purposes,
			//	Lets make it easy to see overflow and set to to the AT sign.
            (*(pBaseMemAddress + iAddr)) = (unsigned char)'@'; //Initialize RAM.

            if(uStatCount++ == uStatTick)
            {
                if(!sStatChars[iStatChar])
                {
                    iStatChar = 0;
                }
                Console->PutCh(sStatChars[iStatChar++]);
                Console->PutCh('\b');
                uStatCount = 0;
            }
        }

        EndInitText(&IST, bResut);
    }

    return bResut;
    */
    return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

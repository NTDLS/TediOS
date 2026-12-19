////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MEMORYMANAGER_CPP_
#define _MEMORYMANAGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The memory manager of the kernel. Finds out how much memory is installed, and allocates it in pages of 128 bytes.
    Programs do not use this directly, see "Paging.cpp", and "Common/Program/API/Heap.cpp" for their heap.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"


#include "MemoryManager.h"
#include "BSOD.h"
#include "Ports.h"
#include "Startup.h"

#include "../Drivers/Console.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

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
//The memory that can be used without a gap from an address up, from the memory map of the BIOS. Only below 4 GB.
static uint UsableFrom(const BOOTINFO *pBoot, uint uAddress)
{
	uint uEnd = uAddress;
	for(bool bGrown = true; bGrown; )
	{
		bGrown = false;
		for(uint uRange = 0; uRange < pBoot->uMemoryCount; uRange++)
		{
			const BOOTMEMORY *pRange = &pBoot->Memory[uRange];
			if(pRange->uType != BOOT_MEMORY_USABLE || pRange->uBaseHigh)
			{
				continue;
			}
			const uint uRangeEnd = (pRange->uLengthHigh || pRange->uLengthLow > 0xFFFFFFFFu - pRange->uBaseLow)
				? 0xFFFFFFFFu : pRange->uBaseLow + pRange->uLengthLow;
			if(pRange->uBaseLow <= uEnd && uRangeEnd > uEnd)
			{
				uEnd = uRangeEnd;
				bGrown = true;
			}
		}
	}
	return uEnd - uAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Initialize the memory manager.
*/
bool MemoryManager::Initialize(const BOOTINFO *pBoot)
{
	char sText[64];

	// Place the starting address of all usable "user mode" memory at the "2 megabyte barrier".
	pBaseMemAddress = (byte *) BASE_MEMORY_ADDRESS;
	pKernelEndAddress = (byte *) &_end;

	memset(&this->MPI, 0, sizeof(MEMORYPHYSICALINFO));

	if(pBoot && pBoot->uMemoryCount)
	{
		MPI.uBase = pBoot->uLowMemory;
		MPI.uExtended = UsableFrom(pBoot, ONEMEGABYTE);
		MPI.uShadow = SHADOW_RAM; 
		MPI.uTotal = (MPI.uBase + MPI.uExtended + MPI.uShadow);
		MPI.uUnreserved = (MPI.uTotal - ((uintptr_t)pBaseMemAddress));
	}
	else{
		MPI.uBase = (this->PortByteExch(BASELO) + (this->PortByteExch(BASEHI) << 8)) * 1024u; //the memory up to 640 kB
		MPI.uExtended = (this->PortByteExch(EXTLO) + (this->PortByteExch(EXTHI) << 8)) * 1024u;
		MPI.uShadow = SHADOW_RAM; 
		MPI.uTotal = (MPI.uBase + MPI.uExtended + MPI.uShadow);
		MPI.uUnreserved = (MPI.uTotal - ((uintptr_t)pBaseMemAddress));

		if(MPI.uTotal <= BASE_MEMORY_ADDRESS + ONEMEGABYTE) //Too little above the base to manage.
		{
			return false;
		}

		if(MPI.uTotal >= 16777216u)
		{
			MPI.uTotal = this->SearchForUpperLimit();
			MPI.uExtended = MPI.uTotal - (MPI.uBase + MPI.uShadow);
			MPI.uUnreserved = (MPI.uTotal - ((uintptr_t)pBaseMemAddress));
		}
		else {
			INITSTATTEXT IST;
			BeginInitText(&IST, "Testing RAM");
			if(!EndInitText(&IST, this->TestPhysical()))
			{
				return false;
			}
		}
	}

	//The addresses from here up are used for the heap of programs.
	if(MPI.uTotal > PROGRAM_HEAP_ADDRESS)
	{
		MPI.uTotal = PROGRAM_HEAP_ADDRESS;
		MPI.uUnreserved = (MPI.uTotal - ((uintptr_t)pBaseMemAddress));
	}

	printf("     (%s)\n", FriendlySize(MPI.uTotal, sText, sizeof(sText), 0));

	//Initialize the global memory manager structure.
	memset(&this->Pages, 0, sizeof(MEMORYMANAGERPAGES));
	Pages.uSize = MEMORY_MANAGER_PAGE_SIZE;
	Pages.uCount = MPI.uUnreserved / Pages.uSize;
	Pages.uBaseAddress = (uintptr_t)pBaseMemAddress;
	Pages.uAttribs = (byte *)Pages.uBaseAddress;
	Pages.uManagerPages = ((sizeof(byte) * Pages.uCount) / Pages.uSize);
	if(((sizeof(byte) * Pages.uCount) % Pages.uSize) > 0)
	{
		Pages.uManagerPages++;
	}

	//Initialize all of the page attribs to zero.
	memset(Pages.uAttribs, 0, sizeof(byte) * Pages.uCount);

	//Reserve memory for internal use by the manager.
	for(uint uPage = 0; uPage < Pages.uManagerPages; uPage++)
	{
		Pages.uAttribs[uPage] = MEMORY_PAGE_ATTRIB_USED | MEMORY_PAGE_ATTRIB_MANAGER;
		Pages.uUsed++;
	}
	for(uint uSize = 0; uSize < MEMORY_SEARCH_SIZES; uSize++)
	{
		this->uSearchFrom[uSize] = Pages.uManagerPages;
	}

	//Mark the last block in a chain of pages as the "End of Chain".
	Pages.uAttribs[Pages.uManagerPages - 1] |= MEMORY_PAGE_ATTRIB_ENDOFCHAIN;

	//Memory above 4 GB is never used.
	for(uint uRange = 0; pBoot && uRange < pBoot->uMemoryCount; uRange++)
	{
		const BOOTMEMORY *pRange = &pBoot->Memory[uRange];
		if(pRange->uType != BOOT_MEMORY_USABLE && !pRange->uBaseHigh)
		{
			ProtectRange(pRange->uBaseLow, (pRange->uLengthHigh || pRange->uLengthLow > 0xFFFFFFFFu - pRange->uBaseLow)
				? 0xFFFFFFFFu - pRange->uBaseLow : pRange->uLengthLow);
		}
	}

    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *MemoryManager::ProtectRange(uint uStartAddress, uint uLength)
{
	//Only ranges that overlap the managed region [Pages.uBaseAddress, MPI.uTotal) need protecting.
	//Ranges entirely below the base (e.g. low BIOS/video memory) are outside the manager's domain.
	uint uEndAddress = uStartAddress + uLength;
	if((uStartAddress < MPI.uTotal) && (uEndAddress > Pages.uBaseAddress))
	{
		BSOD("Memory protection is not implemented!");
	}

	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Free allocated RAM.
*/
bool MemoryManager::Free(void *pAddress)
{
	//Check the address is at or above the base BEFORE subtracting, otherwise the
	//unsigned subtraction wraps and the "uPage < 0" test below can never be true.
	if(((uintptr_t)pAddress) < Pages.uBaseAddress)
	{
		BSOD("Attempt to free sub-base memory page!");
	}

	uint uPage = (((uintptr_t)pAddress) - Pages.uBaseAddress) / Pages.uSize;
	if(uPage >= Pages.uCount)
	{
		BSOD("Attempt to free memory above the last page!");
	}

	//Perform a few basic checks and basic memory protection.
	if(!(Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_USED))
	{
		BSOD("Attempt to free unused memory page!");
	}
	else if((Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_MANAGER))
	{
		BSOD("Attempt to free memory manager page!");
	}
	else if((Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_HARDWARE))
	{
		BSOD("Attempt to free reserved hardware memory page!");
	}
	else if((Pages.uAttribs[uPage] &MEMORY_PAGE_ATTRIB_POTECTED))
	{
		BSOD("Attempt to free protected memory page!");
	}
	else if(uPage > 0
		&& (Pages.uAttribs[uPage - 1] &MEMORY_PAGE_ATTRIB_USED)
		&& !(Pages.uAttribs[uPage - 1] &MEMORY_PAGE_ATTRIB_ENDOFCHAIN))
	{
		BSOD("Attempt to free non-root memory page in page chain!");
	}

	//2^n free pages in a row that did not exist before have one of these pages in them, so they start less than 2^n below.
	for(uint uSize = 0; uSize < MEMORY_SEARCH_SIZES; uSize++)
	{
		const uint uLowest = (uPage - Pages.uManagerPages > (1u << uSize)) ? uPage - (1u << uSize) : Pages.uManagerPages;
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
			return true;
		}
		Pages.uAttribs[uPage] = 0;
	}

	return false;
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

	//Check the address against the base BEFORE subtracting, so a sub-base pointer
	//hits this BSOD instead of wrapping around in the unsigned subtraction below.
	if((uintptr_t)pAddress < Pages.uBaseAddress)
	{
		BSOD("Attempt to realloc sub-base memory page!");
	}

	uint uFirstPage = (((uintptr_t)pAddress) - Pages.uBaseAddress) / Pages.uSize;
	uint uLastPage = uFirstPage;
	if(uFirstPage >= Pages.uCount)
	{
		BSOD("Attempt to realloc memory above the last page!");
	}

	//Perform a few basic checks and basic memory protection.
	if(!(Pages.uAttribs[uFirstPage] &MEMORY_PAGE_ATTRIB_USED))
	{
		BSOD("Attempt to realloc unused memory page!");
	}
	else if((Pages.uAttribs[uFirstPage] &MEMORY_PAGE_ATTRIB_MANAGER))
	{
		BSOD("Attempt to realloc memory manager page!");
	}
	else if((Pages.uAttribs[uFirstPage] &MEMORY_PAGE_ATTRIB_HARDWARE))
	{
		BSOD("Attempt to realloc reserved hardware memory page!");
	}
	else if(uFirstPage > 0
		&& (Pages.uAttribs[uFirstPage - 1] &MEMORY_PAGE_ATTRIB_USED)
		&& !(Pages.uAttribs[uFirstPage - 1] &MEMORY_PAGE_ATTRIB_ENDOFCHAIN))
	{
		BSOD("Attempt to realloc non-root memory page in page chain!");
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
		return pAddress; //Nothing to do, currently allocated page count is sufficient.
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
		//We did not find the required number of contiguous pages, we have to relocate the memory.

		byte *pNewAddress = (byte *)this->Alloc(uTotalBytes, uAttributes);
		if(pNewAddress)
		{
			//Move our data from the old pages to the new pages.
			memcpy(pNewAddress, pAddress, ((uLastPage - uFirstPage) + 1) * Pages.uSize);
			this->Free(pAddress); //Free the old pages.
			return pNewAddress; //Return the new address.
		}
		else{
			return NULL; //Failed to find a large enough block of pages. The old address is still valid.
		}
	}

	return pAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Finds the lowest uRequired free pages in a row, of which the first is a multiple of uAlignment. Returns Pages.uCount
		if there are none.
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
	const uint uFirst = this->FindFree(uPagesRequired, 1);
	if(uFirst >= Pages.uCount)
	{
		return NULL; //Insufficient memory or contiguous pages.
	}

	//Reserve the memory pages. The last page in the block is not chained to the next page.
	for(uint uOffset = 0; uOffset < uPagesRequired; uOffset++)
	{
		Pages.uAttribs[uFirst + uOffset] = MEMORY_PAGE_ATTRIB_USED | uAttributes;
	}
	Pages.uAttribs[uFirst + uPagesRequired - 1] |= MEMORY_PAGE_ATTRIB_ENDOFCHAIN;
	Pages.uUsed += uPagesRequired;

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
	if(uElementSize > 0 && uElementCount > 0xFFFFFFFFu / uElementSize)
	{
		return NULL; //More than 4 GB, the product would not fit.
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

	const uint uFirstStep = (Pages.uManagerPages + uStep - 1) / uStep;
	const uint uSteps = (Pages.uCount / uStep) - uFirstStep;

	static uint uNextStep = 0; //Continue after the last page, searching from the start every time is very slow.

	for(uint uSearched = 0; uSearched < uSteps; uSearched++)
	{
		uint uFirst = (uFirstStep + uNextStep) * uStep;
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

			void *pPage = ((byte *)Pages.uBaseAddress) + (uFirst * Pages.uSize);
			memset(pPage, 0, MEMORY_PAGE_SIZE);
			return pPage;
		}
	}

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
	const uint uFirst = this->FindFree(uRequired, uStep);
	if(uFirst >= Pages.uCount)
	{
		return NULL; //Insufficient memory or contiguous pages.
	}

	for(uint uOffset = 0; uOffset < uRequired; uOffset++)
	{
		const bool bLast = (uOffset % uStep) == uStep - 1;
		Pages.uAttribs[uFirst + uOffset] = MEMORY_PAGE_ATTRIB_USED | uAttributes | (bLast ? MEMORY_PAGE_ATTRIB_ENDOFCHAIN : 0);
	}
	Pages.uUsed += uRequired;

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
	char sText[64];
    const char sStatChars[5] = {'/', '-', '\\', '|', '\0'};

    ushort iStatChar = 0;
	uint uStatTick = ONEMEGABYTE * 10;
    uint uStatCount = uStatTick;

    INITSTATTEXT IST;
    BeginInitText(&IST, "Upper Memory Limit");

    uint iAddr = 0;

    for(iAddr = 0; iAddr < MAX_MEMORY; iAddr++)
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

    printf("     (%s)\n", FriendlySize(iAddr, sText, sizeof(sText), 2));

    EndInitText(&IST, true);

    return iAddr;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Do not call after user space memory is being used
		This function will clear data stored in RAM.
*/
bool MemoryManager::TestPhysical(void)
{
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
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

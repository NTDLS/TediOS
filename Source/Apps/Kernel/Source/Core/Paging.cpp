////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAGING_CPP_
#define _PAGING_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paging, protects the memory of the kernel from processes, and processes from each other. See Paging.H.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Efi.h"
#include "Paging.H"
#include "MemoryManager.h"
#include "Smp.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PAGE_PRESENT		0x001u
#define PAGE_WRITABLE		0x002u
#define PAGE_USER			0x004u //Processes have access.
#define PAGE_WRITE_THROUGH	0x008u
#define PAGE_NO_CACHE		0x010u
#define PAGE_WRITE_COMBINING	PAGE_WRITE_THROUGH	//Without PAGE_NO_CACHE, see Processor::EnableWriteCombining().
#define PAGE_LARGE			0x080u //In the third level: a page of 2 MB, not a table.
#define PAGE_SHARED			0x200u //For us, the processor ignores it: the page belongs to a library, and not to the process.
#define PAGE_TABLE			(PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) //The last level decides who has access.
#define PAGE_ADDRESS_MASK	0x000FFFFFFFFFF000ull

#define ENTRIES_PER_TABLE	512u
#define TABLE_SPAN			(ENTRIES_PER_TABLE * MEMORY_PAGE_SIZE) //2 MB, what a table of the last level covers.
#define FIRST_LEVEL_SHIFT	39		//The bits of an address from here up are the entry in the first table.
#define PAGE_SHIFT			12
#define LEVEL_BITS			9
#define SPACE_BITS			47		//Processes can only have addresses below 128 TB.

//Memory that a process can not use up, so that the kernel can keep working.
#define KERNEL_RESERVE		ONEMEGABYTE

#define PROCESS_ENTRY		(PROCESS_IMAGE_ADDRESS >> FIRST_LEVEL_SHIFT) //In the first table. Has everything of the process.
#define PROCESS_TABLES		16u		//At most, for a process that starts. Only for the check if there is enough memory.

#if PROCESS_ENTRY < 1 || PROCESS_ENTRY != ((PROCESS_WINDOWS_LIMIT - 1) >> FIRST_LEVEL_SHIFT) || PROCESS_WINDOWS_LIMIT % (1ull << FIRST_LEVEL_SHIFT)
	#error "A process must have an entry of the first table for itself: the kernel has nothing in it."
#endif

#if PROCESS_LIBRARY_LIMIT - PROCESS_IMAGE_ADDRESS >= 0x80000000ull
	#error "Code can only reach what is at most 2 GB away, so the applications and libraries stay together."
#endif

/*
	The page tables of a process are only changed with its lock (PROCESS::Lock), or by the thread that makes or frees the process. The ones of the devices
		are only changed when the kernel starts, and with gDisplayLock. Checking the pointers of a process reads them without a lock. That works because:
		- an entry is written at once, and a new table is clear before the entry that points to it is written;
		- the tables of a process are only freed after its last thread has ended;
		- the pages of a process only go away in two places. Paging_GrowHeap() takes back what it could not finish, and *pHeapEnd, which
			IsProcessRange() checks, never had that. Paging_UnmapShared() has the storage lock and those of the network if the process has other threads, see
			SysCall.cpp, so no such call is running then. Any other call that uses the memory after that has a page fault, which ends the process,
			see HandleFault() in ISR.cpp.
*/
static PAGEENTRY *pKernelSpace = NULL; //The first table.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FlushTLB(void)
{
	uintptr_t uDirectory;
	__asm__ __volatile__ ("mov %%cr3, %0; mov %0, %%cr3" : "=r" (uDirectory) : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The table that an entry points to.
static PAGEENTRY *TableOf(PAGEENTRY uEntry)
{
	return (PAGEENTRY *)PhysicalToPointer(uEntry & PAGE_ADDRESS_MASK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns the entry of an address in the table of a level: PAGE_SHIFT for a page, PAGE_SHIFT + LEVEL_BITS for 2 MB. Returns
//	NULL if a table on the way there is missing, or there is no memory to create it, or the address is in a large page.
static PAGEENTRY *GetLevelEntry(PAGEENTRY *pSpace, uintptr_t uAddress, uint uLevelShift, bool bCreate)
{
	PAGEENTRY *pTable = pSpace;
	for(uint uShift = FIRST_LEVEL_SHIFT; uShift > uLevelShift; uShift -= LEVEL_BITS)
	{
		PAGEENTRY *pEntry = &pTable[(uAddress >> uShift) % ENTRIES_PER_TABLE];
		if(!(*pEntry & PAGE_PRESENT))
		{
			PAGEENTRY *pNewTable = bCreate ? (PAGEENTRY *)Mem->AllocPage(0) : NULL;
			if(!pNewTable)
			{
				return NULL;
			}
			*pEntry = PointerToPhysical(pNewTable) | PAGE_TABLE;
		}
		else if(*pEntry & PAGE_LARGE)
		{
			return NULL;
		}
		pTable = TableOf(*pEntry);
	}
	return &pTable[(uAddress >> uLevelShift) % ENTRIES_PER_TABLE];
}

//The entry of one page.
static PAGEENTRY *GetEntry(PAGEENTRY *pSpace, uintptr_t uAddress, bool bCreate)
{
	return GetLevelEntry(pSpace, uAddress, PAGE_SHIFT, bCreate);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is all of it memory, so that one large page can be used?
static bool IsLargeMemory(uintptr_t uAddress)
{
	for(uint uPage = 0; uPage < ENTRIES_PER_TABLE; uPage++)
	{
		if(!Mem->IsMemory(uAddress + (uPage * MEMORY_PAGE_SIZE)))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_Install(BootStatusMsg bootStatusMsg)
{
	if(!(pKernelSpace = (PAGEENTRY *)Mem->AllocPage(0)))
	{
	    bootStatusMsg(BMS_FAIL, "Not enough memory for the top page table of the kernel.");
		return false;
	}

	//MemoryManager keeps the physical memory below PROCESS_IMAGE_ADDRESS. Large pages where they fit, but not at the start:
	//	the first page stays away, and the first 2 MB have the memory of the old video modes and the BIOS.
	const uintptr_t uEnd = Mem->EndAddress();
	for(uintptr_t uAddress = MEMORY_PAGE_SIZE; uAddress < uEnd; )
	{
		const bool bLarge = (uAddress % TABLE_SPAN) == 0 && IsLargeMemory(uAddress);
		if(!bLarge && !Mem->IsMemory(uAddress))
		{
			uAddress += MEMORY_PAGE_SIZE; //The hole for the devices.
			continue;
		}
		PAGEENTRY *pEntry = GetLevelEntry(pKernelSpace, uAddress, bLarge ? PAGE_SHIFT + LEVEL_BITS : PAGE_SHIFT, true);
		if(!pEntry)
		{
		    bootStatusMsg(BMS_FAIL, "Not enough memory for the page tables of the physical memory.");
			return false;
		}
		*pEntry = uAddress | PAGE_PRESENT | PAGE_WRITABLE | (bLarge ? PAGE_LARGE : 0);
		uAddress += bLarge ? TABLE_SPAN : MEMORY_PAGE_SIZE;
	}

	//The tables of the devices exist from the start, so that every address space shares them.
	for(uintptr_t uAddress = DEVICE_ADDRESS; uAddress < DEVICE_ADDRESS + DEVICE_MAX_BYTES + TABLE_SPAN; uAddress += TABLE_SPAN)
	{
		if(!GetEntry(pKernelSpace, uAddress, true))
		{
          char sText[96];
          snprintf(sText, sizeof(sText), "Not enough memory for the page tables, mapped up to 0x%llX.", (unsigned long long)uAddress);
          bootStatusMsg(BMS_FAIL, sText);
          return false;
		}
	}

	//The screen of UEFI stays there. It has the same address in the tables of "Start.asm", which were in use until now.
	const BOOTEFI *pEfi = Efi::Info();
	if(pEfi && pEfi->uScreen && !Paging_MapDevice(pEfi->uScreen, pEfi->uScreenLine * pEfi->uScreenHeight))
	{
		bootStatusMsg(BMS_FAIL, "The memory of the screen can not be mapped.");
		return false;
	}
	__asm__ __volatile__ ("movq %0, %%cr3" : : "r" (PointerToPhysical(pKernelSpace)) : "memory");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PAGEENTRY *Paging_KernelSpace(void)
{
	return pKernelSpace;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What processes can get, in bytes.
static ui64 GetFreeMemory(void)
{
	const ui64 uFreeBytes = (Mem->Pages.uCount - Mem->Pages.uHardware - Mem->Pages.uUsed) * Mem->Pages.uSize;
	return (uFreeBytes > KERNEL_RESERVE) ? uFreeBytes - KERNEL_RESERVE : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MapProcessPages(PAGEENTRY *pSpace, uintptr_t uStartAddress, uintptr_t uEndAddress)
{
	for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
	{
		void *pPage = Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS);
		if(!pPage)
		{
			return false;
		}
		PAGEENTRY *pEntry = GetEntry(pSpace, uAddress, true);
		if(!pEntry)
		{
			Mem->Free(pPage);
			return false;
		}
		*pEntry = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PAGEENTRY *Paging_CreateSpace(uint uBytes)
{
	const ui64 uRequired = (ui64)uBytes + PROCESS_STACK_SIZE + (PROCESS_TABLES * MEMORY_PAGE_SIZE);
	if(GetFreeMemory() < uRequired)
	{
		return NULL;
	}

	//The first table of the kernel, so everything else of the kernel is shared.
	PAGEENTRY *pSpace = (PAGEENTRY *)Mem->AllocPage(0);
	if(!pSpace)
	{
		return NULL;
	}
	memcpy(pSpace, pKernelSpace, MEMORY_PAGE_SIZE);

	if(!MapProcessPages(pSpace, PROCESS_LIMIT_ADDRESS - PROCESS_STACK_SIZE, PROCESS_LIMIT_ADDRESS))
	{
		Paging_FreeSpace(pSpace);
		return NULL;
	}
	return pSpace;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_MapImage(PAGEENTRY *pSpace, uintptr_t uAddress, const byte *pMemory, uint uSharedBytes, uint uDataBytes, uint uMemoryBytes)
{
	for(uint uOffset = 0; uOffset < uSharedBytes; uOffset += MEMORY_PAGE_SIZE)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uAddress + uOffset, true);
		if(!pEntry)
		{
			return false;
		}
		*pEntry = PointerToPhysical(pMemory + uOffset) | PAGE_PRESENT | PAGE_USER | PAGE_SHARED;
	}

	if(!MapProcessPages(pSpace, uAddress + uSharedBytes, uAddress + uMemoryBytes))
	{
		return false;
	}
	for(uint uOffset = uSharedBytes; uOffset < uDataBytes; uOffset += MEMORY_PAGE_SIZE)
	{
		//All pages of pMemory are whole, the rest of the last one has zeros.
		memcpy(PhysicalToPointer(*GetEntry(pSpace, uAddress + uOffset, false) & PAGE_ADDRESS_MASK), pMemory + uOffset, MEMORY_PAGE_SIZE);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frees a table and everything under it, but not the pages of libraries. uLevelShift is as in GetLevelEntry().
static void FreeTable(PAGEENTRY *pTable, uint uLevelShift)
{
	for(uint uEntry = 0; uEntry < ENTRIES_PER_TABLE; uEntry++)
	{
		if(!(pTable[uEntry] & PAGE_PRESENT))
		{
			continue;
		}
		if(uLevelShift > PAGE_SHIFT)
		{
			FreeTable(TableOf(pTable[uEntry]), uLevelShift - LEVEL_BITS);
		}
		else if(!(pTable[uEntry] & PAGE_SHARED))
		{
			Mem->Free(PhysicalToPointer(pTable[uEntry] & PAGE_ADDRESS_MASK));
		}
	}
	Mem->Free(pTable);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_FreeSpace(PAGEENTRY *pSpace)
{
	if(pSpace[PROCESS_ENTRY] & PAGE_PRESENT)
	{
		FreeTable(TableOf(pSpace[PROCESS_ENTRY]), FIRST_LEVEL_SHIFT - LEVEL_BITS);
	}
	Mem->Free(pSpace);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsStackRoom(uintptr_t uAddress)
{
	return uAddress >= PROCESS_LIMIT_ADDRESS - PROCESS_STACK_MAX && uAddress < PROCESS_LIMIT_ADDRESS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//From the top down, one page at a time: when the memory runs out, *pStackStart is still where the mapped pages start.
bool Paging_GrowStack(PAGEENTRY *pSpace, uintptr_t *pStackStart, uintptr_t uAddress)
{
	const uintptr_t uLowest = PROCESS_LIMIT_ADDRESS - PROCESS_STACK_MAX + MEMORY_PAGE_SIZE; //The page below it stays unmapped.
	if(uAddress < uLowest || uAddress >= *pStackStart)
	{
		return false;
	}
	const uintptr_t uStart = uAddress - (uAddress % MEMORY_PAGE_SIZE);
	if(((*pStackStart - uStart) / MEMORY_PAGE_SIZE + 4) * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return false;
	}
	while(*pStackStart > uStart)
	{
		if(!MapProcessPages(pSpace, *pStackStart - MEMORY_PAGE_SIZE, *pStackStart))
		{
			return false;
		}
		*pStackStart -= MEMORY_PAGE_SIZE;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Paging_GrowHeap(PAGEENTRY *pSpace, uintptr_t *pHeapEnd, uint uPages)
{
	if(uPages < 1 || uPages > (PROCESS_HEAP_LIMIT - *pHeapEnd) / MEMORY_PAGE_SIZE)
	{
		return 0;
	}

	//With the tables: one for every 2 MB, and what is above them.
	if(((ui64)uPages + uPages / ENTRIES_PER_TABLE + 4) * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return 0;
	}

	const uintptr_t uStartAddress = *pHeapEnd;
	uintptr_t uEndAddress = uStartAddress; //*pHeapEnd only changes when all of it is there.

	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uEndAddress, true);
		void *pPage = pEntry ? Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS) : NULL;
		if(!pPage)
		{
			//Undo, the heap only grows by the full amount. Another thread of the process can have used the pages, although it should not: they are
			//	only free once no CPU remembers them.
			for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
			{
				*GetEntry(pSpace, uAddress, false) &= ~(PAGEENTRY)PAGE_PRESENT;
			}
			FlushTLB();
			Smp::FlushOthers();
			for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
			{
				pEntry = GetEntry(pSpace, uAddress, false);
				Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
				*pEntry = 0;
			}
			return 0;
		}

		*pEntry = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
		uEndAddress += MEMORY_PAGE_SIZE;
	}

	*pHeapEnd = uEndAddress;
	FlushTLB();
	return uStartAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapShared(PAGEENTRY *pSpace, uint uBytes, uintptr_t *pProcessAddress)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(uBytes < 1 || uBytes > PROCESS_WINDOWS_LIMIT - PROCESS_WINDOWS_ADDRESS || uPages * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return NULL;
	}

	//The first place in the address space that is large enough. The tables that are missing are made on the way.
	uintptr_t uStart = PROCESS_WINDOWS_ADDRESS;
	for(uintptr_t uAddress = uStart; uAddress < uStart + (uPages * MEMORY_PAGE_SIZE); uAddress += MEMORY_PAGE_SIZE)
	{
		PAGEENTRY *pEntry = (uAddress < PROCESS_WINDOWS_LIMIT) ? GetEntry(pSpace, uAddress, true) : NULL;
		if(!pEntry)
		{
			return NULL;
		}
		if(*pEntry & PAGE_PRESENT)
		{
			uStart = uAddress + MEMORY_PAGE_SIZE;
		}
	}

	byte *pMemory = (byte *)Mem->AllocPages(uPages, MEMORY_PAGE_ATTRIB_PROCESS);
	if(!pMemory)
	{
		return NULL;
	}
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pSpace, uStart + (uPage * MEMORY_PAGE_SIZE), false)
			= (PointerToPhysical(pMemory) + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	*pProcessAddress = uStart;
	return pMemory; //Nothing was there before, so no CPU can remember an old entry.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_UnmapShared(PAGEENTRY *pSpace, uintptr_t uProcessAddress, uint uBytes)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	const uintptr_t uMemory = *GetEntry(pSpace, uProcessAddress, false) & PAGE_ADDRESS_MASK; //It is contiguous.
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pSpace, uProcessAddress + (uPage * MEMORY_PAGE_SIZE), false) = 0;
	}

	//Other threads of the process can run on other CPUs, which remember the old entries. Only then it can be used again.
	FlushTLB();
	Smp::FlushOthers();
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		Mem->Free(PhysicalToPointer(uMemory + (uPage * MEMORY_PAGE_SIZE)));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapDevice(uintptr_t uPhysicalAddress, uint uBytes)
{
	//The offset in 2 MB is the same as without paging, see Efi::ScreenMemory().
	const uint uOffset = uPhysicalAddress % TABLE_SPAN;
	const uint uEndPage = (uOffset + uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

	if(uBytes < 1 || uBytes > DEVICE_MAX_BYTES || uPhysicalAddress + (uBytes - 1) < uPhysicalAddress)
	{
		return NULL;
	}

	//The tables exist and are shared, see Paging_Install().
	bool bOther = false; //Something else was there, which other CPUs can remember.
	for(uint uPage = uOffset / MEMORY_PAGE_SIZE; uPage < uEndPage; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pKernelSpace, DEVICE_ADDRESS + (uPage * MEMORY_PAGE_SIZE), false);
		const PAGEENTRY uNew = (uPhysicalAddress - uOffset + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_COMBINING;
		bOther |= (*pEntry & PAGE_PRESENT) && (*pEntry & PAGE_ADDRESS_MASK) != (uNew & PAGE_ADDRESS_MASK);
		*pEntry = uNew;
	}

	FlushTLB();
	if(bOther)
	{
		Smp::FlushOthers();
	}
	return (void *)((uintptr_t)DEVICE_ADDRESS + uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapRegisters(uintptr_t uPhysicalAddress)
{
	const uintptr_t uPage = uPhysicalAddress & PAGE_ADDRESS_MASK;
	if(uPage >= REGISTERS_OFFSET || Mem->IsMemory(uPage))
	{
		return NULL; //Memory is there, or the address is too high.
	}
	PAGEENTRY *pEntry = GetEntry(pKernelSpace, (uintptr_t)RegistersToPointer(uPage), true);
	if(!pEntry)
	{
		return NULL;
	}
	*pEntry = uPage | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_THROUGH | PAGE_NO_CACHE;
	FlushTLB();
	return RegistersToPointer(uPhysicalAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsProcessRange(PAGEENTRY *pSpace, uintptr_t uAddress, uintptr_t uBytes, bool bWrite)
{
	const uint uRequired = PAGE_PRESENT | PAGE_USER | (bWrite ? PAGE_WRITABLE : 0);

	uintptr_t uLastAddress = uAddress + (uBytes > 0 ? uBytes - 1 : 0);
	if(uLastAddress < uAddress || (uLastAddress >> SPACE_BITS) != 0)
	{
		return false; //Wraps around the end of memory, or is above what a process can have.
	}

	uintptr_t uPage = uAddress / MEMORY_PAGE_SIZE;
	for(; uPage <= uLastAddress / MEMORY_PAGE_SIZE; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uPage * MEMORY_PAGE_SIZE, false);
		if(!pEntry || (*pEntry & uRequired) != uRequired)
		{
			return false;
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The entry of a page that the process has. NULL if there is none.
static PAGEENTRY *ProcessEntry(PAGEENTRY *pSpace, uintptr_t uAddress)
{
	PAGEENTRY *pEntry = (uAddress >> SPACE_BITS) ? NULL : GetEntry(pSpace, uAddress, false);
	return (pEntry && (*pEntry & PAGE_PRESENT) && (*pEntry & PAGE_USER)) ? pEntry : NULL;
}

//The bytes from the address to the end of its page, at most uBytes.
static uint BytesInPage(uintptr_t uAddress, uint uBytes)
{
	const uint uRest = MEMORY_PAGE_SIZE - (uint)(uAddress % MEMORY_PAGE_SIZE);
	return (uBytes < uRest) ? uBytes : uRest;
}

uint Paging_ReadSpace(PAGEENTRY *pSpace, uintptr_t uAddress, void *pOut, uint uBytes)
{
	uint uDone = 0;
	while(uDone < uBytes)
	{
		const PAGEENTRY *pEntry = ProcessEntry(pSpace, uAddress + uDone);
		if(!pEntry)
		{
			break;
		}
		const uint uPart = BytesInPage(uAddress + uDone, uBytes - uDone);
		memcpy((byte *)pOut + uDone, (const byte *)PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK) + (uAddress + uDone) % MEMORY_PAGE_SIZE, uPart);
		uDone += uPart;
	}
	return uDone;
}

bool Paging_WriteSpace(PAGEENTRY *pSpace, uintptr_t uAddress, const void *pIn, uint uBytes)
{
	bool bFlush = false;
	uint uDone = 0;
	while(uDone < uBytes)
	{
		PAGEENTRY *pEntry = ProcessEntry(pSpace, uAddress + uDone);
		if(!pEntry)
		{
			break;
		}
		if(*pEntry & PAGE_SHARED)
		{
			void *pCopy = (GetFreeMemory() > MEMORY_PAGE_SIZE) ? Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS) : NULL;
			if(!pCopy)
			{
				break;
			}
			memcpy(pCopy, PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK), MEMORY_PAGE_SIZE);
			*pEntry = PointerToPhysical(pCopy) | (*pEntry & ~(PAGE_ADDRESS_MASK | PAGE_SHARED));
			bFlush = true;
		}
		const uint uPart = BytesInPage(uAddress + uDone, uBytes - uDone);
		memcpy((byte *)PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK) + (uAddress + uDone) % MEMORY_PAGE_SIZE, (const byte *)pIn + uDone, uPart);
		uDone += uPart;
	}
	if(bFlush)
	{
		FlushTLB();
		Smp::FlushOthers(); //One that ran the process can remember the old page.
	}
	return uDone == uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Paging_FaultAddress(void)
{
	uintptr_t uAddress;
	__asm__ __volatile__ ("mov %%cr2, %0" : "=r" (uAddress));
	return uAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

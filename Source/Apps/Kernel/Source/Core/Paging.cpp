////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAGING_CPP_
#define _PAGING_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paging, protects the memory of the kernel from programs, and programs from each other. See Paging.H.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Paging.H"
#include "MemoryManager.h"
#include "Smp.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PAGE_PRESENT		0x001u
#define PAGE_WRITABLE		0x002u
#define PAGE_USER			0x004u //Programs have access.
#define PAGE_WRITE_THROUGH	0x008u
#define PAGE_NO_CACHE		0x010u
#define PAGE_WRITE_COMBINING	PAGE_WRITE_THROUGH	//Without PAGE_NO_CACHE, see Processor::EnableWriteCombining().
#define PAGE_LARGE			0x080u //In the third level: a page of 2 MB, not a table.
#define PAGE_TABLE			(PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) //The last level decides who has access.
#define PAGE_ADDRESS_MASK	0x000FFFFFFFFFF000ull

#define ENTRIES_PER_TABLE	512u
#define TABLE_SPAN			(ENTRIES_PER_TABLE * MEMORY_PAGE_SIZE) //2 MB, what a table of the last level covers.
#define DIRECTORY_SPAN		(ENTRIES_PER_TABLE * TABLE_SPAN) //1 GB, a table of the third level.
#define FIRST_LEVEL_SHIFT	39		//The bits of an address from here up are the entry in the first table.
#define PAGE_SHIFT			12
#define LEVEL_BITS			9
#define SPACE_BITS			47		//Programs can only have addresses below 128 TB.

//Memory that a program can not use up, so that the kernel can keep working.
#define KERNEL_RESERVE		ONEMEGABYTE

//Devices can be at any physical address, also where programs have their heap. So they get an address of their own.
#define DEVICE_ADDRESS		PROGRAM_WINDOWS_LIMIT

#define HEAP_DIRECTORY		(PROGRAM_HEAP_ADDRESS / DIRECTORY_SPAN)
#define HEAP_FIRST_TABLE	((PROGRAM_HEAP_ADDRESS % DIRECTORY_SPAN) / TABLE_SPAN)
#define HEAP_TABLES			((PROGRAM_WINDOWS_LIMIT - PROGRAM_HEAP_ADDRESS) / TABLE_SPAN) //With those of the windows.
#define IMAGE_TABLE			(PROGRAM_LOAD_ADDRESS / TABLE_SPAN)

#if PROGRAM_WINDOWS_ADDRESS != PROGRAM_HEAP_LIMIT
	#error "The windows must be right after the heap, Paging_FreeSpace() frees both."
#endif

#if PROGRAM_LOAD_ADDRESS % TABLE_SPAN != 0 || PROGRAM_LIMIT_ADDRESS - PROGRAM_LOAD_ADDRESS != TABLE_SPAN || IMAGE_TABLE >= ENTRIES_PER_TABLE
	#error "The program image must have exactly one page table, in the first GB."
#endif

#if HEAP_DIRECTORY < 1 || HEAP_DIRECTORY != (PROGRAM_WINDOWS_LIMIT - 1) / DIRECTORY_SPAN
	#error "The heap and the windows must be in one GB, and not in the one of the program image."
#endif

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

bool Paging_Install(void)
{
	if(!(pKernelSpace = (PAGEENTRY *)Mem->AllocPage(0)))
	{
		return false;
	}

	//MemoryManager keeps the physical memory below PROGRAM_HEAP_ADDRESS. Large pages where they fit, but not at the start:
	//	the first page stays away, and the first 2 MB have the memory of the old video modes and the BIOS.
	for(uintptr_t uAddress = MEMORY_PAGE_SIZE; uAddress < Mem->MPI.uTotal; )
	{
		const bool bLarge = (uAddress % TABLE_SPAN) == 0 && Mem->MPI.uTotal - uAddress >= TABLE_SPAN;
		PAGEENTRY *pEntry = GetLevelEntry(pKernelSpace, uAddress, bLarge ? PAGE_SHIFT + LEVEL_BITS : PAGE_SHIFT, true);
		if(!pEntry)
		{
			return false;
		}
		*pEntry = uAddress | PAGE_PRESENT | PAGE_WRITABLE | (bLarge ? PAGE_LARGE : 0);
		uAddress += bLarge ? TABLE_SPAN : MEMORY_PAGE_SIZE;
	}

	//The tables of the devices exist from the start, so that every address space shares them.
	for(uintptr_t uAddress = DEVICE_ADDRESS; uAddress < DEVICE_ADDRESS + DEVICE_MAX_BYTES; uAddress += TABLE_SPAN)
	{
		if(!GetEntry(pKernelSpace, uAddress, true))
		{
			return false;
		}
	}

	//Until now, the tables of "Start.asm" were in use.
	__asm__ __volatile__ ("movq %0, %%cr3" : : "r" (PointerToPhysical(pKernelSpace)) : "memory");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PAGEENTRY *Paging_KernelSpace(void)
{
	return pKernelSpace;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint GetFreeMemory(void)
{
	uint uFreeBytes = (Mem->Pages.uCount - Mem->Pages.uUsed) * Mem->Pages.uSize;
	return (uFreeBytes > KERNEL_RESERVE) ? uFreeBytes - KERNEL_RESERVE : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MapProgramPages(PAGEENTRY *pSpace, uintptr_t uStartAddress, uintptr_t uEndAddress)
{
	for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
	{
		void *pPage = Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROGRAM);
		if(!pPage)
		{
			return false;
		}
		*GetEntry(pSpace, uAddress, false) = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PAGEENTRY *Paging_CreateSpace(uintptr_t uImageEndAddress)
{
	if(GetFreeMemory() < PROGRAM_LIMIT_ADDRESS - PROGRAM_LOAD_ADDRESS)
	{
		return NULL;
	}

	//Its own tables: one of the first two levels, two of the third for the GB of the image and of the heap, and one for the
	//	pages of the image.
	PAGEENTRY *pTables[5];
	for(uint uTable = 0; uTable < 5; uTable++)
	{
		if(!(pTables[uTable] = (PAGEENTRY *)Mem->AllocPage(0)))
		{
			while(uTable-- > 0)
			{
				Mem->Free(pTables[uTable]);
			}
			return NULL;
		}
	}
	PAGEENTRY *pSpace = pTables[0];
	PAGEENTRY *pGigabytes = pTables[1];
	PAGEENTRY *pFirstGigabyte = pTables[2];
	PAGEENTRY *pHeapGigabyte = pTables[3];

	//Copies of what the kernel has, so the kernel parts are shared. Where the heap goes, the kernel has nothing.
	const PAGEENTRY *pKernelGigabytes = TableOf(pKernelSpace[0]);
	memcpy(pSpace, pKernelSpace, MEMORY_PAGE_SIZE);
	memcpy(pGigabytes, pKernelGigabytes, MEMORY_PAGE_SIZE);
	memcpy(pFirstGigabyte, TableOf(pKernelGigabytes[0]), MEMORY_PAGE_SIZE);
	memcpy(pHeapGigabyte, TableOf(pKernelGigabytes[HEAP_DIRECTORY]), MEMORY_PAGE_SIZE);
	pSpace[0] = PointerToPhysical(pGigabytes) | PAGE_TABLE;
	pGigabytes[0] = PointerToPhysical(pFirstGigabyte) | PAGE_TABLE;
	pGigabytes[HEAP_DIRECTORY] = PointerToPhysical(pHeapGigabyte) | PAGE_TABLE;

	//The kernel memory under the program goes away in this copy, the program pages take its place.
	pFirstGigabyte[IMAGE_TABLE] = PointerToPhysical(pTables[4]) | PAGE_TABLE;

	if(!MapProgramPages(pSpace, PROGRAM_LOAD_ADDRESS, uImageEndAddress)
		|| !MapProgramPages(pSpace, PROGRAM_LIMIT_ADDRESS - PROGRAM_STACK_SIZE, PROGRAM_LIMIT_ADDRESS))
	{
		Paging_FreeSpace(pSpace);
		return NULL;
	}
	return pSpace;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frees the pages that these table entries point to.
static void FreePages(PAGEENTRY *pEntries, uint uCount)
{
	for(uint uEntry = 0; uEntry < uCount; uEntry++)
	{
		if(pEntries[uEntry] & PAGE_PRESENT)
		{
			Mem->Free(PhysicalToPointer(pEntries[uEntry] & PAGE_ADDRESS_MASK));
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_FreeSpace(PAGEENTRY *pSpace)
{
	PAGEENTRY *pGigabytes = TableOf(pSpace[0]);
	PAGEENTRY *pFirstGigabyte = TableOf(pGigabytes[0]);
	PAGEENTRY *pHeapGigabyte = TableOf(pGigabytes[HEAP_DIRECTORY]);

	PAGEENTRY *pImage = TableOf(pFirstGigabyte[IMAGE_TABLE]);
	FreePages(pImage, ENTRIES_PER_TABLE);
	Mem->Free(pImage);

	PAGEENTRY *pHeap = &pHeapGigabyte[HEAP_FIRST_TABLE];
	for(uint uTable = 0; uTable < HEAP_TABLES; uTable++)
	{
		if(pHeap[uTable] & PAGE_PRESENT)
		{
			FreePages(TableOf(pHeap[uTable]), ENTRIES_PER_TABLE);
		}
	}
	FreePages(pHeap, HEAP_TABLES); //The tables themselves.

	Mem->Free(pHeapGigabyte);
	Mem->Free(pFirstGigabyte);
	Mem->Free(pGigabytes);
	Mem->Free(pSpace);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Paging_GrowHeap(PAGEENTRY *pSpace, uintptr_t *pHeapEnd, uint uPages)
{
	if(uPages < 1 || uPages > (PROGRAM_HEAP_LIMIT - *pHeapEnd) / MEMORY_PAGE_SIZE)
	{
		return 0;
	}

	if(uPages * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return 0;
	}

	const uintptr_t uStartAddress = *pHeapEnd;

	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, *pHeapEnd, true);
		void *pPage = pEntry ? Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROGRAM) : NULL;
		if(!pPage)
		{
			//Undo, the heap only grows by the full amount.
			while(*pHeapEnd > uStartAddress)
			{
				*pHeapEnd -= MEMORY_PAGE_SIZE;
				pEntry = GetEntry(pSpace, *pHeapEnd, false);
				Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
				*pEntry = 0;
			}
			FlushTLB();
			return 0;
		}

		*pEntry = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
		*pHeapEnd += MEMORY_PAGE_SIZE;
	}

	FlushTLB();
	return uStartAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapShared(PAGEENTRY *pSpace, uint uBytes, uintptr_t *pProgramAddress)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(uBytes < 1 || uBytes > PROGRAM_WINDOWS_LIMIT - PROGRAM_WINDOWS_ADDRESS || uPages * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return NULL;
	}

	//The first place in the address space that is large enough. The tables that are missing are made on the way.
	uintptr_t uStart = PROGRAM_WINDOWS_ADDRESS;
	for(uintptr_t uAddress = uStart; uAddress < uStart + (uPages * MEMORY_PAGE_SIZE); uAddress += MEMORY_PAGE_SIZE)
	{
		PAGEENTRY *pEntry = (uAddress < PROGRAM_WINDOWS_LIMIT) ? GetEntry(pSpace, uAddress, true) : NULL;
		if(!pEntry)
		{
			return NULL;
		}
		if(*pEntry & PAGE_PRESENT)
		{
			uStart = uAddress + MEMORY_PAGE_SIZE;
		}
	}

	byte *pMemory = (byte *)Mem->AllocPages(uPages, MEMORY_PAGE_ATTRIB_PROGRAM);
	if(!pMemory)
	{
		return NULL;
	}
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pSpace, uStart + (uPage * MEMORY_PAGE_SIZE), false)
			= (PointerToPhysical(pMemory) + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	*pProgramAddress = uStart;
	return pMemory; //Nothing was there before, so no CPU can remember an old entry.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_UnmapShared(PAGEENTRY *pSpace, uintptr_t uProgramAddress, uint uBytes)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	const uintptr_t uMemory = *GetEntry(pSpace, uProgramAddress, false) & PAGE_ADDRESS_MASK; //It is contiguous.
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pSpace, uProgramAddress + (uPage * MEMORY_PAGE_SIZE), false) = 0;
	}

	//Other threads of the program can run on other CPUs, which remember the old entries. Only then it can be used again.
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
	const uint uOffset = uPhysicalAddress % MEMORY_PAGE_SIZE;
	const uint uPages = (uOffset + uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

	if(uBytes < 1 || uBytes > DEVICE_MAX_BYTES - uOffset || uPhysicalAddress + (uBytes - 1) < uPhysicalAddress)
	{
		return NULL;
	}

	//The tables exist and are shared, see Paging_Install().
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pKernelSpace, DEVICE_ADDRESS + (uPage * MEMORY_PAGE_SIZE), false);
		*pEntry = (uPhysicalAddress - uOffset + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_COMBINING;
	}

	FlushTLB();
	return (void *)((uintptr_t)DEVICE_ADDRESS + uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapRegisters(uintptr_t uPhysicalAddress)
{
	const uintptr_t uPage = uPhysicalAddress & PAGE_ADDRESS_MASK;
	if(uPage < Mem->MPI.uTotal || (uPage >= PROGRAM_HEAP_ADDRESS && uPage < DEVICE_ADDRESS + DEVICE_MAX_BYTES))
	{
		return NULL; //Memory, the heap of programs or the other devices are there.
	}
	PAGEENTRY *pEntry = GetEntry(pKernelSpace, uPage, true);
	if(!pEntry)
	{
		return NULL;
	}
	*pEntry = uPage | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_THROUGH | PAGE_NO_CACHE;
	FlushTLB();
	return PhysicalToPointer(uPhysicalAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsProgramRange(PAGEENTRY *pSpace, uintptr_t uAddress, uintptr_t uBytes)
{
	const uint uRequired = PAGE_PRESENT | PAGE_USER;

	uintptr_t uLastAddress = uAddress + (uBytes > 0 ? uBytes - 1 : 0);
	if(uLastAddress < uAddress || (uLastAddress >> SPACE_BITS) != 0)
	{
		return false; //Wraps around the end of memory, or is above what a program can have.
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

uintptr_t Paging_FaultAddress(void)
{
	uintptr_t uAddress;
	__asm__ __volatile__ ("mov %%cr2, %0" : "=r" (uAddress));
	return uAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

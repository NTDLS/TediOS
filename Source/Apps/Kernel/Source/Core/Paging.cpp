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

#define PAGE_PRESENT		0x001ul
#define PAGE_WRITABLE		0x002ul
#define PAGE_USER			0x004ul //Programs have access.
#define PAGE_WRITE_THROUGH	0x008ul
#define PAGE_NO_CACHE		0x010ul
#define PAGE_WRITE_COMBINING	PAGE_WRITE_THROUGH	//Without PAGE_NO_CACHE, see Processor::EnableWriteCombining().
#define PAGE_ADDRESS_MASK	0xFFFFF000ul

#define ENTRIES_PER_TABLE	1024ul
#define TABLE_SPAN			(ENTRIES_PER_TABLE * MEMORY_PAGE_SIZE) //4 MB.

//Memory that a program can not use up, so that the kernel can keep working.
#define KERNEL_RESERVE		ONEMEGABYTE

//Devices can be at any physical address, also where programs have their heap. So they get an address of their own.
#define DEVICE_ADDRESS		PROGRAM_WINDOWS_LIMIT

#define HEAP_FIRST_TABLE	(PROGRAM_HEAP_ADDRESS / TABLE_SPAN)
#define HEAP_TABLES			((PROGRAM_WINDOWS_LIMIT - PROGRAM_HEAP_ADDRESS) / TABLE_SPAN) //With those of the windows.

#if PROGRAM_WINDOWS_ADDRESS != PROGRAM_HEAP_LIMIT
	#error "The windows must be right after the heap, Paging_FreeSpace() frees both."
#endif

#if PROGRAM_LIMIT_ADDRESS > TABLE_SPAN
	#error "The program image must be in the first page table, the one that each process has a copy of."
#endif

static uint *pKernelDirectory = NULL; //Each entry points to a table, each table entry points to a page.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FlushTLB(void)
{
	uint uDirectory;
	__asm__ __volatile__ ("movl %%cr3, %0; movl %0, %%cr3" : "=r" (uDirectory) : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns the table entry of an address. Returns NULL if there is no table, or no memory to create one.
static uint *GetEntry(uint *pDirectory, uint uAddress, bool bCreate)
{
	uint *pDirectoryEntry = &pDirectory[uAddress / TABLE_SPAN];

	if(!(*pDirectoryEntry & PAGE_PRESENT))
	{
		uint *pNewTable = bCreate ? (uint *)Mem->AllocPage(0) : NULL;
		if(!pNewTable)
		{
			return NULL;
		}
		//The processor combines the flags of both levels, the table entries decide who has access.
		*pDirectoryEntry = ((uint)pNewTable) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}

	uint *pTable = (uint *)(*pDirectoryEntry & PAGE_ADDRESS_MASK);
	return &pTable[(uAddress / MEMORY_PAGE_SIZE) % ENTRIES_PER_TABLE];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_Install(void)
{
	if(!(pKernelDirectory = (uint *)Mem->AllocPage(0)))
	{
		return false;
	}

	//MemoryManager keeps the physical memory below PROGRAM_HEAP_ADDRESS.
	for(uint uAddress = MEMORY_PAGE_SIZE; uAddress < Mem->MPI.uTotal; uAddress += MEMORY_PAGE_SIZE)
	{
		uint *pEntry = GetEntry(pKernelDirectory, uAddress, true);
		if(!pEntry)
		{
			return false;
		}
		*pEntry = uAddress | PAGE_PRESENT | PAGE_WRITABLE;
	}

	//The tables of the devices exist from the start, so that every address space shares them.
	for(uint uAddress = DEVICE_ADDRESS; uAddress < DEVICE_ADDRESS + DEVICE_MAX_BYTES; uAddress += TABLE_SPAN)
	{
		if(!GetEntry(pKernelDirectory, uAddress, true))
		{
			return false;
		}
	}

	__asm__ __volatile__ (
		"movl %0, %%cr3;"
		"movl %%cr0, %%eax;"
		"orl $0x80000000, %%eax;"
		"movl %%eax, %%cr0;"
		"jmp 1f; 1:"
		: : "r" (pKernelDirectory) : "eax", "memory");

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint *Paging_KernelDirectory(void)
{
	return pKernelDirectory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint GetFreeMemory(void)
{
	uint uFreeBytes = (Mem->Pages.uCount - Mem->Pages.uUsed) * Mem->Pages.uSize;
	return (uFreeBytes > KERNEL_RESERVE) ? uFreeBytes - KERNEL_RESERVE : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MapProgramPages(uint *pDirectory, uint uStartAddress, uint uEndAddress)
{
	for(uint uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
	{
		void *pPage = Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROGRAM);
		if(!pPage)
		{
			return false;
		}
		*GetEntry(pDirectory, uAddress, false) = ((uint)pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint *Paging_CreateSpace(uint uImageEndAddress)
{
	if(GetFreeMemory() < PROGRAM_LIMIT_ADDRESS - PROGRAM_LOAD_ADDRESS)
	{
		return NULL;
	}

	uint *pDirectory = (uint *)Mem->AllocPage(0);
	uint *pFirstTable = (uint *)Mem->AllocPage(0);
	if(!pDirectory || !pFirstTable)
	{
		if(pDirectory) Mem->Free(pDirectory);
		if(pFirstTable) Mem->Free(pFirstTable);
		return NULL;
	}

	//The kernel parts are shared. The heap entries are empty in the kernel directory.
	memcpy(pDirectory, pKernelDirectory, MEMORY_PAGE_SIZE);
	memcpy(pFirstTable, (void *)(pKernelDirectory[0] & PAGE_ADDRESS_MASK), MEMORY_PAGE_SIZE);
	pDirectory[0] = ((uint)pFirstTable) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;

	//The kernel memory under the program goes away in this copy, the program pages take its place.
	for(uint uAddress = PROGRAM_LOAD_ADDRESS; uAddress < PROGRAM_LIMIT_ADDRESS; uAddress += MEMORY_PAGE_SIZE)
	{
		*GetEntry(pDirectory, uAddress, false) = 0;
	}

	if(!MapProgramPages(pDirectory, PROGRAM_LOAD_ADDRESS, uImageEndAddress)
		|| !MapProgramPages(pDirectory, PROGRAM_LIMIT_ADDRESS - PROGRAM_STACK_SIZE, PROGRAM_LIMIT_ADDRESS))
	{
		Paging_FreeSpace(pDirectory);
		return NULL;
	}
	return pDirectory;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frees the pages that these table entries point to.
static void FreePages(uint *pEntries, uint uCount)
{
	for(uint uEntry = 0; uEntry < uCount; uEntry++)
	{
		if(pEntries[uEntry] & PAGE_PRESENT)
		{
			Mem->Free((void *)(pEntries[uEntry] & PAGE_ADDRESS_MASK));
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_FreeSpace(uint *pDirectory)
{
	FreePages(GetEntry(pDirectory, PROGRAM_LOAD_ADDRESS, false), (PROGRAM_LIMIT_ADDRESS - PROGRAM_LOAD_ADDRESS) / MEMORY_PAGE_SIZE);
	Mem->Free((void *)(pDirectory[0] & PAGE_ADDRESS_MASK));

	uint *pHeap = &pDirectory[HEAP_FIRST_TABLE];
	for(uint uTable = 0; uTable < HEAP_TABLES; uTable++)
	{
		if(pHeap[uTable] & PAGE_PRESENT)
		{
			FreePages((uint *)(pHeap[uTable] & PAGE_ADDRESS_MASK), ENTRIES_PER_TABLE);
		}
	}
	FreePages(pHeap, HEAP_TABLES); //The tables themselves.
	Mem->Free(pDirectory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Paging_GrowHeap(uint *pDirectory, uint *pHeapEnd, uint uPages)
{
	if(uPages < 1 || uPages > (PROGRAM_HEAP_LIMIT - *pHeapEnd) / MEMORY_PAGE_SIZE)
	{
		return NULL;
	}

	if(uPages * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return NULL;
	}

	const uint uStartAddress = *pHeapEnd;

	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		uint *pEntry = GetEntry(pDirectory, *pHeapEnd, true);
		void *pPage = pEntry ? Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROGRAM) : NULL;
		if(!pPage)
		{
			//Undo, the heap only grows by the full amount.
			while(*pHeapEnd > uStartAddress)
			{
				*pHeapEnd -= MEMORY_PAGE_SIZE;
				pEntry = GetEntry(pDirectory, *pHeapEnd, false);
				Mem->Free((void *)(*pEntry & PAGE_ADDRESS_MASK));
				*pEntry = 0;
			}
			FlushTLB();
			return NULL;
		}

		*pEntry = ((uint)pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
		*pHeapEnd += MEMORY_PAGE_SIZE;
	}

	FlushTLB();
	return uStartAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapShared(uint *pDirectory, uint uBytes, uint *pProgramAddress)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(uBytes < 1 || uBytes > PROGRAM_WINDOWS_LIMIT - PROGRAM_WINDOWS_ADDRESS || uPages * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return NULL;
	}

	//The first place in the address space that is large enough. The tables that are missing are made on the way.
	uint uStart = PROGRAM_WINDOWS_ADDRESS;
	for(uint uAddress = uStart; uAddress < uStart + (uPages * MEMORY_PAGE_SIZE); uAddress += MEMORY_PAGE_SIZE)
	{
		uint *pEntry = (uAddress < PROGRAM_WINDOWS_LIMIT) ? GetEntry(pDirectory, uAddress, true) : NULL;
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
		*GetEntry(pDirectory, uStart + (uPage * MEMORY_PAGE_SIZE), false)
			= ((uint)pMemory + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	*pProgramAddress = uStart;
	return pMemory; //Nothing was there before, so no CPU can remember an old entry.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_UnmapShared(uint *pDirectory, uint uProgramAddress, uint uBytes)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	const uint uMemory = *GetEntry(pDirectory, uProgramAddress, false) & PAGE_ADDRESS_MASK; //It is contiguous.
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pDirectory, uProgramAddress + (uPage * MEMORY_PAGE_SIZE), false) = 0;
	}

	//Other threads of the program can run on other CPUs, which remember the old entries. Only then it can be used again.
	FlushTLB();
	Smp::FlushOthers();
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		Mem->Free((void *)(uMemory + (uPage * MEMORY_PAGE_SIZE)));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapDevice(uint uPhysicalAddress, uint uBytes)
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
		uint *pEntry = GetEntry(pKernelDirectory, DEVICE_ADDRESS + (uPage * MEMORY_PAGE_SIZE), false);
		*pEntry = (uPhysicalAddress - uOffset + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_COMBINING;
	}

	FlushTLB();
	return (void *)(DEVICE_ADDRESS + uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapRegisters(uint uPhysicalAddress)
{
	const uint uPage = uPhysicalAddress & PAGE_ADDRESS_MASK;
	if(uPage < Mem->MPI.uTotal || (uPage >= PROGRAM_HEAP_ADDRESS && uPage < DEVICE_ADDRESS + DEVICE_MAX_BYTES))
	{
		return NULL; //Memory, the heap of programs or the other devices are there.
	}
	uint *pEntry = GetEntry(pKernelDirectory, uPage, true);
	if(!pEntry)
	{
		return NULL;
	}
	*pEntry = uPage | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_THROUGH | PAGE_NO_CACHE;
	FlushTLB();
	return (void *)uPhysicalAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsProgramRange(uint *pDirectory, uint uAddress, uint uBytes)
{
	const uint uRequired = PAGE_PRESENT | PAGE_USER;

	uint uLastAddress = uAddress + (uBytes > 0 ? uBytes - 1 : 0);
	if(uLastAddress < uAddress)
	{
		return false; //Wraps around the end of memory.
	}

	uint uPage = uAddress / MEMORY_PAGE_SIZE;
	for(; uPage <= uLastAddress / MEMORY_PAGE_SIZE; uPage++)
	{
		uint *pEntry = GetEntry(pDirectory, uPage * MEMORY_PAGE_SIZE, false);
		if(!pEntry || (*pEntry & uRequired) != uRequired)
		{
			return false;
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Paging_FaultAddress(void)
{
	uint uAddress;
	__asm__ __volatile__ ("movl %%cr2, %0" : "=r" (uAddress));
	return uAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

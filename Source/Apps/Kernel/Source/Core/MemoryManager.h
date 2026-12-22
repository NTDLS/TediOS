////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MEMORYMANAGER_H_
#define _MEMORYMANAGER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Memory mapping & handing routines.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.h"
#include "../../../../Common/SysCall.H"
#include "../../Source/Core/Startup.h"
#include "BootInfo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define malloc(uBytes) Mem->Alloc(uBytes)
#define calloc(uElementCount, uElementSize) Mem->AllocZ(uElementCount, uElementSize)
#define realloc(pAddress, uTotalBytes) Mem->ReAlloc(pAddress, uTotalBytes)
#define free(pMemory) Mem->Free(pMemory)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ONEKILOBYTE                       1024u
#define ONEMEGABYTE                    1048576u
#define ONEGIGABYTE                 1073741824u

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//BOKS Memory Manager Defines:
#define MEMORY_MANAGER_PAGE_SIZE		128u    //Memory allocation granularity.

#define MEMORY_SEARCH_SIZES				26u     //Powers of two, up to 4 GB of pages. See MemoryManager::FindFree().

#define MEMORY_PAGE_ATTRIB_USED			0x0001u //Pages that are allocated.
#define MEMORY_PAGE_ATTRIB_ENDOFCHAIN	0x0002u //Pages that are the tail of a "chain" of pages.
#define MEMORY_PAGE_ATTRIB_MANAGER		0x0004u //Pages that are used by the memory manager itsself.
#define MEMORY_PAGE_ATTRIB_HARDWARE		0x0010u //Not memory, or the BIOS needs it. Mostly the hole for the devices, below 4 GB.
#define MEMORY_PAGE_ATTRIB_POTECTED		0x0020u
#define MEMORY_PAGE_ATTRIB_PROCESS		0x0040u //Pages that are in use by a process.
#define MEMORY_PAGE_ATTRIB_RESERVED_3	0x0080u //Reserved
#define MEMORY_PAGE_ATTRIB_RESERVED_4	0x0100u //Reserved

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Generic Memory Manager Defines:

#define MAX_MEMORY         PROCESS_IMAGE_ADDRESS // Memory from here up is not used, processes are there.
#define BOOT_MAPPED_MEMORY      0x100000000ull // What can be used before Paging_Install(), see Start.asm.
#define SEARCH_LIMIT                0xC0000000u // SearchForUpperLimit() stops here, devices can be above it.
#define BASE_MEMORY_ADDRESS            4194304u // Base of the manager memory (4 megabyte barrier).
#define SHADOW_RAM                      393216u // 384k Shadow RAM.
#define BIOS_AND_VIDEO_MEMORY_START   0x0a0000u //  (655,360) - BIOS & Video physical memory position on a PC.
#define BIOS_AND_VIDEO_MEMORY_END     0x100000u //(1,048,576) - BIOS & Video physical memory position on a PC.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BASELO 0x15
#define BASEHI 0x16
#define EXTLO  0x17
#define EXTHI  0x18

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern ushort _code; //Imported from the linker script.
extern ushort _bss;  //Imported from the linker script.
extern ushort _end;  //Imported from the linker script.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Memory_Manager_Info {
	byte *uAttribs;		//Array of page attributes.
	uint uUsed;			//The number of pages that have been allocated, without those of uHardware.
	uint uCount;		//The pages from the base to the end of the memory, with the holes in it.
	uint uHardware;		//How many of them are in the holes (MEMORY_PAGE_ATTRIB_HARDWARE).
	uint uManagerPages;	//The number of pages reserved my the memory manager for its internal use.
	size_t uSize;		//Number of bytes in each page.
	uintptr_t uBaseAddress;	//The base address for all allocations.
} MEMORYMANAGERPAGES, *LPMEMORYMANAGERPAGES;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MemoryManager {
public:
	void *Alloc(size_t uBytes);
	void *AllocZ(size_t uElementCount, size_t uElementSize);
	void *ReAlloc(void *pAddress, size_t uTotalBytes);
	bool Free(void *pAddress);

	bool Initialize(BootStatusMsg bootStatusMsg, const BOOTINFO *pBoot);
	bool TestPhysical(void);
	uint SearchForUpperLimit(void);

	void GetStatusInfo(MEMORYSTATUSINFO *pMSI);
	void GetPhysicalInfo(MEMORYPHYSICALINFO *pMPI);
	void GetPageInfo(MEMORYMANAGERPAGES *pMMP);

	void *AllocPage(uint uAttributes);	//Allocates one zeroed and aligned page of MEMORY_PAGE_SIZE bytes, for use with paging.

	//Allocates zeroed pages of MEMORY_PAGE_SIZE bytes, one after the other. Each of them is freed on its own, like the
	//	pages of AllocPage().
	void *AllocPages(uint uPages, uint uAttributes);

	bool IsMemory(uintptr_t uPhysicalAddress) const;	//Or is it a device, or nothing at all?
	uintptr_t EndAddress(void) const;	//Where the last memory ends.

	MEMORYPHYSICALINFO MPI;
	MEMORYMANAGERPAGES Pages;

private:
	int PortByteExch(int iPort);
	void SetRange(ui64 uStart, ui64 uEnd, bool bUsable);
	uint FindFree(uint uRequired, uint uAlignment);
	const char *FreeLocked(void *pAddress);
	const char *GrowLocked(void *pAddress, size_t uTotalBytes, uint uAttributes, size_t *pOldBytes);

	void *Alloc(size_t uBytes, uint uAttributes);
	void *AllocZ(size_t uElementCount, size_t uElementSize, uint uAttributes);
	void *ReAlloc(void *pAddress, size_t uTotalBytes, uint uAttributes);

	byte *pBaseMemAddress;		//Base of system memory.
	byte *pKernelEndAddress;
	uint uSearchFrom[MEMORY_SEARCH_SIZES];	//No 2^n free pages in a row start below uSearchFrom[n].
};

extern MemoryManager gMem;
extern MemoryManager *Mem;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

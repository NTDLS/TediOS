////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAGING_H_
#define _PAGING_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paging, protects the memory of the kernel from processes, and processes from each other.

    Every process has its own address space, with 4 levels of tables of 512 entries each. An entry of the first level is for
        512 GB, of the second for 1 GB, of the third for 2 MB, and of the last for a page of 4 KB. The first table stands for the
        whole address space. An entry of the third level can also be a large page of 2 MB, without a table. The kernel has most of
        its memory like that: the processor remembers only so many pages, and large ones go a longer way.

    What is in an address space:
        - Physical memory is mapped at its own address, for the kernel only. What is not memory is not mapped: PCs with more than
            3 GB have a hole for their devices below 4 GB, and the rest of their memory above that.
        - The first page is not mapped at all, to catch the use of NULL pointers.
        - The application is at PROCESS_IMAGE_ADDRESS, its stack ends at PROCESS_LIMIT_ADDRESS, and its heap is at
            PROCESS_HEAP_ADDRESS. They are backed by any free physical pages. The stack starts with PROCESS_STACK_SIZE, and gets
            more pages when it is used below them, up to PROCESS_STACK_MAX: see Paging_GrowStack(). The page below that is
            never mapped, so a stack that grows too large is caught.
        - The libraries are from PROCESS_LIBRARY_ADDRESS, see Libraries.h. All processes have the same pages of their code, which
            they can not write to, and each has its own pages for the variables.
        - The pixels of the windows of the process are at PROCESS_WINDOWS_ADDRESS. The kernel uses the same memory.
        - The memory of the video card is at DEVICE_ADDRESS, for the kernel only.

    The kernel parts point to the same page tables in every address space, and all of those tables are made at the start, so
        a change to them is seen by every process. Everything of a process is in one entry of the first table, and nothing
        else is, so it has its own tables under that one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../../Source/Core/Startup.h"
#include "BSOD.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef uintptr_t PAGEENTRY; //Of a table of any level.

//Where the kernel has the memory at a physical address, and back. Devices, the BIOS and page tables use physical addresses. Memory
//	is mapped at its own address, so both are the same number. Use these anyway, only they need to know that.
inline void *PhysicalToPointer(uintptr_t uPhysicalAddress) { return (void *)uPhysicalAddress; }
inline uintptr_t PointerToPhysical(const volatile void *pMemory) { return (uintptr_t)pMemory; }

//Devices can be at any physical address, also where processes have their memory. The one of Paging_MapDevice() gets the address after that. Registers are
//	at their own address when that is below the processes, as with nearly all PCs, otherwise that far above it. A processor that has more than 64 TB of addresses
//	does not put devices up there.
#define DEVICE_ADDRESS		PROCESS_WINDOWS_LIMIT
#define REGISTERS_OFFSET	0x400000000000ull	//64 TB.
inline void *RegistersToPointer(uintptr_t uPhysicalAddress)
{
	return (void *)(uPhysicalAddress < PROCESS_IMAGE_ADDRESS ? uPhysicalAddress : uPhysicalAddress + REGISTERS_OFFSET);
}

//For a device that reads and writes memory by itself. Those that we have only take 32 bits, so their memory must be below 4 GB.
//	malloc() gives out the lowest memory first: what a driver takes while the kernel starts always is.
inline uint DeviceAddress(const volatile void *pMemory)
{
	if(PointerToPhysical(pMemory) >> 32)
	{
		BSOD("The memory for a device is above 4 GB!");
	}
	return (uint)PointerToPhysical(pMemory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_Install(BootStatusMsg bootStatusMsg);
PAGEENTRY *Paging_KernelSpace(void);	//For the kernel threads.

//Creates the address space of a new process, with zeroed memory for the stack. The heap starts out empty. Returns NULL if there is not
//	enough memory. uBytes is what Paging_MapImage() will take, without the shared ones.
PAGEENTRY *Paging_CreateSpace(uint uBytes);

//Adds an application or a library. The first uSharedBytes of pMemory are used as they are, and the process can not write to them. It gets a copy of the
//	rest up to uDataBytes, and zeros up to uMemoryBytes. All pages of pMemory must stay until the address space is gone. False if there is not enough
//	memory.
bool Paging_MapImage(PAGEENTRY *pSpace, uintptr_t uAddress, const byte *pMemory, uint uSharedBytes, uint uDataBytes, uint uMemoryBytes);

//Frees an address space and all memory in it. It must not be the one in use.
void Paging_FreeSpace(PAGEENTRY *pSpace);

//Adds zeroed pages to the heap of the address space in use. *pHeapEnd is where the heap ends, and moves. Returns the
//	address of the first new page or 0.
uintptr_t Paging_GrowHeap(PAGEENTRY *pSpace, uintptr_t *pHeapEnd, uint uPages);

//Adds zeroed pages to the stack of the first thread, so that uAddress can be used. *pStackStart is the lowest address of the stack,
//	and moves. False if uAddress is not in the room for the stack, or there is not enough memory.
bool Paging_GrowStack(PAGEENTRY *pSpace, uintptr_t *pStackStart, uintptr_t uAddress);
bool Paging_IsStackRoom(uintptr_t uAddress);	//In the room for the stack, also in the page that is never mapped.

//Memory that a process shares with the kernel, for the pixels of a window. The kernel has it at the address that this
//	returns, where it is contiguous, and the process at *pProcessAddress. Zeroed. NULL if there is not enough memory.
void *Paging_MapShared(PAGEENTRY *pSpace, uint uBytes, uintptr_t *pProcessAddress);
//Takes it away from the process and frees it. What is not taken away is freed with the address space.
void Paging_UnmapShared(PAGEENTRY *pSpace, uintptr_t uProcessAddress, uint uBytes);

//Makes the memory of a device available to the kernel. Returns its address, or NULL if that is not possible. There is only
//	room for one device, so this replaces the previous one. Writing to it is fast, if the processor can combine the writes, but
//	reading is slow: it is meant for the memory of the screen.
#define DEVICE_MAX_BYTES	(64u * 1024u * 1024u)	//A 5K screen. The loader for UEFI (EfiLoader.cpp) has the same limit.
void *Paging_MapDevice(uintptr_t uPhysicalAddress, uint uBytes);

//Makes one page of device registers available to the kernel at RegistersToPointer(), uncached, like the local APIC. Only
//	before the first process: an address space gets the tables that the kernel has when it is created.
void *Paging_MapRegisters(uintptr_t uPhysicalAddress);

//Does the process have access to all of this memory? With bWrite, can it also write there?
bool Paging_IsProcessRange(PAGEENTRY *pSpace, uintptr_t uAddress, uintptr_t uBytes, bool bWrite);

//For a debugger, with the lock of the process. Reading returns how many bytes are there. Writing also works for what the process can not write to: a page that
//	it shares with other processes becomes a copy of its own. False if not all of it is there, or without memory.
uint Paging_ReadSpace(PAGEENTRY *pSpace, uintptr_t uAddress, void *pOut, uint uBytes);
bool Paging_WriteSpace(PAGEENTRY *pSpace, uintptr_t uAddress, const void *pIn, uint uBytes);

//The address that caused the last page fault.
uintptr_t Paging_FaultAddress(void);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

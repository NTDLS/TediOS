////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAGING_H_
#define _PAGING_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paging, protects the memory of the kernel from programs, and programs from each other.

    Every process has its own address space, a page directory:
        - Physical memory is mapped at its own address, for the kernel only.
        - The first page is not mapped at all, to catch the use of NULL pointers.
        - The image and stack of the program are at PROGRAM_LOAD_ADDRESS, and its heap is at PROGRAM_HEAP_ADDRESS.
            Both are backed by any free physical pages. The unused space between the image and the stack is not
            mapped, so a stack that grows too large is caught.
        - The memory of the video card is at DEVICE_ADDRESS, for the kernel only.

    The kernel parts point to the same page tables in every directory, and all of those tables are made at the start, so
        a change to them is seen by every process. The first table holds the program image as well as kernel memory, so
        each process has its own copy of it. The heap tables are its own too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_Install(void);
uint *Paging_KernelDirectory(void);	//For the kernel threads.

//Creates the address space of a new program, with a zeroed image and stack. The heap starts out empty. Returns NULL if
//	there is not enough memory.
uint *Paging_CreateSpace(uint uImageEndAddress);
//Frees an address space and all memory in it. It must not be the one in use.
void Paging_FreeSpace(uint *pDirectory);

//Adds zeroed pages to the heap of the address space in use. *pHeapEnd is where the heap ends, and moves. Returns the
//	address of the first new page or NULL.
uint Paging_GrowHeap(uint *pDirectory, uint *pHeapEnd, uint uPages);

//Makes the memory of a device available to the kernel. Returns its address, or NULL if that is not possible. There is only
//	room for one device, so this replaces the previous one. Writing to it is fast, if the processor can combine the writes, but
//	reading is slow: it is meant for the memory of the screen.
#define DEVICE_MAX_BYTES	(32ul * 1024ul * 1024ul)
void *Paging_MapDevice(uint uPhysicalAddress, uint uBytes);

//Makes one page of device registers available to the kernel at its own address, uncached, like the local APIC. Only
//	before the first program: an address space gets the tables that the kernel has when it is created.
void *Paging_MapRegisters(uint uPhysicalAddress);

//Does the program have access to all of this memory?
bool Paging_IsProgramRange(uint *pDirectory, uint uAddress, uint uBytes);

//The address that caused the last page fault.
uint Paging_FaultAddress(void);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

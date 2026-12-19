////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BIOS_H_
#define _BIOS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Calls the BIOS, which only works in real mode: the video BIOS, and the disk functions for BiosDisks.cpp. Only from
        the first CPU, where all kernel code runs (see Scheduler.h).
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A buffer that the BIOS can reach, for the calls that need one.
#define BIOS_BUFFER_ADDRESS		0x8000ul
#define BIOS_BUFFER_SIZE		0x1000ul

#define BIOS_SEGMENT(uAddress)	((ushort)((uAddress) >> 4))		//For addresses that are a multiple of 16.
#define BIOS_LINEAR(uSegment, uOffset)	((((uint)(uSegment)) << 4) + (uint)(uOffset))

typedef struct _tag_BIOS_Registers { //Must match "BIOS.asm".
	uint eax;
	uint ebx;
	uint ecx;
	uint edx;
	uint esi;
	uint edi;
	uint ebp;	//Only a result.
	ushort es;
	ushort uFlags;	//Only a result: the flags after the call, see BIOS_FLAG_CARRY.
} BIOSREGS, *LPBIOSREGS;

#define BIOS_FLAG_CARRY			0x0001	//Most functions set it when they failed.

#define BIOS_INT_VIDEO			0x10
#define BIOS_INT_DISK			0x13

//Calls the interrupt with these registers, and replaces them with the results. DS is 0 during the call. Blocks all
//	device interrupts in the meantime: for functions that do not wait for anything, like those of the video BIOS.
void CallBIOS(byte uInterrupt, BIOSREGS *pRegs);

//The same, but the BIOS gets the interrupt controller and the timer back as it set them up: its timer interrupt at
//	18.2 times a second, which it needs to wait for disks, and the IRQs in uIrqs (a bit for each, like 1 << 14). Those
//	must not be IRQs that a driver of TediOS uses, or it misses them. The time of GetTickCount() keeps going.
void CallBIOSWithTimer(byte uInterrupt, BIOSREGS *pRegs, ushort uIrqs);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

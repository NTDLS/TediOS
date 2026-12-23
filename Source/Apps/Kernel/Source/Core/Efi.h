////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_EFI_H_
#define _KERNEL_EFI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A PC that has started with UEFI has no BIOS: nothing can be called in real mode, the area where it keeps its data has other things in it, and
        there is no text mode. What the kernel needs to know instead comes from the loader (Images/Source/EfiLoader.cpp) in a BOOTEFI.

    The firmware itself is gone by then, except for a few functions. The kernel only uses the one that restarts or turns off the PC, when nothing
        else does.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "BootInfo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Efi {
	//The first thing that the kernel does. Also makes the screen available at ScreenMemory(), in the page tables of Start.asm.
	void Initialize(const BOOTINFO *pBoot);

	const BOOTEFI *Info(void);	//NULL if the PC has started with a BIOS.
	byte *ScreenMemory(void);	//The first pixel. The address stays the same after Paging_Install(). NULL if there is no screen.

	//Asks the firmware to restart the PC or to turn it off. Only returns when it is not possible. Interrupts must be off, and the other CPUs stopped.
	void Reset(bool bPowerOff);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IDE_H_
#define _IDE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What ATADisks and CDDrive share of the two IDE channels: their interrupts, waiting for a drive, and bus master DMA.

    A drive interrupts (IRQ 14 for the first channel, 15 for the second) when it has data, or is done. Wait() spins for
        a few microseconds, because many steps are that quick, then lets other threads run until the interrupt comes.
        Where a thread can not wait (during the start, or not on the first CPU) it spins until the drive is ready. A
        channel that never interrupts is polled, with short sleeps.
    With bus master DMA the controller copies the data itself, and the CPU is free until the interrupt. It copies to and
        from one buffer of 64 KB in the kernel, which is enough for 128 sectors. Only one thread uses a disk at a time
        (gStorageLock), so one buffer serves both channels.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IDE_CHANNELS		2
#define IDE_DMA_BYTES		65536u
#define IDE_DMA_SECTORS		(IDE_DMA_BYTES / 512)

namespace IDE {
	void Initialize(BootStatusMsg bootStatusMsg); //Before the first command to a drive.

	//Waits until the drive on uBase is no longer busy and any bit of uMask is set in its status, 0 for any status.
	//	False if that took longer than uTimeout milliseconds.
	bool Wait(ushort uBase, uchar uMask, uint uTimeout);

	bool HasDma(uint uChannel);
	byte *DmaBuffer(void); //IDE_DMA_BYTES.
	//With every register but the command already set: runs a DMA command over the first uBytes of DmaBuffer(), from the
	//	drive to memory or back, and waits until it is done. False if it failed.
	bool DmaCommand(uint uChannel, uchar uCommand, bool bToDrive, uint uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

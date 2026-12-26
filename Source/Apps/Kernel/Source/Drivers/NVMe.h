////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NVME_H_
#define _NVME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for NVMe disks: those in an M.2 slot or on a PCI Express card. There is one standard for all of them, so this one driver has the
        disks of every brand. ATADisks makes them look like any other disk.

    A controller can have several disks, which NVMe calls namespaces. Nearly all have one.

    The controller interrupts with messages to a CPU (MSI-X or MSI). Where it can not do that, it uses its interrupt line if no other driver has
        it, and is polled otherwise. Only one thread uses a disk at a time (gStorageLock), so each controller has one command, and one buffer
        serves all of them.

    The BIOS uses the same controllers. It can not do that anymore after Initialize(), so BiosDisks reads what it needs before that.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NVME_DISKS				16			//Over all controllers.
#define NVME_BUFFER_BYTES		131072u		//The most that one command moves.

namespace NVMe {
	void Initialize(BootStatusMsg bootStatusMsg);		//Finds the controllers and their disks. They are polled at first.
	void StartInterrupts(BootStatusMsg bootStatusMsg);	//After Smp::Start(), and the last of the drivers that use an IRQ.

	uint DiskCount(void);
	const ATADISKINFO *Info(uint uDisk);

	//Any number of sectors. Reads to pOut, or writes from pIn, or writes zeros if both are NULL.
	bool Transfer(uint uDisk, uint uSector, uint uCount, byte *pOut, const byte *pIn);
	bool Flush(uint uDisk);								//The disk writes what it has in its own cache.
	//Before the PC restarts or is turned off, after Flush(): the controllers get ready to lose their power. They can not be used anymore.
	void Stop(void);

	//For BiosDisks: is this PCI device a controller that is used here? And is there a disk that can not be used?
	bool HasController(uint uBus, uint uDevice, uint uFunction);
	bool IsBroken(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

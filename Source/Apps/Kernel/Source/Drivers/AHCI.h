////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _AHCI_H_
#define _AHCI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SATA disks and CD drives on a controller in AHCI mode, which is what PCs since about 2008 have. ATADisks and CDDrive use this, so all
        others see them like those on IDE. A "port" here is one with a device, counted over all controllers.

    The controller reads commands from memory, copies the data itself, and interrupts when it is done. For the interrupts it sends a message
        to a CPU (MSI). Where it can not do that, it uses its interrupt line if no other driver has it, and is polled otherwise. Only one thread
        uses a disk at a time (gStorageLock), so each port has one command, and one buffer serves all ports.

    The BIOS uses the same controller for its own disk functions. They do not work anymore after Initialize(): BiosDisks reads what it needs
        before that, and leaves out the disks of the controllers that are used here.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define AHCI_BUFFER_BYTES		131072u		//The most that one command moves.
#define AHCI_IDENTIFY_WORDS		256

namespace AHCI {
	void Initialize(BootStatusMsg bootStatusMsg);	//Finds the controllers and what is connected to them. They are polled at first.
	void StartInterrupts(BootStatusMsg bootStatusMsg);	//After Smp::Start(), and the last of the drivers that use an IRQ.

	uint PortCount(void);
	bool IsCDDrive(uint uPort);						//Otherwise it is a disk.
	const ushort *Identity(uint uPort);				//AHCI_IDENTIFY_WORDS, what the device says about itself.

	//Any number of sectors. Reads to pOut, or writes from pIn, or writes zeros if both are NULL.
	bool Transfer(uint uPort, uint uSector, uint uCount, byte *pOut, const byte *pIn);
	bool Command(uint uPort, byte uCommand, uint uTimeout);		//One without data. uTimeout is in milliseconds.
	//For a CD drive: a packet of 12 bytes, and up to AHCI_BUFFER_BYTES that it sends back.
	bool Packet(uint uPort, const byte *pPacket, void *pOut, uint uBytes);

	//For BiosDisks: is this PCI device a controller that is used here? And is there a device that did not answer?
	bool HasController(uint uBus, uint uDevice, uint uFunction);
	bool HasBrokenPort(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

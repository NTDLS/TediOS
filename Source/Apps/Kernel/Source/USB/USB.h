////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USB_H_
#define _USB_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    USB: keyboards, mice, hubs and disks, on all four kinds of controllers. See "Documentation/Kernel/USB.md".

    Until a controller is started here, the BIOS has it: it makes USB keyboards and mice look like PS/2 ones, and reads USB disks. It can do neither
        after that. So BiosDisks reads what it needs before Initialize(), and the disks are used by UsbDisks.cpp then.

    The files:
        - USB.cpp       Finds the controllers, and the devices on their ports. One thread does that, also when something is plugged in later.
        - Hub.cpp       The ports of hubs.
        - XHCI.cpp, EHCI.cpp, OHCI.cpp and UHCI.cpp: the controllers. UsbHost.h is what the others see of them.
        - UsbInput.cpp  Keyboards and mice. They go on to Keyboard.cpp and Mouse.cpp, like those on PS/2.
        - UsbDisks.cpp  Disks. ATADisks has them as channels after those of SATA and NVMe, so all others see them like any other disk.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace USB {
	//Finds the controllers. A thread takes them from the BIOS and looks for devices, while the kernel goes on. They are polled at first.
	void Initialize(BootStatusMsg bootStatusMsg);
	//Until uDisks USB disks are there. Returns early when all devices are known and it is unlikely that there will be more.
	void WaitForDisks(uint uDisks);
	void WaitForBootDisk(uint uUid);	//The same for the disk with this number, SUPERBLOCK.uUID. UEFI does not say how many disks there are.
	void StartInterrupts(BootStatusMsg bootStatusMsg);	//After Smp::Start(), and the last of the drivers that use an IRQ.

	uint ControllerCount(void);
	bool HasController(uint uBus, uint uDevice, uint uFunction);	//Is this PCI device a controller that is used here?
	bool IsBroken(void);	//Is there a controller, device or disk that could not be started?
	void Poll(void);		//Looks for what the devices have sent. For where interrupts are off.
	void Wake(void);		//The thread has something to do. Also from interrupt handlers.
	void Stop(void);		//Before the PC restarts or is turned off: the controllers do nothing anymore.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

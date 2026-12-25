////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DRIVER_H_
#define _DRIVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    For the drivers in Source/Drivers: everything of the kernel that they can use, and what the file of a driver has in it. See
        Documentation/Kernel/Drivers.md.

    A driver is a file in System\Drivers, like "E1000.bxd". It is an ordinary ELF file like a library, but it becomes a part of the kernel: it can call
        every function in the headers of the kernel that is not static. It has two things:

            static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Realtek 8139", DRIVERKIND_NETWORK, {
                { DRIVERBUS_PCI, { 0x10EC, 0x8139 } }
            }};

            bool StartDriver(DRIVERSTART *pStart)
            {
                ...
            }

    The kernel reads the note without loading the driver. Only when the PC has one of the devices, the driver is loaded and StartDriver() is called.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Elf.h"
#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/SysCall.H"
#include "../../../../Common/sprintf.H"

#include "IRQ.H"
#include "Locks.h"
#include "MemoryManager.h"
#include "Paging.H"
#include "Ports.h"
#include "Scheduler.h"
#include "Smp.h"

#include "../Drivers/Mouse.h"
#include "../Drivers/PCI.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../HyperV/VMBus.h"
#include "../Network/NetDevice.h"
#include "../Network/NetStack.h"
#include "../Network/Network.h"
#include "../Sound/SoundDevice.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where a device is. The drivers for all devices of one bus are tried before those for the next.
#define DRIVERBUS_VMBUS			1		//uId is the GUID of a device of Hyper-V, see VMBUSSERVICE::uType.
#define DRIVERBUS_PCI			2		//uId is the vendor and the device.
#define DRIVERBUS_PCI_CLASS		3		//uId is the class and the subclass: every device that works in the way of a standard.
#define DRIVERBUS_ISA			4		//Nobody knows whether it is there, so the driver has to look. Only if there is no other device of its kind.

typedef struct _tag_Driver_Device {
	uint uBus;							//DRIVERBUS_*, 0 after the last one.
	uint uId[4];
} DRIVERDEVICE;

#define DRIVER_MAX_DEVICES		80

//The note of ELFNOTE_TEDIOS and ELFNOTE_DRIVER.
typedef struct _tag_Driver_Note {
	ELFNOTE Note;
	char sOwner[8];
	char sTitle[DRIVER_TITLE_SIZE];		//For people.
	uint uKind;							//DRIVERKIND_*
	DRIVERDEVICE Devices[DRIVER_MAX_DEVICES];
} DRIVERNOTE;

#define DRIVER_HEADER	{ sizeof(ELFNOTE_TEDIOS), sizeof(DRIVERNOTE) - sizeof(ELFNOTE) - 8, ELFNOTE_DRIVER }, ELFNOTE_TEDIOS
#define DRIVER_NOTE		__attribute__((section(".note.tedios"), aligned(4), used))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What a mouse driver of a virtual machine can do, when the machine knows where the pointer is.
typedef struct _tag_Mouse_Host {
	//Where the mouse is now, from 0 to MOUSE_MAX_POSITION. False if only movements come. With gInputLock.
	bool (*GetPosition)(uint *pX, uint *pY);
	void (*SetWanted)(bool bWanted);	//False while a process has captured the mouse: it needs movements. Not with gInputLock.
} MOUSEHOST;

typedef struct _tag_Driver_Start {
	const PCIDEVICE *pPci;				//The device. NULL if it is not on PCI.
	//The one for the kind of driver is there, with zeros. The driver fills it.
	NETDEVICE *pNetwork;
	SOUNDDEVICE *pSound;
	MOUSEHOST *pMouse;
} DRIVERSTART;

//Each driver has this function. It returns true if the device works. After false, it is called again if there is another device for the driver. The
//	memory of the driver is never freed: an interrupt or the device may still use it. It runs while the kernel starts, before the first process, and can
//	wait.
extern "C" bool StartDriver(DRIVERSTART *pStart);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

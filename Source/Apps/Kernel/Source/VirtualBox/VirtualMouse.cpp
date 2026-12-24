////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VIRTUALMOUSE_CPP_
#define _VIRTUALMOUSE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    "Mouse integration" of VirtualBox. The PS/2 mouse of a virtual machine only knows movements, so VirtualBox has to keep the pointer of Windows
        in its window. It does not when the system asks a PCI device, the "VMMDev", for the position of that pointer.

    The device takes requests: a structure in memory, whose physical address is written to an I/O port. When the write is done, so is the
        request. It interrupts when there are events, and says so in its memory.

    Only the position comes from here. The buttons and the wheel still come from the PS/2 mouse, which sends no movements then. The device has the position
        before the PS/2 mouse has the button, so Mouse::HandlePacket() asks for it: a click is always where the pointer is.

    A game that captures the mouse needs movements, which have no end at the edge of a window. Until it is done, the device is told that we do
        not want positions, and VirtualBox captures the mouse after a click in the window, see Mouse::Capture().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VirtualMouse.h"

#include "../Core/IRQ.H"
#include "../Core/Paging.H"
#include "../Core/Ports.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PCI.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VIRTUALBOX_VENDOR		0x80EE
#define VIRTUALBOX_DEVICE		0xCAFE

//The kinds of requests:
#define REQUEST_GET_MOUSE		1
#define REQUEST_SET_MOUSE		2
#define REQUEST_ACKNOWLEDGE		41			//Answers which events there were, and ends the interrupt.
#define REQUEST_EVENT_FILTER	42			//Which events interrupt.
#define REQUEST_GUEST_INFO		50			//Who we are. The device refuses the others before this one.

#define REQUEST_VERSION			0x10001		//Of the structure.
#define INTERFACE_VERSION		0x10004		//Of the device.
#define GUEST_OTHER_64			0x100		//Another system, with 64 bits.

//In MOUSEREQUEST.uFeatures:
#define MOUSE_WE_WANT			0x01		//We can use positions.
#define MOUSE_HOST_SENDS		0x02		//VirtualBox has them.
#define MOUSE_WITH_EVENTS		0x10		//We use EVENT_POSITION. Without it, the PS/2 mouse sends small movements instead.

#define EVENT_MOUSE_CHANGED		0x001		//uFeatures are different.
#define EVENT_POSITION			0x200

#define POSITION_SHIFT			1			//From 0 to 65535, to MOUSE_MAX_POSITION.

typedef struct _tag_Request_Header {
	uint uBytes;				//Of the whole request.
	uint uVersion;				//REQUEST_VERSION
	uint uType;					//REQUEST_*
	int iResult;				//Negative if it failed.
	uint uReserved[2];
} REQUESTHEADER;

typedef struct _tag_Mouse_Request {
	REQUESTHEADER Header;
	uint uFeatures;
	int iX;
	int iY;
} MOUSEREQUEST;

typedef struct _tag_Value_Request {	//For the other ones, which have one or two numbers.
	REQUESTHEADER Header;
	uint uValues[2];
} VALUEREQUEST;

typedef struct _tag_Device_Memory {
	uint uBytes;
	uint uVersion;
	byte bEvents;				//There are events. The interrupt is on until they are acknowledged.
} DEVICEMEMORY;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All of these with gInputLock, after Initialize().
static uint gPort;									//0 if there is no device.
static const volatile DEVICEMEMORY *gMemory;
static bool gInterrupts;
static bool gSends;									//VirtualBox sends positions, and we want them.
static union {
	MOUSEREQUEST Mouse;
	VALUEREQUEST Values;
} gRequest;											//The device reads and writes it, so it is not on a stack.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Sends gRequest, whose values are set. Returns false if the device refuses it.
static bool Send(uint uType, uint uBytes)
{
	REQUESTHEADER *pHeader = &gRequest.Mouse.Header;
	memset(pHeader, 0, sizeof(REQUESTHEADER));
	pHeader->uBytes = uBytes;
	pHeader->uVersion = REQUEST_VERSION;
	pHeader->uType = uType;
	pHeader->iResult = -1;
	__asm__ __volatile__ ("" : : : "memory"); //The compiler does not know that the device uses it.
	outportl(gPort, DeviceAddress(&gRequest));
	__asm__ __volatile__ ("" : : : "memory");
	return pHeader->iResult >= 0;
}

//For the requests with one or two numbers.
static bool SendValues(uint uType, uint uCount, uint uFirst, uint uSecond = 0)
{
	gRequest.Values.uValues[0] = uFirst;
	gRequest.Values.uValues[1] = uSecond;
	return Send(uType, sizeof(REQUESTHEADER) + uCount * sizeof(uint));
}

//Tells the device whether we want positions.
static bool SetFeatures(bool bWanted)
{
	gRequest.Mouse.uFeatures = bWanted ? MOUSE_WE_WANT | (gInterrupts ? MOUSE_WITH_EVENTS : 0) : 0;
	gRequest.Mouse.iX = 0;
	gRequest.Mouse.iY = 0;
	return Send(REQUEST_SET_MOUSE, sizeof(MOUSEREQUEST));
}

//Asks for the position, and whether VirtualBox still sends them. The answer is in gRequest.
static bool ReadMouse(void)
{
	const bool bResult = Send(REQUEST_GET_MOUSE, sizeof(MOUSEREQUEST));
	const uint uBoth = MOUSE_WE_WANT | MOUSE_HOST_SENDS;
	gSends = bResult && (gRequest.Mouse.uFeatures & uBoth) == uBoth;
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The handler of the interrupt, which other devices can have too.
static bool Service(void)
{
	if(!gMemory->bEvents)
	{
		return false;
	}
	const uint uFlags = KLock_Acquire(&gInputLock);
	const uint uEvents = SendValues(REQUEST_ACKNOWLEDGE, 1, 0) ? gRequest.Values.uValues[0] : 0;
	if(uEvents & EVENT_MOUSE_CHANGED)
	{
		(void)ReadMouse();
	}
	if(uEvents & EVENT_POSITION)
	{
		Mouse->FollowHost();
	}
	KLock_Release(&gInputLock, uFlags);

	if(uEvents & EVENT_POSITION)
	{
		PS2Controller::WakeWaiters();
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool VirtualMouse::IsPresent(void)
{
	static const ushort uDeviceIds[] = { VIRTUALBOX_DEVICE, 0 };
	PCIDEVICE Pci;
	return PCI::Find(VIRTUALBOX_VENDOR, uDeviceIds, &Pci);
}

bool VirtualMouse::Initialize(BootStatusMsg bootStatusMsg)
{
	static const ushort uDeviceIds[] = { VIRTUALBOX_DEVICE, 0 };
	PCIDEVICE Pci;
	if(!PCI::Find(VIRTUALBOX_VENDOR, uDeviceIds, &Pci))
	{
		return false;
	}
	const uint uPort = PCI::IOBase(&Pci);
	const uintptr_t uMemory = PCI::MemoryBase(&Pci);
	if(!uPort)
	{
		Serial->Log("VirtualBox: its device has no I/O ports");
		return false;
	}
	PCI::Enable(&Pci, PCI_COMMAND_IO | PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	const bool bMemory = uMemory && Paging_MapRegisters(uMemory);

	uint uFlags = KLock_Acquire(&gInputLock);
	gPort = uPort;
	const bool bKnown = SendValues(REQUEST_GUEST_INFO, 2, INTERFACE_VERSION, GUEST_OTHER_64);
	(void)SendValues(REQUEST_EVENT_FILTER, 2, 0, ~0u); //Silent, until there is a handler.
	(void)SendValues(REQUEST_ACKNOWLEDGE, 1, 0);
	if(!bKnown)
	{
		gPort = 0;
	}
	KLock_Release(&gInputLock, uFlags);
	if(!bKnown)
	{
		Serial->Log("VirtualBox: its device refuses to work with us");
		return false;
	}

	const byte uIrq = PCI::Irq(&Pci);
	if(bMemory)
	{
		gMemory = (const volatile DEVICEMEMORY *)RegistersToPointer(uMemory);
		gInterrupts = IRQ_InstallPci(bootStatusMsg, uIrq, "VirtualBox", Service);
	}

	uFlags = KLock_Acquire(&gInputLock);
	gInterrupts = gInterrupts && SendValues(REQUEST_EVENT_FILTER, 2, EVENT_MOUSE_CHANGED | EVENT_POSITION, 0);
	const bool bResult = SetFeatures(true) && ReadMouse();
	const bool bSends = gSends;
	KLock_Release(&gInputLock, uFlags);

	if(gInterrupts)
	{
		Serial->Log("VirtualBox: mouse integration %s, IRQ %u", !bResult ? "failed" : bSends ? "is on" : "is off in VirtualBox", (uint)uIrq);
	}
	else{
		Serial->Log("VirtualBox: mouse integration %s, without an interrupt", !bResult ? "failed" : bSends ? "is on" : "is off in VirtualBox");
	}
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool VirtualMouse::GetPosition(uint *pX, uint *pY)
{
	//Without interrupts nobody says that it was turned on or off, so ask each time.
	if(!gPort || (gInterrupts && !gSends) || !ReadMouse() || !gSends)
	{
		return false;
	}
	*pX = (uint)gRequest.Mouse.iX >> POSITION_SHIFT;
	*pY = (uint)gRequest.Mouse.iY >> POSITION_SHIFT;
	return true;
}

void VirtualMouse::SetWanted(bool bWanted)
{
	if(gPort)
	{
		const uint uFlags = KLock_Acquire(&gInputLock);
		(void)SetFeatures(bWanted);
		(void)ReadMouse();
		KLock_Release(&gInputLock, uFlags);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

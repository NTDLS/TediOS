////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _UHCI_CPP_
#define _UHCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for UHCI controllers, of PCs from about 1996 to 2009 with an Intel or VIA chipset, for low and full speed devices (USB 1). See UsbHost.h, and the
        "Universal Host Controller Interface Design Guide" of Intel.

    It is the simplest controller, so this driver has the most to do: each packet has a block of its own (a TD), and the driver counts
        whether it is an even or an odd one. A list for each millisecond says what to do, see PERIODS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "UsbHost.h"

#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Core/Ports.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The I/O ports, with 16 bits, except REG_FRAMES.
#define REG_COMMAND			0x00
#define REG_STATUS			0x02
#define REG_INTERRUPTS		0x04
#define REG_FRAME			0x06
#define REG_FRAMES			0x08
#define REG_PORTS			0x10

#define COMMAND_RUN			0x0001
#define COMMAND_RESET		0x0002
#define COMMAND_CONFIGURED	0x0040
#define COMMAND_64_BYTES	0x0080	//Packets of up to 64 bytes still start at the end of a millisecond.
#define STATUS_REASONS		0x001F	//Why it interrupted. Written to clear them.
#define STATUS_HALTED		0x0020
#define INTERRUPT_ALL		0x000D	//Errors, the end of a transfer, and short packets.

#define PORT_CONNECTED		0x0001
#define PORT_CHANGE_CONNECT	0x0002
#define PORT_ENABLED		0x0004
#define PORT_CHANGES		0x000A
#define PORT_ALWAYS			0x0080	//Set in each port that exists.
#define PORT_LOW_SPEED		0x0100
#define PORT_RESET			0x0200
#define PORT_KEEP			0x1245	//What stays as it is when the register is written.

#define PCI_LEGACY			0xC0	//How the BIOS makes PS/2 devices of USB ones.

#define LINK_END			1u
#define LINK_QUEUE			2u		//It leads to a queue.
#define LINK_DEEP			4u		//Go on with it at once, and not with the next queue.

//PACKET.uStatus.
#define PACKET_ERRORS		0x00360000u	//Bus errors, and too much data.
#define PACKET_STALLED		(1u << 22)	//The device refused, or there were too many errors.
#define PACKET_ACTIVE		(1u << 23)
#define PACKET_TELL			(1u << 24)
#define PACKET_LOW_SPEED	(1u << 26)
#define PACKET_TRIES		(3u << 27)
#define PACKET_SHORT		(1u << 29)	//Stop the queue if there is less data than expected.
#define PACKET_MOVED(uStatus) (((uStatus) + 1) & 0x7FF)

#define PACKET_IN			0x69
#define PACKET_OUT			0xE1
#define PACKET_SETUP		0x2D
#define PACKET_TOGGLE		(1u << 19)

#define FRAMES				1024
#define PERIODS				6		//Lists for every 1, 2, 4, 8, 16 and 32 milliseconds. The one after them is for control and bulk pipes.
#define MAX_PACKETS			128		//Of one transfer.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Packet {		//A TD.
	volatile uint uNext;
	volatile uint uStatus;
	uint uToken;
	uint uAddress;
} PACKET;

//One page for each pipe.
typedef struct _tag_Uhci_Pipe {
	volatile uint uNextQueue;		//These two are the queue.
	volatile uint uFirst;
	uint uReserved[2];
	PACKET Packets[MAX_PACKETS];
	USBSETUP Setup;
	struct _tag_Uhci_Pipe *pNext;	//In the same list.
	uint uList;
	uint uPackets;					//Of the transfer.
	bool bShort;					//A control transfer got less data, and is in its last stage.
	uint uShortBytes;
} UHCIPIPE;

typedef struct _tag_Uhci {
	uint *pFrames;
	UHCIPIPE *Lists[PERIODS + 1];	//The first in each is always there and does nothing.
} UHCI;

//Fails to compile if the size is wrong.
typedef char PACKET_SIZE_CHECK[sizeof(PACKET) == 16 ? 1 : -1];
typedef char UHCIPIPE_SIZE_CHECK[sizeof(UHCIPIPE) <= 4096 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint QueueLink(const UHCIPIPE *pPipe)
{
	return DeviceAddress(pPipe) | LINK_QUEUE;
}

//The controller marks the last packet as done, and only then takes it out of the queue. Another CPU can be fast enough to come in between, and
//	that would undo the start of the next transfer. There are some that forget to take it out, so this does not go on after the millisecond.
static void WaitForQueue(const HOST *pHost, const UHCIPIPE *pPipe)
{
	const ushort uFrame = inportw(pHost->uIoBase + REG_FRAME);
	for(uint uTry = 0; uTry < 2000 && pPipe->uFirst != LINK_END && inportw(pHost->uIoBase + REG_FRAME) == uFrame; uTry++)
	{
	}
}

//Has the transfer ended? Also keeps count of the packets.
static void CheckTransfer(USBTRANSFER *pTransfer)
{
	USBPIPE *pUsbPipe = pTransfer->pPipe;
	UHCIPIPE *pPipe = (UHCIPIPE *)pUsbPipe->pHostPipe;
	const bool bControl = (pUsbPipe->uType == USB_CONTROL);
	uint uMoved = 0;
	uint uPacket = 0;
	if(pPipe->bShort)
	{
		uPacket = pPipe->uPackets - 1;
		uMoved = pPipe->uShortBytes;
	}
	for(; uPacket < pPipe->uPackets; uPacket++)
	{
		const PACKET *pPacket = &pPipe->Packets[uPacket];
		const uint uStatus = pPacket->uStatus;
		if(uStatus & PACKET_ACTIVE)
		{
			return;
		}
		if(uStatus & (PACKET_STALLED | PACKET_ERRORS))
		{
			pPipe->uFirst = LINK_END;
			UsbFinish(pTransfer, (uStatus & PACKET_ERRORS) ? USB_ERROR : USB_STALL, 0);
			return;
		}
		const uint uBytes = PACKET_MOVED(uStatus);
		const uint uWanted = ((pPacket->uToken >> 21) + 1) & 0x7FF;
		pUsbPipe->uToggle = (pPacket->uToken & PACKET_TOGGLE) ? 0 : 1;
		if(!bControl)
		{
			uMoved += uBytes;
			if(uBytes < uWanted)
			{
				pPipe->uFirst = LINK_END; //It is still in the queue then.
				break;
			}
		}
		else if(uPacket > 0 && uPacket < pPipe->uPackets - 1)
		{
			uMoved += uBytes;
			if(uBytes < uWanted)
			{
				//The queue has stopped here. Go on with the last stage.
				pPipe->bShort = true;
				pPipe->uShortBytes = uMoved;
				pPipe->uFirst = DeviceAddress(&pPipe->Packets[pPipe->uPackets - 1]);
				return;
			}
		}
	}
	if(pPipe->uPackets > 1)
	{
		WaitForQueue(pUsbPipe->pDevice->pHost, pPipe);
	}
	pPipe->uFirst = LINK_END;
	UsbFinish(pTransfer, USB_DONE, uMoved);
}

static void Uhci_Check(HOST *pHost)
{
	USBTRANSFER *pNext;
	for(USBTRANSFER *pTransfer = pHost->pPending; pTransfer; pTransfer = pNext)
	{
		pNext = pTransfer->pNext; //It can be started again at once, which puts it at the front.
		CheckTransfer(pTransfer);
	}
}

static bool Uhci_Acknowledge(HOST *pHost)
{
	const ushort uStatus = inportw(pHost->uIoBase + REG_STATUS);
	if(uStatus == 0xFFFF || !(uStatus & STATUS_REASONS))
	{
		return false;
	}
	outportw(pHost->uIoBase + REG_STATUS, uStatus & STATUS_REASONS);
	return true;
}

//It can not interrupt for its ports, the USB thread looks at them.
static void Uhci_EnableInterrupts(HOST *pHost)
{
	outportw(pHost->uIoBase + REG_STATUS, STATUS_REASONS);
	outportw(pHost->uIoBase + REG_INTERRUPTS, INTERRUPT_ALL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A page with a queue that has nothing to do.
static UHCIPIPE *MakeQueue(void)
{
	UHCIPIPE *pPipe = (UHCIPIPE *)UsbPages(1);
	if(pPipe)
	{
		pPipe->uNextQueue = LINK_END;
		pPipe->uFirst = LINK_END;
	}
	return pPipe;
}

static void Uhci_Stop(HOST *pHost)
{
	outportw(pHost->uIoBase + REG_INTERRUPTS, 0);
	outportw(pHost->uIoBase + REG_COMMAND, 0);
	Sleep(2);
	outportw(pHost->uIoBase + REG_COMMAND, COMMAND_RESET);
	for(uint uWait = 0; uWait < 50 && (inportw(pHost->uIoBase + REG_COMMAND) & COMMAND_RESET); uWait++)
	{
		Sleep(1);
	}
}

static bool Uhci_Start(HOST *pHost)
{
	const uint uBase = pHost->uIoBase;
	UHCI *pUhci = (UHCI *)calloc(sizeof(UHCI), 1);
	if(!pUhci)
	{
		return false;
	}
	pHost->pData = pUhci;
	pHost->uMaxBytes = MAX_PACKETS * 64;
	pHost->uMaxPackets = MAX_PACKETS;

	//Nothing interrupts the BIOS anymore.
	PCI::Write(&pHost->Pci, PCI_LEGACY, (PCI::Read(&pHost->Pci, PCI_LEGACY) & 0xFFFF0000u) | 0x8F00);
	Uhci_Stop(pHost);
	if(inportw(uBase + REG_COMMAND) & COMMAND_RESET)
	{
		return false;
	}
	PCI::Write(&pHost->Pci, PCI_LEGACY, (PCI::Read(&pHost->Pci, PCI_LEGACY) & 0xFFFF0000u) | 0x2000); //Its interrupts go to the PCI line.

	if(!(pUhci->pFrames = (uint *)UsbPages(1)))
	{
		return false;
	}
	for(uint uList = 0; uList <= PERIODS; uList++)
	{
		if(!(pUhci->Lists[uList] = MakeQueue()))
		{
			return false;
		}
	}
	for(uint uList = 0; uList < PERIODS; uList++)
	{
		//The longer periods come first, and lead to the shorter ones. The control and bulk pipes get what is left of each millisecond.
		pUhci->Lists[uList]->uNextQueue = QueueLink(pUhci->Lists[uList ? uList - 1 : PERIODS]);
	}
	for(uint uFrame = 0; uFrame < FRAMES; uFrame++)
	{
		uint uList = 0;
		while(uList < PERIODS - 1 && !(uFrame & (1u << uList)))
		{
			uList++;
		}
		pUhci->pFrames[uFrame] = QueueLink(pUhci->Lists[uList]);
	}
	outportl(uBase + REG_FRAMES, DeviceAddress(pUhci->pFrames));
	outportw(uBase + REG_FRAME, 0);
	outportw(uBase + REG_STATUS, STATUS_REASONS);
	outportw(uBase + REG_COMMAND, COMMAND_RUN | COMMAND_CONFIGURED | COMMAND_64_BYTES);

	for(pHost->uPorts = 0; pHost->uPorts < 8; pHost->uPorts++)
	{
		const ushort uStatus = inportw(uBase + REG_PORTS + pHost->uPorts * 2);
		if(uStatus == 0xFFFF || !(uStatus & PORT_ALWAYS))
		{
			break;
		}
	}
	if(pHost->uPorts < 2 || pHost->uPorts == 8)
	{
		pHost->uPorts = 2; //Nearly all have 2.
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Uhci_PortStatus(USBPORTS *pPorts, uint uPort)
{
	const uint uRegister = pPorts->pHost->uIoBase + REG_PORTS + (uPort - 1) * 2;
	const ushort uStatus = inportw(uRegister);
	if(uStatus == 0xFFFF)
	{
		return 0;
	}
	if(uStatus & PORT_CHANGES)
	{
		outportw(uRegister, uStatus & (PORT_KEEP | PORT_CHANGES)); //Writing them clears them.
	}
	return ((uStatus & PORT_CONNECTED) ? USBPORT_CONNECTED : 0) | ((uStatus & PORT_CHANGE_CONNECT) ? USBPORT_CHANGED : 0);
}

static uint Uhci_ResetPort(USBPORTS *pPorts, uint uPort)
{
	const uint uRegister = pPorts->pHost->uIoBase + REG_PORTS + (uPort - 1) * 2;
	outportw(uRegister, PORT_RESET);
	Sleep(55); //50, from the USB specification.
	outportw(uRegister, 0);
	Sleep(1);
	for(uint uTry = 0; uTry < 10; uTry++)
	{
		const ushort uStatus = inportw(uRegister);
		if(!(uStatus & PORT_CONNECTED))
		{
			return 0;
		}
		if((uStatus & PORT_ENABLED) && !(uStatus & PORT_CHANGES))
		{
			return (uStatus & PORT_LOW_SPEED) ? USB_LOW : USB_FULL;
		}
		outportw(uRegister, PORT_ENABLED | (uStatus & PORT_CHANGES)); //It has to be asked for, and does not work while a change was not cleared.
		Sleep(2);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts a queue in its list, after the first one.
static void Link(HOST *pHost, UHCIPIPE *pPipe)
{
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	UHCIPIPE *pFirst = ((UHCI *)pHost->pData)->Lists[pPipe->uList];
	pPipe->pNext = pFirst->pNext;
	pPipe->uNextQueue = pFirst->uNextQueue;
	UsbKeepOrder();
	pFirst->uNextQueue = QueueLink(pPipe);
	pFirst->pNext = pPipe;
	KLock_Release(&pHost->Lock, uFlags);
}

//Takes a queue out of its list, and waits until the controller does not look at it anymore.
static void Unlink(HOST *pHost, UHCIPIPE *pPipe)
{
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	UHCIPIPE *pBefore = ((UHCI *)pHost->pData)->Lists[pPipe->uList];
	while(pBefore && pBefore->pNext != pPipe)
	{
		pBefore = pBefore->pNext;
	}
	if(pBefore)
	{
		pBefore->pNext = pPipe->pNext;
		pBefore->uNextQueue = pPipe->uNextQueue;
	}
	KLock_Release(&pHost->Lock, uFlags);
	Sleep(3); //It starts from the front every millisecond.
}

static bool Uhci_OpenPipe(USBPIPE *pUsbPipe)
{
	UHCIPIPE *pPipe = MakeQueue();
	pUsbPipe->pHostPipe = pPipe;
	pUsbPipe->uToggle = 0;
	if(!pPipe)
	{
		return false;
	}
	pPipe->uList = PERIODS;
	if(pUsbPipe->uType == USB_INTERRUPT)
	{
		//The largest period that is not longer than the device wants.
		for(pPipe->uList = 0; pPipe->uList < PERIODS - 1 && (2u << pPipe->uList) <= pUsbPipe->uInterval; pPipe->uList++)
		{
		}
	}
	Link(pUsbPipe->pDevice->pHost, pPipe);
	return true;
}

static void Uhci_ClosePipe(USBPIPE *pUsbPipe)
{
	if(pUsbPipe->pHostPipe)
	{
		Unlink(pUsbPipe->pDevice->pHost, (UHCIPIPE *)pUsbPipe->pHostPipe);
		UsbFreePages((byte *)pUsbPipe->pHostPipe, 1);
		pUsbPipe->pHostPipe = NULL;
	}
}

static bool Uhci_AddDevice(USBDEVICE *pDevice)
{
	return Uhci_OpenPipe(&pDevice->Control);
}

static void Uhci_RemoveDevice(USBDEVICE *pDevice)
{
	Uhci_ClosePipe(&pDevice->Control);
}

//Each packet has the address, so there is nothing to change.
static bool Uhci_ChangeDevice(USBDEVICE *pDevice)
{
	(void)pDevice;
	return true;
}

static void Uhci_Cancel(USBTRANSFER *pTransfer)
{
	HOST *pHost = pTransfer->pPipe->pDevice->pHost;
	UHCIPIPE *pPipe = (UHCIPIPE *)pTransfer->pPipe->pHostPipe;
	Unlink(pHost, pPipe);
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	if(pTransfer->pPipe->pActive == pTransfer)
	{
		CheckTransfer(pTransfer); //For the count of the packets. It can also have ended.
	}
	pPipe->uFirst = LINK_END;
	KLock_Release(&pHost->Lock, uFlags);
	Link(pHost, pPipe);
}

//A queue that failed has stopped, only the count of the packets starts over.
static void Uhci_ResetPipe(USBPIPE *pUsbPipe)
{
	pUsbPipe->uToggle = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void AddPacket(const USBPIPE *pUsbPipe, UHCIPIPE *pPipe, uint uKind, uint uAddress, uint uBytes, bool bToggle, uint uFlags)
{
	const USBDEVICE *pDevice = pUsbPipe->pDevice;
	PACKET *pPacket = &pPipe->Packets[pPipe->uPackets];
	pPacket->uNext = LINK_END;
	pPacket->uToken = uKind | ((uint)pDevice->uAddress << 8) | ((uint)(pUsbPipe->uEndpoint & 15) << 15) | (bToggle ? PACKET_TOGGLE : 0)
		| (((uBytes - 1) & 0x7FF) << 21);
	pPacket->uAddress = uAddress;
	pPacket->uStatus = PACKET_ACTIVE | PACKET_TRIES | uFlags | ((pDevice->uSpeed == USB_LOW) ? PACKET_LOW_SPEED : 0);
	if(pPipe->uPackets)
	{
		pPipe->Packets[pPipe->uPackets - 1].uNext = DeviceAddress(pPacket) | LINK_DEEP;
	}
	pPipe->uPackets++;
}

static bool Uhci_Submit(USBTRANSFER *pTransfer)
{
	USBPIPE *pUsbPipe = pTransfer->pPipe;
	UHCIPIPE *pPipe = (UHCIPIPE *)pUsbPipe->pHostPipe;
	const bool bControl = (pUsbPipe->uType == USB_CONTROL);
	const uint uMaxPacket = pUsbPipe->uMaxPacket;
	const uint uPackets = (pTransfer->uBytes + uMaxPacket - 1) / uMaxPacket;
	if(!pPipe || uPackets + (bControl ? 2 : 0) > MAX_PACKETS)
	{
		return false;
	}
	const bool bIn = ((bControl ? pTransfer->Setup.uType : pUsbPipe->uEndpoint) & USB_IN) != 0;
	const uint uData = pTransfer->uBytes ? DeviceAddress(pTransfer->pData) : 0;
	bool bToggle = bControl || pUsbPipe->uToggle;
	pPipe->uPackets = 0;
	pPipe->bShort = false;
	if(bControl)
	{
		pPipe->Setup = pTransfer->Setup;
		AddPacket(pUsbPipe, pPipe, PACKET_SETUP, DeviceAddress(&pPipe->Setup), sizeof(USBSETUP), false, 0);
	}
	uint uDone = 0;
	while(uDone < pTransfer->uBytes || (!bControl && !uDone && !pPipe->uPackets))
	{
		const uint uPart = (pTransfer->uBytes - uDone < uMaxPacket) ? pTransfer->uBytes - uDone : uMaxPacket;
		uDone += uPart;
		AddPacket(pUsbPipe, pPipe, bIn ? PACKET_IN : PACKET_OUT, uData + uDone - uPart, uPart, bToggle,
			(bIn ? PACKET_SHORT : 0) | ((!bControl && uDone == pTransfer->uBytes) ? PACKET_TELL : 0));
		bToggle = !bToggle;
	}
	if(bControl)
	{
		AddPacket(pUsbPipe, pPipe, (bIn && pTransfer->uBytes) ? PACKET_OUT : PACKET_IN, 0, 0, true, PACKET_TELL);
	}
	if(pPipe->uPackets == 1)
	{
		//It leads to itself: whenever the controller writes to the queue, it writes the same. Bochs also does that when the device has nothing to send yet.
		pPipe->Packets[0].uNext = DeviceAddress(&pPipe->Packets[0]);
	}
	UsbKeepOrder();
	pPipe->uFirst = DeviceAddress(&pPipe->Packets[0]);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const USBHOSTDRIVER gUhciDriver = { "UHCI", Uhci_Start, Uhci_Stop, Uhci_EnableInterrupts, Uhci_Acknowledge, Uhci_Check, Uhci_PortStatus, Uhci_ResetPort,
	Uhci_AddDevice, Uhci_RemoveDevice, Uhci_ChangeDevice, Uhci_OpenPipe, Uhci_ClosePipe, Uhci_Submit, Uhci_Cancel, Uhci_ResetPipe, false };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

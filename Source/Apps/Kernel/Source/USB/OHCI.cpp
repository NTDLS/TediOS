////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _OHCI_CPP_
#define _OHCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for OHCI controllers, of PCs from about 1997 to 2014 with a chipset of AMD, NVIDIA, SiS and others, for low and full speed devices (USB 1). See
        UsbHost.h, and the "Open Host Controller Interface Specification for USB".

    Each pipe has a queue head (an ED), and a ring of pieces (TDs) of its transfers. The queue is empty when its first piece is also its last one, so there
        is always one that is not used yet.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "UsbHost.h"

#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_CONTROL			0x04
#define REG_COMMAND			0x08
#define REG_REASONS			0x0C	//Why it interrupted. Written to clear them.
#define REG_ENABLE			0x10	//Turns interrupts on.
#define REG_DISABLE			0x14
#define REG_SHARED			0x18	//Where SHARED is.
#define REG_CONTROL_LIST	0x20
#define REG_CONTROL_NOW		0x24	//Where it is in the list.
#define REG_BULK_LIST		0x28
#define REG_BULK_NOW		0x2C
#define REG_FRAME			0x34	//How long a millisecond is.
#define REG_PERIODIC		0x40
#define REG_ROOT_A			0x48
#define REG_ROOT_STATUS		0x50
#define REG_PORTS			0x54

#define CONTROL_SHARE		3u			//4 control transfers for each bulk transfer.
#define CONTROL_PERIODIC	(1u << 2)
#define CONTROL_CONTROL		(1u << 4)
#define CONTROL_BULK		(1u << 5)
#define CONTROL_STATE		(3u << 6)	//0 resets the bus.
#define CONTROL_RUN			(2u << 6)
#define CONTROL_BIOS		(1u << 8)
#define CONTROL_WAKE		(1u << 9)
#define COMMAND_RESET		(1u << 0)
#define COMMAND_CONTROL		(1u << 1)	//There is something in the list.
#define COMMAND_BULK		(1u << 2)
#define COMMAND_OWNER		(1u << 3)	//Asks the BIOS for the controller.
#define REASON_DONE			(1u << 1)
#define REASON_BROKEN		(1u << 4)
#define REASON_ALL			0x4000007Fu
#define INTERRUPT_MASTER	(1u << 31)

//The status of a port. Some bits do something else when they are written.
#define PORT_CONNECTED		(1u << 0)
#define PORT_ENABLED		(1u << 1)
#define PORT_RESET			(1u << 4)
#define PORT_POWER			(1u << 8)
#define PORT_LOW_SPEED		(1u << 9)
#define PORT_CHANGE_CONNECT	(1u << 16)
#define PORT_CHANGE_RESET	(1u << 20)
#define PORT_CHANGES		0x001F0000u

//QUEUE.
#define QUEUE_OUT			(1u << 11)
#define QUEUE_IN			(2u << 11)
#define QUEUE_LOW_SPEED		(1u << 13)
#define QUEUE_SKIP			(1u << 14)
#define QUEUE_HALTED		(1u << 0)	//In uFirst.
#define QUEUE_TOGGLE		(1u << 1)	//The next packet is an odd one.
#define QUEUE_ADDRESS		0xFFFFFFF0u

//PIECE.uFlags.
#define PIECE_SHORT			(1u << 18)	//Less data is fine.
#define PIECE_SETUP			(0u << 19)
#define PIECE_OUT			(1u << 19)
#define PIECE_IN			(2u << 19)
#define PIECE_SILENT		(7u << 21)	//No interrupt, except if it fails.
#define PIECE_EVEN			(2u << 24)
#define PIECE_ODD			(3u << 24)
#define PIECE_NEW			(15u << 28)
#define PIECE_RESULT(uFlags) ((uFlags) >> 28)
#define RESULT_STALLED		4
#define RESULT_SHORT		9
#define RESULT_NEW			14			//And 15.

#define PIECE_BYTES			8192u		//Two pages is the most.
#define PIPE_PIECES			16
#define PERIODS				6			//Lists for every 1, 2, 4, 8, 16 and 32 milliseconds.
#define LIST_CONTROL		6
#define LIST_BULK			7
#define LISTS				8

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Queue {
	volatile uint uDevice;
	volatile uint uLast;			//The first piece that does not belong to it.
	volatile uint uFirst;
	volatile uint uNextQueue;
} QUEUE;

typedef struct _tag_Piece {
	volatile uint uFlags;
	volatile uint uAddress;			//0 when all of it was moved.
	volatile uint uNext;
	volatile uint uEnd;				//The address of the last byte.
} PIECE;

//What the controller and the driver share.
typedef struct _tag_Shared {
	uint Queues[32];				//For each millisecond.
	volatile uint uFrame;
	volatile uint uDone;
	uint uReserved[30];
} SHARED;

//One page for each pipe.
typedef struct _tag_Ohci_Pipe {
	QUEUE Queue;
	PIECE Pieces[PIPE_PIECES];
	USBSETUP Setup;
	struct _tag_Ohci_Pipe *pNext;	//In the same list.
	uint uList;
	uint uUnused;					//The piece at the end of the queue.
	uint uFirst;					//The pieces of the transfer.
	uint uPieces;
	uint uStarts[PIPE_PIECES];		//The addresses of their data, and how much it is.
	uint uSizes[PIPE_PIECES];
} OHCIPIPE;

typedef struct _tag_Ohci {
	SHARED *pShared;
	OHCIPIPE *Lists[LISTS];			//The first in each is always there and does nothing.
} OHCI;

//Fails to compile if the size is wrong.
typedef char QUEUE_SIZE_CHECK[sizeof(QUEUE) == 16 ? 1 : -1];
typedef char OHCI_PIECE_SIZE_CHECK[sizeof(PIECE) == 16 ? 1 : -1];
typedef char SHARED_SIZE_CHECK[sizeof(SHARED) == 256 ? 1 : -1];
typedef char OHCIPIPE_SIZE_CHECK[sizeof(OHCIPIPE) <= 4096 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the queue go on after the pieces of the transfer, which has ended or failed.
static void EmptyQueue(OHCIPIPE *pPipe, bool bKeepToggle)
{
	pPipe->Queue.uFirst = pPipe->Queue.uLast | (bKeepToggle ? pPipe->Queue.uFirst & QUEUE_TOGGLE : 0);
}

//Has the transfer ended?
static void CheckTransfer(USBTRANSFER *pTransfer)
{
	USBPIPE *pUsbPipe = pTransfer->pPipe;
	OHCIPIPE *pPipe = (OHCIPIPE *)pUsbPipe->pHostPipe;
	const bool bControl = (pUsbPipe->uType == USB_CONTROL);
	const uint uFirst = pPipe->Queue.uFirst;
	const bool bHalted = (uFirst & QUEUE_HALTED) != 0;
	if(!bHalted && (uFirst & QUEUE_ADDRESS) != pPipe->Queue.uLast)
	{
		return;
	}
	uint uMoved = 0;
	for(uint uNumber = 0; uNumber < pPipe->uPieces; uNumber++)
	{
		const PIECE *pPiece = &pPipe->Pieces[(pPipe->uFirst + uNumber) % PIPE_PIECES];
		const uint uResult = PIECE_RESULT(pPiece->uFlags);
		if(uResult >= RESULT_NEW)
		{
			return; //The queue was written before the piece, so that comes soon.
		}
		if(uResult && uResult != RESULT_SHORT)
		{
			EmptyQueue(pPipe, true);
			UsbFinish(pTransfer, (uResult == RESULT_STALLED) ? USB_STALL : USB_ERROR, 0);
			return;
		}
		if(!bControl || (uNumber > 0 && uNumber < pPipe->uPieces - 1))
		{
			const uint uAddress = pPiece->uAddress;
			uMoved += uAddress ? uAddress - pPipe->uStarts[uNumber] : pPipe->uSizes[uNumber];
		}
		if(uResult)
		{
			break;
		}
	}
	if(bHalted)
	{
		EmptyQueue(pPipe, true); //It stops after less data, except in the last piece.
	}
	UsbFinish(pTransfer, USB_DONE, uMoved);
}

static void Ohci_Check(HOST *pHost)
{
	USBTRANSFER *pNext;
	for(USBTRANSFER *pTransfer = pHost->pPending; pTransfer; pTransfer = pNext)
	{
		pNext = pTransfer->pNext; //It can be started again at once, which puts it at the front.
		CheckTransfer(pTransfer);
	}
}

static bool Ohci_Acknowledge(HOST *pHost)
{
	const uint uReasons = UsbRead(pHost->pRegisters, REG_REASONS);
	if(uReasons == 0xFFFFFFFFu || !(uReasons & REASON_DONE))
	{
		return false;
	}
	UsbWrite(pHost->pRegisters, REG_REASONS, REASON_DONE);
	(void)UsbRead(pHost->pRegisters, REG_REASONS);
	return true;
}

//Not for the ports: some controllers do not stop to interrupt then. The USB thread looks at them.
static void Ohci_EnableInterrupts(HOST *pHost)
{
	UsbWrite(pHost->pRegisters, REG_REASONS, REASON_ALL);
	UsbWrite(pHost->pRegisters, REG_ENABLE, INTERRUPT_MASTER | REASON_DONE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A page with a queue that has nothing to do.
static OHCIPIPE *MakeQueue(uint uDevice)
{
	OHCIPIPE *pPipe = (OHCIPIPE *)UsbPages(1);
	if(pPipe)
	{
		pPipe->Queue.uDevice = uDevice;
		pPipe->Queue.uLast = DeviceAddress(&pPipe->Pieces[0]);
		pPipe->Queue.uFirst = pPipe->Queue.uLast;
	}
	return pPipe;
}

static void TakeFromBios(HOST *pHost)
{
	if(UsbRead(pHost->pRegisters, REG_CONTROL) & CONTROL_BIOS)
	{
		UsbWrite(pHost->pRegisters, REG_ENABLE, INTERRUPT_MASTER | (1u << 30)); //It asks the BIOS with an interrupt.
		UsbWrite(pHost->pRegisters, REG_COMMAND, COMMAND_OWNER);
		if(!UsbWaitRegister(pHost->pRegisters, REG_CONTROL, CONTROL_BIOS, 0, 1000))
		{
			Serial->Log("USB: the BIOS does not let go of the OHCI controller, taking it.");
		}
	}
	UsbWrite(pHost->pRegisters, REG_DISABLE, INTERRUPT_MASTER | REASON_ALL);
}

static void Ohci_Stop(HOST *pHost)
{
	UsbWrite(pHost->pRegisters, REG_DISABLE, INTERRUPT_MASTER | REASON_ALL);
	UsbWrite(pHost->pRegisters, REG_CONTROL, UsbRead(pHost->pRegisters, REG_CONTROL) & CONTROL_WAKE);
	Sleep(2);
	UsbWrite(pHost->pRegisters, REG_COMMAND, COMMAND_RESET);
	(void)UsbWaitRegister(pHost->pRegisters, REG_COMMAND, COMMAND_RESET, 0, 50);
}

static bool Ohci_Start(HOST *pHost)
{
	volatile byte *pRegisters = pHost->pRegisters;
	OHCI *pOhci = (OHCI *)calloc(sizeof(OHCI), 1);
	if(!pOhci || (UsbRead(pRegisters, 0) & 0xFF) != 0x10)
	{
		return false;
	}
	pHost->pData = pOhci;
	pHost->uMaxBytes = 0x10000;
	if(!(pOhci->pShared = (SHARED *)UsbPages(1)))
	{
		return false;
	}
	for(uint uList = 0; uList < LISTS; uList++)
	{
		if(!(pOhci->Lists[uList] = MakeQueue(QUEUE_SKIP)))
		{
			return false;
		}
		if(uList > 0 && uList < PERIODS)
		{
			pOhci->Lists[uList]->Queue.uNextQueue = DeviceAddress(pOhci->Lists[uList - 1]); //The longer periods come first, and lead to the shorter ones.
		}
	}
	for(uint uFrame = 0; uFrame < 32; uFrame++)
	{
		uint uList = 0;
		while(uList < PERIODS - 1 && !(uFrame & (1u << uList)))
		{
			uList++;
		}
		pOhci->pShared->Queues[uFrame] = DeviceAddress(pOhci->Lists[uList]);
	}

	TakeFromBios(pHost);
	uint uLength = UsbRead(pRegisters, REG_FRAME) & 0x3FFF; //The BIOS may have adjusted it.
	uLength = (uLength > 0x2E00 && uLength < 0x2FFF) ? uLength : 0x2EDF;
	const uint uWake = UsbRead(pRegisters, REG_CONTROL) & CONTROL_WAKE;
	UsbWrite(pRegisters, REG_CONTROL, uWake);
	Sleep(55); //Resets the bus.

	//Not more than 2 milliseconds from here to CONTROL_RUN, else the devices go to sleep. So nothing may come in between.
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	UsbWrite(pRegisters, REG_COMMAND, COMMAND_RESET);
	const bool bReset = UsbWaitRegister(pRegisters, REG_COMMAND, COMMAND_RESET, 0, 1);
	UsbWrite(pRegisters, REG_SHARED, DeviceAddress(pOhci->pShared));
	UsbWrite(pRegisters, REG_CONTROL_LIST, DeviceAddress(pOhci->Lists[LIST_CONTROL]));
	UsbWrite(pRegisters, REG_CONTROL_NOW, 0);
	UsbWrite(pRegisters, REG_BULK_LIST, DeviceAddress(pOhci->Lists[LIST_BULK]));
	UsbWrite(pRegisters, REG_BULK_NOW, 0);
	UsbWrite(pRegisters, REG_DISABLE, INTERRUPT_MASTER | REASON_ALL);
	const uint uToggle = ~UsbRead(pRegisters, REG_FRAME) & 0x80000000u; //It has to change when the length is written.
	UsbWrite(pRegisters, REG_FRAME, uToggle | (((uLength - 210) * 6 / 7) << 16) | uLength);
	UsbWrite(pRegisters, REG_PERIODIC, uLength * 9 / 10);
	UsbWrite(pRegisters, REG_CONTROL, uWake | CONTROL_RUN | CONTROL_SHARE | CONTROL_PERIODIC | CONTROL_CONTROL | CONTROL_BULK);
	KLock_Release(&pHost->Lock, uFlags);
	if(!bReset)
	{
		return false;
	}

	const uint uRoot = UsbRead(pRegisters, REG_ROOT_A);
	pHost->uPorts = ((uRoot & 0xFF) < 16) ? uRoot & 0xFF : 15;
	UsbWrite(pRegisters, REG_ROOT_STATUS, 1u << 16); //Power for all ports, or for each.
	for(uint uPort = 0; uPort < pHost->uPorts; uPort++)
	{
		UsbWrite(pRegisters, REG_PORTS + uPort * 4, PORT_POWER);
	}
	Sleep((uRoot >> 24) * 2 + 5); //What it says that its power needs.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Ohci_PortStatus(USBPORTS *pPorts, uint uPort)
{
	const uint uRegister = REG_PORTS + (uPort - 1) * 4;
	const uint uStatus = UsbRead(pPorts->pHost->pRegisters, uRegister);
	if(uStatus == 0xFFFFFFFFu)
	{
		return 0;
	}
	if(uStatus & PORT_CHANGES)
	{
		UsbWrite(pPorts->pHost->pRegisters, uRegister, uStatus & PORT_CHANGES); //Writing them clears them.
	}
	return ((uStatus & PORT_CONNECTED) ? USBPORT_CONNECTED : 0) | ((uStatus & PORT_CHANGE_CONNECT) ? USBPORT_CHANGED : 0);
}

static uint Ohci_ResetPort(USBPORTS *pPorts, uint uPort)
{
	volatile byte *pRegisters = pPorts->pHost->pRegisters;
	const uint uRegister = REG_PORTS + (uPort - 1) * 4;
	for(uint uPulse = 0; uPulse < 5; uPulse++) //Each takes 10 milliseconds, and the USB specification wants 50.
	{
		UsbWrite(pRegisters, uRegister, PORT_RESET);
		if(!UsbWaitRegister(pRegisters, uRegister, PORT_CHANGE_RESET, PORT_CHANGE_RESET, 100))
		{
			return 0;
		}
		UsbWrite(pRegisters, uRegister, PORT_CHANGE_RESET);
	}
	const uint uStatus = UsbRead(pRegisters, uRegister);
	if((uStatus & (PORT_CONNECTED | PORT_ENABLED)) != (PORT_CONNECTED | PORT_ENABLED))
	{
		return 0;
	}
	return (uStatus & PORT_LOW_SPEED) ? USB_LOW : USB_FULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts a queue in its list, after the first one.
static void Link(HOST *pHost, OHCIPIPE *pPipe)
{
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	OHCIPIPE *pFirst = ((OHCI *)pHost->pData)->Lists[pPipe->uList];
	pPipe->pNext = pFirst->pNext;
	pPipe->Queue.uNextQueue = pFirst->Queue.uNextQueue;
	UsbKeepOrder();
	pFirst->Queue.uNextQueue = DeviceAddress(pPipe);
	pFirst->pNext = pPipe;
	KLock_Release(&pHost->Lock, uFlags);
}

//Takes a queue out of its list, and waits until the controller does not look at it anymore.
static void Unlink(HOST *pHost, OHCIPIPE *pPipe)
{
	volatile byte *pRegisters = pHost->pRegisters;
	MutexGuard Guard(&pHost->CommandLock);
	pPipe->Queue.uDevice |= QUEUE_SKIP;
	const uint uList = (pPipe->uList == LIST_CONTROL) ? CONTROL_CONTROL : (pPipe->uList == LIST_BULK) ? CONTROL_BULK : 0;
	if(uList)
	{
		//It could go on with this queue after any time, so the list stops for that.
		UsbWrite(pRegisters, REG_CONTROL, UsbRead(pRegisters, REG_CONTROL) & ~uList);
		Sleep(3);
	}
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	OHCIPIPE *pBefore = ((OHCI *)pHost->pData)->Lists[pPipe->uList];
	while(pBefore && pBefore->pNext != pPipe)
	{
		pBefore = pBefore->pNext;
	}
	if(pBefore)
	{
		pBefore->pNext = pPipe->pNext;
		pBefore->Queue.uNextQueue = pPipe->Queue.uNextQueue;
	}
	KLock_Release(&pHost->Lock, uFlags);
	if(!uList)
	{
		Sleep(3); //It starts from the front every millisecond.
	}
	else if(pHost->bRunning)
	{
		UsbWrite(pRegisters, (uList == CONTROL_CONTROL) ? REG_CONTROL_NOW : REG_BULK_NOW, 0);
		UsbWrite(pRegisters, REG_CONTROL, UsbRead(pRegisters, REG_CONTROL) | uList);
		UsbWrite(pRegisters, REG_COMMAND, (uList == CONTROL_CONTROL) ? COMMAND_CONTROL : COMMAND_BULK);
	}
}

static uint DescribeQueue(const USBPIPE *pUsbPipe)
{
	const USBDEVICE *pDevice = pUsbPipe->pDevice;
	return pDevice->uAddress | ((uint)(pUsbPipe->uEndpoint & 15) << 7) | ((uint)pUsbPipe->uMaxPacket << 16) | ((pDevice->uSpeed == USB_LOW) ? QUEUE_LOW_SPEED : 0)
		| ((pUsbPipe->uType == USB_CONTROL) ? 0 : (pUsbPipe->uEndpoint & USB_IN) ? QUEUE_IN : QUEUE_OUT);
}

static bool Ohci_OpenPipe(USBPIPE *pUsbPipe)
{
	OHCIPIPE *pPipe = MakeQueue(DescribeQueue(pUsbPipe));
	pUsbPipe->pHostPipe = pPipe;
	if(!pPipe)
	{
		return false;
	}
	pPipe->uList = (pUsbPipe->uType == USB_CONTROL) ? LIST_CONTROL : LIST_BULK;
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

static void Ohci_ClosePipe(USBPIPE *pUsbPipe)
{
	if(pUsbPipe->pHostPipe)
	{
		Unlink(pUsbPipe->pDevice->pHost, (OHCIPIPE *)pUsbPipe->pHostPipe);
		UsbFreePages((byte *)pUsbPipe->pHostPipe, 1);
		pUsbPipe->pHostPipe = NULL;
	}
}

static bool Ohci_AddDevice(USBDEVICE *pDevice)
{
	return Ohci_OpenPipe(&pDevice->Control);
}

static void Ohci_RemoveDevice(USBDEVICE *pDevice)
{
	Ohci_ClosePipe(&pDevice->Control);
}

//Takes the queue out to change it, since the controller may have a copy of it.
static void ChangeQueue(USBPIPE *pUsbPipe, bool bKeepToggle)
{
	HOST *pHost = pUsbPipe->pDevice->pHost;
	OHCIPIPE *pPipe = (OHCIPIPE *)pUsbPipe->pHostPipe;
	Unlink(pHost, pPipe);
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	if(pUsbPipe->pActive)
	{
		CheckTransfer(pUsbPipe->pActive); //It can have ended meanwhile.
	}
	EmptyQueue(pPipe, bKeepToggle);
	pPipe->Queue.uDevice = DescribeQueue(pUsbPipe);
	KLock_Release(&pHost->Lock, uFlags);
	Link(pHost, pPipe);
}

static bool Ohci_ChangeDevice(USBDEVICE *pDevice)
{
	ChangeQueue(&pDevice->Control, false);
	return true;
}

static void Ohci_Cancel(USBTRANSFER *pTransfer)
{
	ChangeQueue(pTransfer->pPipe, true);
}

static void Ohci_ResetPipe(USBPIPE *pUsbPipe)
{
	ChangeQueue(pUsbPipe, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void AddPiece(OHCIPIPE *pPipe, uint uAddress, uint uBytes, uint uFlags)
{
	PIECE *pPiece = &pPipe->Pieces[pPipe->uUnused];
	pPipe->uUnused = (pPipe->uUnused + 1) % PIPE_PIECES;
	pPiece->uFlags = uFlags | PIECE_NEW;
	pPiece->uAddress = uBytes ? uAddress : 0;
	pPiece->uEnd = uBytes ? uAddress + uBytes - 1 : 0;
	pPiece->uNext = DeviceAddress(&pPipe->Pieces[pPipe->uUnused]);
	pPipe->uStarts[pPipe->uPieces] = uAddress;
	pPipe->uSizes[pPipe->uPieces++] = uBytes;
}

static bool Ohci_Submit(USBTRANSFER *pTransfer)
{
	USBPIPE *pUsbPipe = pTransfer->pPipe;
	volatile byte *pRegisters = pUsbPipe->pDevice->pHost->pRegisters;
	OHCIPIPE *pPipe = (OHCIPIPE *)pUsbPipe->pHostPipe;
	const uint uData = pTransfer->uBytes ? DeviceAddress(pTransfer->pData) : 0;
	const uint uOffset = uData & (USB_PAGE - 1);
	if(!pPipe || (uOffset && uOffset + pTransfer->uBytes > PIECE_BYTES))
	{
		return false; //Only what starts with a page can be long.
	}
	pPipe->uFirst = pPipe->uUnused;
	pPipe->uPieces = 0;
	if(pUsbPipe->uType == USB_CONTROL)
	{
		const bool bIn = (pTransfer->Setup.uType & USB_IN) != 0;
		pPipe->Setup = pTransfer->Setup;
		AddPiece(pPipe, DeviceAddress(&pPipe->Setup), sizeof(USBSETUP), PIECE_SETUP | PIECE_EVEN | PIECE_SILENT);
		if(pTransfer->uBytes)
		{
			AddPiece(pPipe, uData, pTransfer->uBytes, (bIn ? PIECE_IN | PIECE_SHORT : PIECE_OUT) | PIECE_ODD | PIECE_SILENT);
		}
		AddPiece(pPipe, 0, 0, ((bIn && pTransfer->uBytes) ? PIECE_OUT : PIECE_IN) | PIECE_ODD);
	}
	else{
		const uint uKind = (pUsbPipe->uEndpoint & USB_IN) ? PIECE_IN : PIECE_OUT;
		uint uDone = 0;
		do
		{
			const uint uPart = (pTransfer->uBytes - uDone < PIECE_BYTES) ? pTransfer->uBytes - uDone : PIECE_BYTES;
			const bool bLast = (uDone + uPart == pTransfer->uBytes);
			AddPiece(pPipe, uData + uDone, uPart, uKind | (bLast ? PIECE_SHORT : PIECE_SILENT));
			uDone += uPart;
		} while(uDone < pTransfer->uBytes);
	}
	UsbKeepOrder();
	pPipe->Queue.uLast = DeviceAddress(&pPipe->Pieces[pPipe->uUnused]);
	UsbKeepOrder();
	if(pUsbPipe->uType != USB_INTERRUPT)
	{
		UsbWrite(pRegisters, REG_COMMAND, (pUsbPipe->uType == USB_CONTROL) ? COMMAND_CONTROL : COMMAND_BULK);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const USBHOSTDRIVER gOhciDriver = { "OHCI", Ohci_Start, Ohci_Stop, Ohci_EnableInterrupts, Ohci_Acknowledge, Ohci_Check, Ohci_PortStatus, Ohci_ResetPort,
	Ohci_AddDevice, Ohci_RemoveDevice, Ohci_ChangeDevice, Ohci_OpenPipe, Ohci_ClosePipe, Ohci_Submit, Ohci_Cancel, Ohci_ResetPipe, false };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EHCI_CPP_
#define _EHCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for EHCI controllers, of PCs from about 2002 to 2014, for high speed devices (USB 2). See UsbHost.h, and the "Enhanced Host Controller Interface
        Specification" of Intel.

    A slower device on a port of it goes to the OHCI or UHCI controller next to it. Behind a hub it stays: the hub translates.

    Each pipe has a queue head, which points to the pieces of its transfer (qTDs). Those of control and bulk pipes are in a ring that the controller goes around
        all the time. Those of interrupt pipes are in lists for every millisecond, see PERIODS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "USB.h"
#include "UsbHost.h"

#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CAP_PARAMS1			0x04
#define CAP_PARAMS2			0x08

#define OP_COMMAND			0x00
#define OP_STATUS			0x04
#define OP_INTERRUPTS		0x08
#define OP_FRAME			0x0C
#define OP_SEGMENT			0x10	//The upper half of all addresses.
#define OP_PERIODIC			0x14
#define OP_ASYNC			0x18
#define OP_CONFIG			0x40
#define OP_PORTS			0x44

#define COMMAND_RUN			(1u << 0)
#define COMMAND_RESET		(1u << 1)
#define COMMAND_PERIODIC	(1u << 4)
#define COMMAND_ASYNC		(1u << 5)
#define COMMAND_DOORBELL	(1u << 6)
#define COMMAND_FAST		(1u << 16)	//Interrupt after 125 microseconds, and not only once in a millisecond.
#define STATUS_DONE			(1u << 0)
#define STATUS_ERROR		(1u << 1)
#define STATUS_PORTS		(1u << 2)
#define STATUS_DOORBELL		(1u << 5)
#define STATUS_CLEAR		0x3Fu
#define STATUS_HALTED		(1u << 12)

#define PORT_CONNECTED		(1u << 0)
#define PORT_CHANGE_CONNECT	(1u << 1)
#define PORT_ENABLED		(1u << 2)
#define PORT_CHANGES		0x2Au
#define PORT_RESET			(1u << 8)
#define PORT_LINES			(3u << 10)
#define PORT_LINES_LOW		(1u << 10)	//A low speed device pulls them like this.
#define PORT_POWER			(1u << 12)
#define PORT_COMPANION		(1u << 13)	//The slower controller has it.

#define LEGACY_BIOS			(1u << 16)
#define LEGACY_SYSTEM		(1u << 24)

#define LINK_END			1u
#define LINK_QUEUE			2u			//It leads to a queue head.

//QUEUEHEAD.uDevice and uHub.
#define QUEUE_HIGH_SPEED	(2u << 12)
#define QUEUE_TOGGLES		(1u << 14)	//Each qTD says which packet it starts with, for control pipes.
#define QUEUE_FIRST			(1u << 15)	//Of the ring.
#define QUEUE_CONTROL		(1u << 27)	//The control pipe of a slower device.

//TRANSFERPIECE.uToken.
#define TOKEN_ACTIVE		(1u << 7)
#define TOKEN_HALTED		(1u << 6)
#define TOKEN_ERRORS		0x7Cu
#define TOKEN_OUT			(0u << 8)
#define TOKEN_IN			(1u << 8)
#define TOKEN_SETUP			(2u << 8)
#define TOKEN_TRIES			(3u << 10)
#define TOKEN_TELL			(1u << 15)
#define TOKEN_TOGGLE		(1u << 31)
#define TOKEN_LEFT(uToken)	(((uToken) >> 16) & 0x7FFF)
#define TOKEN_STALLED(uToken) (((uToken) & 0x3Cu) == 0 && (((uToken) >> 10) & 3) != 0)	//Halted without an error of the bus, and tries left.

#define PIECE_BYTES			16384u		//Of one qTD. 5 pages is the most, and this many bytes are always whole packets.
#define PIPE_PIECES			6			//65536 bytes, or the stages of a control transfer.
#define FRAMES				1024
#define PERIODS				6			//Lists for every 1, 2, 4, 8, 16 and 32 milliseconds.
#define MAX_BYTES			65536u

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Transfer_Piece {	//A qTD.
	volatile uint uNext;
	volatile uint uShort;			//The next one if this one got less than it asked for.
	volatile uint uToken;
	volatile uint uPages[5];
	volatile uint uPagesHigh[5];	//Only read by controllers with 64 bits.
	uint uReserved[3];
} TRANSFERPIECE;

typedef struct _tag_Queue_Head {
	volatile uint uNextQueue;
	uint uDevice;
	uint uHub;
	volatile uint uCurrent;
	volatile uint uNext;			//From here on, the controller has the piece that it works on.
	volatile uint uShort;
	volatile uint uToken;
	volatile uint uPages[5];
	volatile uint uPagesHigh[5];
	uint uReserved[15];				//To 128 bytes.
} QUEUEHEAD;

//One page for each pipe.
typedef struct _tag_Ehci_Pipe {
	QUEUEHEAD Queue;
	TRANSFERPIECE Pieces[PIPE_PIECES];
	USBSETUP Setup;
	struct _tag_Ehci_Pipe *pNext;	//In the same list.
	uint uList;						//See PERIODS, which is the number of the ring.
	uint uPieces;					//Of the transfer.
	uint uSizes[PIPE_PIECES];
} EHCIPIPE;

typedef struct _tag_Ehci {
	volatile byte *pOperational;
	uint *pFrames;
	EHCIPIPE *Lists[PERIODS + 1];	//The first in each is always there and does nothing. The last one is the ring.
	TRANSFERPIECE *pStop;			//Never active: a queue stops here.
} EHCI;

//Fails to compile if the size is wrong.
typedef char PIECE_SIZE_CHECK[sizeof(TRANSFERPIECE) == 64 ? 1 : -1];
typedef char QUEUEHEAD_SIZE_CHECK[sizeof(QUEUEHEAD) == 128 ? 1 : -1];
typedef char EHCIPIPE_SIZE_CHECK[sizeof(EHCIPIPE) <= 4096 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint QueueLink(const EHCIPIPE *pPipe)
{
	return DeviceAddress(&pPipe->Queue) | LINK_QUEUE;
}

//Has the transfer ended? The pieces are done one after the other, up to one that got less, or failed.
static void CheckTransfer(USBTRANSFER *pTransfer)
{
	USBPIPE *pUsbPipe = pTransfer->pPipe;
	EHCIPIPE *pPipe = (EHCIPIPE *)pUsbPipe->pHostPipe;
	const bool bControl = (pUsbPipe->uType == USB_CONTROL);
	uint uMoved = 0;
	for(uint uPiece = 0; uPiece < pPipe->uPieces; uPiece++)
	{
		const uint uToken = pPipe->Pieces[uPiece].uToken;
		if(uToken & TOKEN_ACTIVE)
		{
			return;
		}
		if(uToken & TOKEN_HALTED)
		{
			UsbFinish(pTransfer, TOKEN_STALLED(uToken) ? USB_STALL : USB_ERROR, 0);
			return;
		}
		const uint uLeft = TOKEN_LEFT(uToken);
		if(!bControl || (uPiece > 0 && uPiece < pPipe->uPieces - 1))
		{
			uMoved += pPipe->uSizes[uPiece] - ((uLeft < pPipe->uSizes[uPiece]) ? uLeft : pPipe->uSizes[uPiece]);
			if(uLeft && !bControl)
			{
				break;
			}
		}
	}
	UsbFinish(pTransfer, USB_DONE, uMoved);
}

static void Ehci_Check(HOST *pHost)
{
	USBTRANSFER *pNext;
	for(USBTRANSFER *pTransfer = pHost->pPending; pTransfer; pTransfer = pNext)
	{
		pNext = pTransfer->pNext; //It can be started again at once, which puts it at the front.
		CheckTransfer(pTransfer);
	}
}

static bool Ehci_Acknowledge(HOST *pHost)
{
	EHCI *pEhci = (EHCI *)pHost->pData;
	const uint uStatus = UsbRead(pEhci->pOperational, OP_STATUS);
	const uint uReasons = uStatus & (STATUS_DONE | STATUS_ERROR | STATUS_PORTS);
	if(uStatus == 0xFFFFFFFFu || !uReasons)
	{
		return false;
	}
	UsbWrite(pEhci->pOperational, OP_STATUS, uReasons);
	(void)UsbRead(pEhci->pOperational, OP_STATUS);
	if(uReasons & STATUS_PORTS)
	{
		pHost->Ports.bChanged = true;
		USB::Wake();
	}
	return true;
}

static void Ehci_EnableInterrupts(HOST *pHost)
{
	EHCI *pEhci = (EHCI *)pHost->pData;
	UsbWrite(pEhci->pOperational, OP_STATUS, STATUS_DONE | STATUS_ERROR | STATUS_PORTS);
	UsbWrite(pEhci->pOperational, OP_INTERRUPTS, STATUS_DONE | STATUS_ERROR | STATUS_PORTS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A page with a queue that has nothing to do.
static EHCIPIPE *MakeQueue(void)
{
	EHCIPIPE *pPipe = (EHCIPIPE *)UsbPages(1);
	if(pPipe)
	{
		pPipe->Queue.uNextQueue = LINK_END;
		pPipe->Queue.uNext = LINK_END;
		pPipe->Queue.uShort = LINK_END;
	}
	return pPipe;
}

static void TakeFromBios(HOST *pHost)
{
	uint uOffset = (UsbRead(pHost->pRegisters, CAP_PARAMS2) >> 8) & 0xFF;
	for(uint uTry = 0; uOffset >= 0x40 && uTry < 16; uTry++)
	{
		const uint uValue = PCI::Read(&pHost->Pci, uOffset);
		if((uValue & 0xFF) == 1)
		{
			if(uValue & LEGACY_BIOS)
			{
				PCI::Write(&pHost->Pci, uOffset, uValue | LEGACY_SYSTEM);
				for(uint uWait = 0; uWait < 100 && (PCI::Read(&pHost->Pci, uOffset) & LEGACY_BIOS); uWait++)
				{
					Sleep(10);
				}
				if(PCI::Read(&pHost->Pci, uOffset) & LEGACY_BIOS)
				{
					Serial->Log("USB: the BIOS does not let go of the EHCI controller, taking it.");
					PCI::Write(&pHost->Pci, uOffset, (uValue & ~LEGACY_BIOS) | LEGACY_SYSTEM);
				}
			}
			PCI::Write(&pHost->Pci, uOffset + 4, 0xE0000000u); //Nothing interrupts the BIOS anymore.
		}
		uOffset = (uValue >> 8) & 0xFF;
	}
}

static bool Ehci_Start(HOST *pHost)
{
	EHCI *pEhci = (EHCI *)calloc(sizeof(EHCI), 1);
	const uint uLength = UsbRead(pHost->pRegisters, 0) & 0xFF;
	if(!pEhci || uLength == 0xFF || uLength < 0x0C)
	{
		return false;
	}
	pHost->pData = pEhci;
	pEhci->pOperational = pHost->pRegisters + uLength;
	volatile byte *pOperational = pEhci->pOperational;
	const uint uParams = UsbRead(pHost->pRegisters, CAP_PARAMS1);
	pHost->uPorts = uParams & 15;
	pHost->uMaxBytes = MAX_BYTES;

	TakeFromBios(pHost);
	UsbWrite(pOperational, OP_INTERRUPTS, 0);
	UsbWrite(pOperational, OP_COMMAND, UsbRead(pOperational, OP_COMMAND) & ~(COMMAND_RUN | COMMAND_PERIODIC | COMMAND_ASYNC));
	(void)UsbWaitRegister(pOperational, OP_STATUS, STATUS_HALTED, STATUS_HALTED, 100);
	UsbWrite(pOperational, OP_COMMAND, COMMAND_RESET);
	if(!UsbWaitRegister(pOperational, OP_COMMAND, COMMAND_RESET, 0, 1000))
	{
		return false;
	}

	EHCIPIPE *pStop = MakeQueue(); //Only its first piece is used.
	pEhci->pFrames = (uint *)UsbPages(1);
	if(!pStop || !pEhci->pFrames)
	{
		return false;
	}
	pEhci->pStop = &pStop->Pieces[0];
	pEhci->pStop->uNext = LINK_END;
	pEhci->pStop->uShort = LINK_END;
	for(uint uList = 0; uList <= PERIODS; uList++)
	{
		if(!(pEhci->Lists[uList] = MakeQueue()))
		{
			return false;
		}
		QUEUEHEAD *pQueue = &pEhci->Lists[uList]->Queue;
		pQueue->uToken = TOKEN_HALTED;
		pQueue->uDevice = QUEUE_HIGH_SPEED | (64u << 16);
		pQueue->uHub = 1u << 30;
		if(uList == PERIODS)
		{
			pQueue->uDevice |= QUEUE_FIRST;
			pQueue->uNextQueue = QueueLink(pEhci->Lists[uList]);
		}
		else{
			pQueue->uHub |= 1;
			pQueue->uNextQueue = uList ? QueueLink(pEhci->Lists[uList - 1]) : LINK_END; //The longer periods come first, and lead to the shorter ones.
		}
	}
	for(uint uFrame = 0; uFrame < FRAMES; uFrame++)
	{
		uint uList = 0;
		while(uList < PERIODS - 1 && !(uFrame & (1u << uList)))
		{
			uList++;
		}
		pEhci->pFrames[uFrame] = QueueLink(pEhci->Lists[uList]);
	}

	if(UsbRead(pHost->pRegisters, CAP_PARAMS2) & 1)
	{
		UsbWrite(pOperational, OP_SEGMENT, 0);
	}
	UsbWrite(pOperational, OP_PERIODIC, DeviceAddress(pEhci->pFrames));
	UsbWrite(pOperational, OP_ASYNC, DeviceAddress(&pEhci->Lists[PERIODS]->Queue));
	UsbWrite(pOperational, OP_FRAME, 0);
	UsbWrite(pOperational, OP_STATUS, STATUS_CLEAR);
	UsbWrite(pOperational, OP_COMMAND, COMMAND_FAST | COMMAND_RUN | COMMAND_PERIODIC | COMMAND_ASYNC);
	if(!UsbWaitRegister(pOperational, OP_STATUS, STATUS_HALTED, 0, 100))
	{
		return false;
	}
	UsbWrite(pOperational, OP_CONFIG, 1); //All ports come to this controller, until it gives them away.
	Sleep(5);
	for(uint uPort = 0; uPort < pHost->uPorts; uPort++)
	{
		const uint uStatus = UsbRead(pOperational, OP_PORTS + uPort * 4);
		if(!(uStatus & PORT_POWER))
		{
			UsbWrite(pOperational, OP_PORTS + uPort * 4, (uStatus & ~PORT_CHANGES) | PORT_POWER);
		}
	}
	return true;
}

static void Ehci_Stop(HOST *pHost)
{
	EHCI *pEhci = (EHCI *)pHost->pData;
	UsbWrite(pEhci->pOperational, OP_INTERRUPTS, 0);
	UsbWrite(pEhci->pOperational, OP_COMMAND, UsbRead(pEhci->pOperational, OP_COMMAND) & ~(COMMAND_RUN | COMMAND_PERIODIC | COMMAND_ASYNC));
	(void)UsbWaitRegister(pEhci->pOperational, OP_STATUS, STATUS_HALTED, STATUS_HALTED, 100);
	UsbWrite(pEhci->pOperational, OP_COMMAND, COMMAND_RESET);
	(void)UsbWaitRegister(pEhci->pOperational, OP_COMMAND, COMMAND_RESET, 0, 500);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Ehci_PortStatus(USBPORTS *pPorts, uint uPort)
{
	EHCI *pEhci = (EHCI *)pPorts->pHost->pData;
	const uint uRegister = OP_PORTS + (uPort - 1) * 4;
	const uint uStatus = UsbRead(pEhci->pOperational, uRegister);
	if(uStatus == 0xFFFFFFFFu)
	{
		return 0;
	}
	if(uStatus & PORT_CHANGES)
	{
		UsbWrite(pEhci->pOperational, uRegister, uStatus); //Writing them clears them.
	}
	if(uStatus & PORT_COMPANION)
	{
		return 0;
	}
	return ((uStatus & PORT_CONNECTED) ? USBPORT_CONNECTED : 0) | ((uStatus & PORT_CHANGE_CONNECT) ? USBPORT_CHANGED : 0);
}

static uint Ehci_ResetPort(USBPORTS *pPorts, uint uPort)
{
	EHCI *pEhci = (EHCI *)pPorts->pHost->pData;
	volatile byte *pOperational = pEhci->pOperational;
	const uint uRegister = OP_PORTS + (uPort - 1) * 4;
	uint uStatus = UsbRead(pOperational, uRegister) & ~PORT_CHANGES;
	if((uStatus & PORT_LINES) != PORT_LINES_LOW || (uStatus & PORT_ENABLED))
	{
		UsbWrite(pOperational, uRegister, (uStatus & ~PORT_ENABLED) | PORT_RESET);
		Sleep(55); //50, from the USB specification.
		UsbWrite(pOperational, uRegister, (UsbRead(pOperational, uRegister) & ~(PORT_CHANGES | PORT_RESET)));
		(void)UsbWaitRegister(pOperational, uRegister, PORT_RESET, 0, 10);
		Sleep(2);
		uStatus = UsbRead(pOperational, uRegister) & ~PORT_CHANGES;
		if((uStatus & (PORT_CONNECTED | PORT_ENABLED)) == (PORT_CONNECTED | PORT_ENABLED))
		{
			return USB_HIGH;
		}
		if(!(uStatus & PORT_CONNECTED))
		{
			return 0;
		}
	}
	UsbWrite(pOperational, uRegister, uStatus | PORT_COMPANION); //A slower device, for the controller next to this one. The port comes back when it is unplugged.
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts a queue in its list, after the first one.
static void Link(EHCI *pEhci, EHCIPIPE *pPipe)
{
	EHCIPIPE *pFirst = pEhci->Lists[pPipe->uList];
	pPipe->pNext = pFirst->pNext;
	pPipe->Queue.uNextQueue = pFirst->Queue.uNextQueue;
	UsbKeepOrder();
	pFirst->Queue.uNextQueue = QueueLink(pPipe);
	pFirst->pNext = pPipe;
}

//Takes a queue out of its list, and waits until the controller does not look at it anymore.
static void Unlink(HOST *pHost, EHCIPIPE *pPipe)
{
	EHCI *pEhci = (EHCI *)pHost->pData;
	MutexGuard Guard(&pHost->CommandLock);
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	EHCIPIPE *pBefore = pEhci->Lists[pPipe->uList];
	while(pBefore && pBefore->pNext != pPipe)
	{
		pBefore = pBefore->pNext;
	}
	if(pBefore)
	{
		pBefore->pNext = pPipe->pNext;
		pBefore->Queue.uNextQueue = pPipe->Queue.uNextQueue;
	}
	UsbKeepOrder();
	if(pPipe->uList == PERIODS && pHost->bRunning)
	{
		UsbWrite(pEhci->pOperational, OP_STATUS, STATUS_DOORBELL);
		UsbWrite(pEhci->pOperational, OP_COMMAND, UsbRead(pEhci->pOperational, OP_COMMAND) | COMMAND_DOORBELL);
	}
	KLock_Release(&pHost->Lock, uFlags);
	if(pPipe->uList != PERIODS)
	{
		Sleep(3); //The lists for the next two milliseconds can have been read already.
	}
	else if(pHost->bRunning && !UsbWaitRegister(pEhci->pOperational, OP_STATUS, STATUS_DOORBELL, STATUS_DOORBELL, 50))
	{
		Serial->Log("USB: the EHCI controller does not let go of a pipe.");
		Sleep(20);
	}
}

//Forgets what the queue was doing.
static void ClearQueue(EHCIPIPE *pPipe, bool bKeepToggle)
{
	const uint uToggle = bKeepToggle ? pPipe->Queue.uToken & TOKEN_TOGGLE : 0;
	pPipe->Queue.uNext = LINK_END;
	pPipe->Queue.uShort = LINK_END;
	pPipe->Queue.uToken = uToggle;
	pPipe->Queue.uCurrent = 0;
}

//Describes the device in the queue head.
static void DescribeQueue(const USBPIPE *pUsbPipe)
{
	const USBDEVICE *pDevice = pUsbPipe->pDevice;
	EHCIPIPE *pPipe = (EHCIPIPE *)pUsbPipe->pHostPipe;
	const bool bHigh = (pDevice->uSpeed == USB_HIGH);
	const bool bControl = (pUsbPipe->uType == USB_CONTROL);
	uint uDevice = pDevice->uAddress | ((uint)(pUsbPipe->uEndpoint & 15) << 8) | ((uint)pUsbPipe->uMaxPacket << 16);
	uDevice |= bHigh ? QUEUE_HIGH_SPEED : (pDevice->uSpeed == USB_LOW) ? 1u << 12 : 0;
	uDevice |= bControl ? QUEUE_TOGGLES | (bHigh ? 0 : QUEUE_CONTROL) : 0;
	uint uHub = 1u << 30;
	if(pDevice->pTranslator)
	{
		uHub |= ((uint)pDevice->pTranslator->uAddress << 16) | ((uint)pDevice->uTranslatorPort << 23);
	}
	if(pUsbPipe->uType == USB_INTERRUPT)
	{
		if(bHigh)
		{
			//In which eighths of a millisecond: every one, every second, every fourth, or once.
			uHub |= (pUsbPipe->uInterval <= 1) ? 0xFF : (pUsbPipe->uInterval == 2) ? 0x55 : (pUsbPipe->uInterval == 3) ? 0x11 : 0x01;
		}
		else{
			uHub |= 0x1C01; //Ask the hub in the first, and take the answer in one of the third to the fifth.
		}
	}
	else if(bHigh)
	{
		uDevice |= 4u << 28; //How often it is asked again in one round when it is not ready.
	}
	pPipe->Queue.uDevice = uDevice;
	pPipe->Queue.uHub = uHub;
}

static bool Ehci_OpenPipe(USBPIPE *pUsbPipe)
{
	HOST *pHost = pUsbPipe->pDevice->pHost;
	EHCIPIPE *pPipe = MakeQueue();
	pUsbPipe->pHostPipe = pPipe;
	if(!pPipe)
	{
		return false;
	}
	pPipe->uList = PERIODS;
	if(pUsbPipe->uType == USB_INTERRUPT)
	{
		//The largest period that is not longer than the device wants, in milliseconds.
		uint uWanted = pUsbPipe->uInterval;
		if(pUsbPipe->pDevice->uSpeed == USB_HIGH)
		{
			uWanted = (uWanted <= 4) ? 1 : (uWanted >= 9) ? 32 : 1u << (uWanted - 4);
		}
		for(pPipe->uList = 0; pPipe->uList < PERIODS - 1 && (2u << pPipe->uList) <= uWanted; pPipe->uList++)
		{
		}
	}
	DescribeQueue(pUsbPipe);
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	Link((EHCI *)pHost->pData, pPipe);
	KLock_Release(&pHost->Lock, uFlags);
	return true;
}

static void Ehci_ClosePipe(USBPIPE *pUsbPipe)
{
	if(pUsbPipe->pHostPipe)
	{
		Unlink(pUsbPipe->pDevice->pHost, (EHCIPIPE *)pUsbPipe->pHostPipe);
		UsbFreePages((byte *)pUsbPipe->pHostPipe, 1);
		pUsbPipe->pHostPipe = NULL;
	}
}

static bool Ehci_AddDevice(USBDEVICE *pDevice)
{
	return Ehci_OpenPipe(&pDevice->Control);
}

static void Ehci_RemoveDevice(USBDEVICE *pDevice)
{
	Ehci_ClosePipe(&pDevice->Control);
}

//Takes the queue out to change it, since the controller may have a copy of it.
static void ChangeQueue(USBPIPE *pUsbPipe, bool bKeepToggle)
{
	HOST *pHost = pUsbPipe->pDevice->pHost;
	EHCIPIPE *pPipe = (EHCIPIPE *)pUsbPipe->pHostPipe;
	Unlink(pHost, pPipe);
	ClearQueue(pPipe, bKeepToggle);
	DescribeQueue(pUsbPipe);
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	Link((EHCI *)pHost->pData, pPipe);
	KLock_Release(&pHost->Lock, uFlags);
}

static bool Ehci_ChangeDevice(USBDEVICE *pDevice)
{
	ChangeQueue(&pDevice->Control, false);
	return true;
}

static void Ehci_Cancel(USBTRANSFER *pTransfer)
{
	//It can have ended meanwhile, but what it has moved is not lost then: Check() reads the pieces and not the queue.
	ChangeQueue(pTransfer->pPipe, true);
}

static void Ehci_ResetPipe(USBPIPE *pUsbPipe)
{
	ChangeQueue(pUsbPipe, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a piece to the transfer. The last one that was added leads to it.
static void AddPiece(EHCI *pEhci, EHCIPIPE *pPipe, uint uAddress, uint uBytes, uint uToken)
{
	TRANSFERPIECE *pPiece = &pPipe->Pieces[pPipe->uPieces];
	pPiece->uNext = LINK_END;
	pPiece->uShort = DeviceAddress(pEhci->pStop);
	for(uint uPage = 0; uPage < 5; uPage++)
	{
		pPiece->uPages[uPage] = uBytes ? (uPage ? (uAddress & ~(USB_PAGE - 1)) + uPage * USB_PAGE : uAddress) : 0;
		pPiece->uPagesHigh[uPage] = 0;
	}
	pPiece->uToken = uToken | (uBytes << 16) | TOKEN_TRIES | TOKEN_ACTIVE;
	if(pPipe->uPieces)
	{
		pPipe->Pieces[pPipe->uPieces - 1].uNext = DeviceAddress(pPiece);
	}
	pPipe->uSizes[pPipe->uPieces++] = uBytes;
}

static bool Ehci_Submit(USBTRANSFER *pTransfer)
{
	USBPIPE *pUsbPipe = pTransfer->pPipe;
	EHCI *pEhci = (EHCI *)pUsbPipe->pDevice->pHost->pData;
	EHCIPIPE *pPipe = (EHCIPIPE *)pUsbPipe->pHostPipe;
	const uint uData = pTransfer->uBytes ? DeviceAddress(pTransfer->pData) : 0;
	if(!pPipe || (pPipe->Queue.uToken & TOKEN_HALTED))
	{
		return false; //ResetPipe() was not called.
	}

	//The queue must not go on from the last transfer while the pieces change.
	const uint uToggle = pPipe->Queue.uToken & TOKEN_TOGGLE;
	pPipe->Queue.uNext = LINK_END;
	UsbKeepOrder();
	pPipe->Queue.uShort = LINK_END;
	pPipe->Queue.uToken = uToggle;
	UsbKeepOrder();

	pPipe->uPieces = 0;
	if(pUsbPipe->uType == USB_CONTROL)
	{
		const bool bIn = (pTransfer->Setup.uType & USB_IN) != 0;
		pPipe->Setup = pTransfer->Setup;
		AddPiece(pEhci, pPipe, DeviceAddress(&pPipe->Setup), sizeof(USBSETUP), TOKEN_SETUP);
		if(pTransfer->uBytes)
		{
			AddPiece(pEhci, pPipe, uData, pTransfer->uBytes, (bIn ? TOKEN_IN : TOKEN_OUT) | TOKEN_TOGGLE);
		}
		AddPiece(pEhci, pPipe, 0, 0, ((bIn && pTransfer->uBytes) ? TOKEN_OUT : TOKEN_IN) | TOKEN_TOGGLE | TOKEN_TELL);
		for(uint uPiece = 0; uPiece + 1 < pPipe->uPieces; uPiece++)
		{
			pPipe->Pieces[uPiece].uShort = DeviceAddress(&pPipe->Pieces[pPipe->uPieces - 1]); //Less data is no reason to leave out the last stage.
		}
	}
	else{
		const uint uToken = (pUsbPipe->uEndpoint & USB_IN) ? TOKEN_IN : TOKEN_OUT;
		uint uDone = 0;
		do
		{
			const uint uPart = (pTransfer->uBytes - uDone < PIECE_BYTES) ? pTransfer->uBytes - uDone : PIECE_BYTES;
			//Each one tells, because a short one can be the last.
			AddPiece(pEhci, pPipe, uData + uDone, uPart, uToken | TOKEN_TELL);
			uDone += uPart;
		} while(uDone < pTransfer->uBytes);
	}
	UsbKeepOrder();
	pPipe->Queue.uNext = DeviceAddress(&pPipe->Pieces[0]);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const USBHOSTDRIVER gEhciDriver = { "EHCI", Ehci_Start, Ehci_Stop, Ehci_EnableInterrupts, Ehci_Acknowledge, Ehci_Check, Ehci_PortStatus, Ehci_ResetPort,
	Ehci_AddDevice, Ehci_RemoveDevice, Ehci_ChangeDevice, Ehci_OpenPipe, Ehci_ClosePipe, Ehci_Submit, Ehci_Cancel, Ehci_ResetPipe, false };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _XHCI_CPP_
#define _XHCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for xHCI controllers, which PCs since about 2012 have, for devices of every speed. See UsbHost.h, and the "eXtensible Host Controller
        Interface for Universal Serial Bus" specification of Intel, which the names of the registers come from.

    Everything goes through rings of TRBs, which are blocks of 16 bytes: this driver writes commands to one ring, and the transfers of each pipe to a ring of
        its own. The controller writes what happened to the event ring. Each block has a bit that says whether it is new. What it means changes each
        time the ring starts over, so nobody has to clear old blocks.

    The controller knows the devices: each has a "slot", with its state and that of its pipes in memory (the "contexts"). It also gives them their address.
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

//The registers that say what the controller can do.
#define CAP_LENGTH			0x00	//Where the others start, and the version in the upper half.
#define CAP_PARAMS1			0x04
#define CAP_PARAMS2			0x08
#define CAP_PARAMS3			0x10
#define CAP_DOORBELLS		0x14
#define CAP_RUNTIME			0x18

//The operational registers.
#define OP_COMMAND			0x00
#define OP_STATUS			0x04
#define OP_PAGE_SIZE		0x08
#define OP_COMMAND_RING		0x18
#define OP_CONTEXTS			0x30
#define OP_CONFIG			0x38
#define OP_PORTS			0x400	//16 bytes for each.

#define COMMAND_RUN			(1u << 0)
#define COMMAND_RESET		(1u << 1)
#define COMMAND_INTERRUPTS	(1u << 2)
#define STATUS_HALTED		(1u << 0)
#define STATUS_BROKEN		(1u << 2)
#define STATUS_INTERRUPT	(1u << 3)
#define STATUS_NOT_READY	(1u << 11)
#define STATUS_CLEAR		0x0000041Cu	//What is cleared by writing it.

#define RING_CYCLE			(1u << 0)
#define RING_ABORT			(1u << 2)
#define RING_RUNNING		(1u << 3)

//Of the first interrupter, in the runtime registers.
#define INT_MANAGEMENT		0x20
#define INT_MODERATION		0x24
#define INT_TABLE_SIZE		0x28
#define INT_TABLE			0x30
#define INT_DEQUEUE			0x38
#define INT_PENDING			(1u << 0)
#define INT_ENABLE			(1u << 1)
#define INT_BUSY			(1u << 3)

#define PORT_CONNECTED		(1u << 0)
#define PORT_ENABLED		(1u << 1)	//Writing 1 disables it.
#define PORT_RESET			(1u << 4)
#define PORT_LINK			(15u << 5)
#define PORT_LINK_INACTIVE	(6u << 5)
#define PORT_LINK_TEST		(10u << 5)
#define PORT_POWER			(1u << 9)
#define PORT_CHANGE_CONNECT	(1u << 17)
#define PORT_CHANGE_RESET	(1u << 21)
#define PORT_CHANGE_WARM	(1u << 19)
#define PORT_CHANGES		0x00FE0000u
#define PORT_WARM_RESET		(1u << 31)
#define PORT_KEEP			0x0E00C200u	//What stays as it is when the register is written: the power, the lights, and what wakes the PC.

//Extended capabilities.
#define EXT_LEGACY			1
#define EXT_PROTOCOL		2
#define LEGACY_BIOS			(1u << 16)
#define LEGACY_SYSTEM		(1u << 24)
#define LEGACY_SMI_KEEP		0x000E1FEEu	//Bits that are reserved, the others turn off what interrupts the BIOS.
#define LEGACY_SMI_CLEAR	0xE0000000u

//Types of TRBs, and their bits.
#define TRB_TYPE(uType)		((uint)(uType) << 10)
#define TRB_NORMAL			1
#define TRB_SETUP			2
#define TRB_DATA			3
#define TRB_STATUS			4
#define TRB_LINK			6
#define TRB_ENABLE_SLOT		9
#define TRB_DISABLE_SLOT	10
#define TRB_ADDRESS			11
#define TRB_CONFIGURE		12
#define TRB_EVALUATE		13
#define TRB_RESET_PIPE		14
#define TRB_STOP_PIPE		15
#define TRB_SET_DEQUEUE		16
#define TRB_EVENT_TRANSFER	32
#define TRB_EVENT_COMMAND	33
#define TRB_EVENT_PORT		34
#define TRB_CYCLE			(1u << 0)
#define TRB_TOGGLE			(1u << 1)	//Of a link: the meaning of the cycle bit changes.
#define TRB_SHORT			(1u << 2)	//Tell about a packet that was shorter.
#define TRB_CHAIN			(1u << 4)	//The next one belongs to it.
#define TRB_TELL			(1u << 5)	//Tell when it is done.
#define TRB_IMMEDIATE		(1u << 6)	//The data is in the TRB itself.
#define TRB_IN				(1u << 16)
#define TRB_BYTES			0x0001FFFFu

//Why there is an event.
#define CODE_SUCCESS		1
#define CODE_STALL			6
#define CODE_SHORT			13
#define CODE_RING_STOPPED	24
#define CODE_STOPPED		26			//And the next two.

#define RING_TRBS			256			//One page. The last one is the link to the first.
#define COMMAND_TIMEOUT		2000
#define ADDRESS_TIMEOUT		5000		//This command waits for the device.
#define TRB_MAX_BYTES		0x10000u	//Of one TRB, which may not cross such an address either.

//The state of a pipe in its context.
#define PIPE_RUNNING		1
#define PIPE_HALTED			2

#define PCI_INTEL			0x8086
#define INTEL_USB2_ROUTE	0xD0		//Which ports go to this controller instead of EHCI, and which could.
#define INTEL_USB2_MASK		0xD4
#define INTEL_USB3_ENABLE	0xD8
#define INTEL_USB3_MASK		0xDC

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Trb {
	volatile uint uLow;
	volatile uint uHigh;
	volatile uint uStatus;
	volatile uint uFlags;
} TRB;

typedef struct _tag_Ring {
	TRB *pTrbs;
	uint uNext;						//Where the next one goes.
	uint uCycle;					//The bit that makes it new.
} RING;

typedef struct _tag_Xhci {
	volatile byte *pOperational;
	volatile byte *pRuntime;
	volatile byte *pDoorbells;
	uint uVersion;
	uint uSlots;
	uint uContextBytes;				//32 or 64.
	volatile ui64 *pContexts;		//Of each slot.
	RING Commands;
	TRB *pEvents;
	uint uNextEvent;
	uint uEventCycle;
	uint uCommandAddress;			//Of the command that is on its way, 0 if there is none.
	uint uCommandCode;
	uint uCommandSlot;
	WAITQUEUE CommandQueue;
	bool bDead;						//It does not answer to commands anymore.
	bool bUsb3[USB_MAX_PORTS + 1];
	struct _tag_Slot *pSlots[256];
} XHCI;

typedef struct _tag_Slot {
	uint uSlot;
	byte *pInput;					//What this driver wants, for a command.
	volatile byte *pOutput;			//What the controller has made of it.
	USBPIPE *Pipes[32];
} SLOT;

typedef struct _tag_Xhci_Pipe {
	RING Ring;
	uint uNumber;					//Of the pipe in its slot: 1 is the control pipe, then 2 for each endpoint, the one to the PC is the second.
	uint uFirst;					//The TRBs of the transfer.
	uint uCount;
	uint uMoved;					//For a control transfer: what its data stage has moved.
} XHCIPIPE;

//Fails to compile if the size is wrong.
typedef char TRB_SIZE_CHECK[sizeof(TRB) == 16 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WriteAddress(volatile byte *pRegisters, uint uRegister, uint uValue)
{
	UsbWrite(pRegisters, uRegister, uValue);
	UsbWrite(pRegisters, uRegister + 4, 0);
}

static bool MakeRing(RING *pRing)
{
	pRing->pTrbs = (TRB *)UsbPages(1);
	pRing->uNext = 0;
	pRing->uCycle = 1;
	return pRing->pTrbs != NULL;
}

//Adds a TRB. With bHold it is not new yet: the first one of several is released with Release() when all are there.
static uint Put(RING *pRing, uint uLow, uint uHigh, uint uStatus, uint uFlags, bool bHold)
{
	if(pRing->uNext == RING_TRBS - 1)
	{
		//A link belongs to the transfer if the TRBs before and after it do. This one comes in the middle if its predecessor has the chain bit.
		TRB *pLink = &pRing->pTrbs[RING_TRBS - 1];
		pLink->uLow = DeviceAddress(pRing->pTrbs);
		pLink->uHigh = 0;
		pLink->uStatus = 0;
		UsbKeepOrder();
		pLink->uFlags = TRB_TYPE(TRB_LINK) | TRB_TOGGLE | (pRing->pTrbs[RING_TRBS - 2].uFlags & TRB_CHAIN) | pRing->uCycle;
		pRing->uNext = 0;
		pRing->uCycle ^= 1;
	}
	const uint uIndex = pRing->uNext++;
	TRB *pTrb = &pRing->pTrbs[uIndex];
	pTrb->uLow = uLow;
	pTrb->uHigh = uHigh;
	pTrb->uStatus = uStatus;
	UsbKeepOrder();
	pTrb->uFlags = uFlags | (bHold ? pRing->uCycle ^ 1 : pRing->uCycle);
	return uIndex;
}

static void Release(RING *pRing, uint uIndex)
{
	UsbKeepOrder();
	pRing->pTrbs[uIndex].uFlags ^= TRB_CYCLE;
}

static void RingDoorbell(XHCI *pXhci, uint uSlot, uint uTarget)
{
	UsbKeepOrder();
	UsbWrite(pXhci->pDoorbells, uSlot * 4, uTarget);
}

//A part of the contexts of a device. In the input there is one more at the start, which says what to change.
static volatile uint *Context(const XHCI *pXhci, volatile byte *pContexts, uint uIndex)
{
	return (volatile uint *)(pContexts + uIndex * pXhci->uContextBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which TRB of the transfer the event is about, or -1: an old event.
static int FindTrb(const XHCIPIPE *pHostPipe, uint uAddress)
{
	const uint uStart = DeviceAddress(pHostPipe->Ring.pTrbs);
	if(uAddress < uStart || uAddress >= uStart + (RING_TRBS - 1) * sizeof(TRB))
	{
		return -1;
	}
	const uint uIndex = (uAddress - uStart) / sizeof(TRB);
	const uint uNumber = (uIndex + (RING_TRBS - 1) - pHostPipe->uFirst) % (RING_TRBS - 1);
	return (uNumber < pHostPipe->uCount) ? (int)uNumber : -1;
}

//Something happened on a pipe.
static void TransferEvent(XHCI *pXhci, const TRB *pEvent)
{
	const uint uCode = pEvent->uStatus >> 24;
	const uint uLeft = pEvent->uStatus & 0x00FFFFFF;		//That were not moved, of this TRB.
	SLOT *pSlot = pXhci->pSlots[pEvent->uFlags >> 24];
	USBPIPE *pPipe = pSlot ? pSlot->Pipes[(pEvent->uFlags >> 16) & 31] : NULL;
	USBTRANSFER *pTransfer = pPipe ? pPipe->pActive : NULL;
	if(!pTransfer || (uCode >= CODE_STOPPED && uCode <= CODE_STOPPED + 2))
	{
		return; //Nobody waits, or Cancel() stopped it.
	}
	XHCIPIPE *pHostPipe = (XHCIPIPE *)pPipe->pHostPipe;
	const int iTrb = FindTrb(pHostPipe, pEvent->uLow);
	if(iTrb < 0)
	{
		return;
	}
	if(uCode != CODE_SUCCESS && uCode != CODE_SHORT)
	{
		UsbFinish(pTransfer, (uCode == CODE_STALL) ? USB_STALL : USB_ERROR, 0);
		return;
	}

	const uint uIndex = (pHostPipe->uFirst + iTrb) % (RING_TRBS - 1);
	const uint uBytes = pHostPipe->Ring.pTrbs[uIndex].uStatus & TRB_BYTES;
	if(pPipe->uType == USB_CONTROL)
	{
		if(iTrb == (int)pHostPipe->uCount - 1)
		{
			UsbFinish(pTransfer, USB_DONE, pHostPipe->uMoved);
		}
		else if(iTrb > 0)
		{
			pHostPipe->uMoved = (uLeft < uBytes) ? uBytes - uLeft : 0; //The data was shorter. The last stage comes next.
		}
		return;
	}
	if(uCode == CODE_SUCCESS && iTrb != (int)pHostPipe->uCount - 1)
	{
		return;
	}
	uint uMoved = (uLeft < uBytes) ? uBytes - uLeft : 0;
	for(int iBefore = 0; iBefore < iTrb; iBefore++)
	{
		uMoved += pHostPipe->Ring.pTrbs[(pHostPipe->uFirst + iBefore) % (RING_TRBS - 1)].uStatus & TRB_BYTES;
	}
	UsbFinish(pTransfer, USB_DONE, uMoved);
}

static void Xhci_Check(HOST *pHost)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	bool bAny = false;
	for(;;)
	{
		const TRB *pEvent = &pXhci->pEvents[pXhci->uNextEvent];
		const uint uFlags = pEvent->uFlags;
		if((uFlags & TRB_CYCLE) != pXhci->uEventCycle)
		{
			break;
		}
		UsbKeepOrder(); //The rest of it is only read after the bit that says that it is new.
		const uint uType = (uFlags >> 10) & 63;
		if(uType == TRB_EVENT_TRANSFER)
		{
			TransferEvent(pXhci, pEvent);
		}
		else if(uType == TRB_EVENT_COMMAND)
		{
			if(pXhci->uCommandAddress && pEvent->uLow == pXhci->uCommandAddress && (pEvent->uStatus >> 24) != CODE_RING_STOPPED)
			{
				pXhci->uCommandCode = pEvent->uStatus >> 24;
				pXhci->uCommandSlot = uFlags >> 24;
				pXhci->uCommandAddress = 0;
				Scheduler::WakeAll(&pXhci->CommandQueue);
			}
		}
		else if(uType == TRB_EVENT_PORT)
		{
			pHost->Ports.bChanged = true;
			USB::Wake();
		}
		if(++pXhci->uNextEvent == RING_TRBS)
		{
			pXhci->uNextEvent = 0;
			pXhci->uEventCycle ^= 1;
		}
		bAny = true;
	}
	if(bAny)
	{
		WriteAddress(pXhci->pRuntime, INT_DEQUEUE, DeviceAddress(&pXhci->pEvents[pXhci->uNextEvent]) | INT_BUSY); //It may use them again.
	}
}

static bool Xhci_Acknowledge(HOST *pHost)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	const uint uStatus = UsbRead(pXhci->pOperational, OP_STATUS);
	const uint uManagement = UsbRead(pXhci->pRuntime, INT_MANAGEMENT);
	if(uStatus == 0xFFFFFFFFu || (!(uStatus & STATUS_INTERRUPT) && !(uManagement & INT_PENDING)))
	{
		return false; //Another controller, or this one is gone.
	}
	UsbWrite(pXhci->pOperational, OP_STATUS, STATUS_INTERRUPT);
	UsbWrite(pXhci->pRuntime, INT_MANAGEMENT, INT_PENDING | INT_ENABLE);
	(void)UsbRead(pXhci->pRuntime, INT_MANAGEMENT);
	//It only interrupts again after INT_BUSY was cleared, also if Check() finds nothing new.
	WriteAddress(pXhci->pRuntime, INT_DEQUEUE, DeviceAddress(&pXhci->pEvents[pXhci->uNextEvent]) | INT_BUSY);
	return true;
}

static void Xhci_EnableInterrupts(HOST *pHost)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	UsbWrite(pXhci->pRuntime, INT_MODERATION, 500); //In units of 250 nanoseconds: at most 8,000 interrupts a second.
	//First what is left from before. Else the controller could raise its line for that at once, and not have a reason anymore that Acknowledge() can clear.
	UsbWrite(pXhci->pOperational, OP_STATUS, STATUS_INTERRUPT);
	UsbWrite(pXhci->pRuntime, INT_MANAGEMENT, INT_PENDING | INT_ENABLE);
	UsbWrite(pXhci->pOperational, OP_COMMAND, UsbRead(pXhci->pOperational, OP_COMMAND) | COMMAND_INTERRUPTS);
	WriteAddress(pXhci->pRuntime, INT_DEQUEUE, DeviceAddress(&pXhci->pEvents[pXhci->uNextEvent]) | INT_BUSY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool CommandEnded(void *pContext)
{
	return ((const XHCI *)pContext)->uCommandAddress == 0;
}

//Runs a command, and waits for it. Returns why it ended, CODE_SUCCESS if it worked, or 0 if it did not end.
static uint Command(HOST *pHost, uint uType, uint uAddress, uint uFlags, uint *pSlot = NULL, uint uTimeout = COMMAND_TIMEOUT)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	MutexGuard Guard(&pHost->CommandLock);
	if(pXhci->bDead || !pHost->bRunning)
	{
		return 0;
	}
	const uint uIrqFlags = KLock_Acquire(&pHost->Lock);
	const uint uIndex = Put(&pXhci->Commands, uAddress, 0, 0, TRB_TYPE(uType) | uFlags, true);
	pXhci->uCommandAddress = DeviceAddress(&pXhci->Commands.pTrbs[uIndex]);
	Release(&pXhci->Commands, uIndex);
	RingDoorbell(pXhci, 0, 0);
	KLock_Release(&pHost->Lock, uIrqFlags);

	if(!UsbWait(pHost, &pXhci->CommandQueue, CommandEnded, pXhci, uTimeout))
	{
		//Give it up. The ring goes on with the next command after that.
		Serial->Log("USB: the xHCI controller did not finish command %u.", uType);
		const bool bRuns = (UsbRead(pXhci->pOperational, OP_COMMAND_RING) & RING_RUNNING) != 0; //Else this would change where the ring is.
		if(bRuns)
		{
			WriteAddress(pXhci->pOperational, OP_COMMAND_RING, RING_ABORT);
		}
		if(!bRuns || !UsbWait(pHost, &pXhci->CommandQueue, CommandEnded, pXhci, COMMAND_TIMEOUT)
			|| !UsbWaitRegister(pXhci->pOperational, OP_COMMAND_RING, RING_RUNNING, 0, 1000))
		{
			pXhci->bDead = true;
			Serial->Log("USB: it does not answer anymore, status 0x%x.", UsbRead(pXhci->pOperational, OP_STATUS));
		}
		return 0;
	}
	if(pSlot)
	{
		*pSlot = pXhci->uCommandSlot;
	}
	return pXhci->uCommandCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Calls pFound for each extended capability.
static void EachCapability(HOST *pHost, void (*pFound)(HOST *pHost, uint uOffset, uint uValue))
{
	uint uOffset = (UsbRead(pHost->pRegisters, CAP_PARAMS3) >> 16) * 4;
	for(uint uTry = 0; uOffset && uOffset + 16 <= pHost->uRegisterBytes && uTry < 64; uTry++)
	{
		const uint uValue = UsbRead(pHost->pRegisters, uOffset);
		pFound(pHost, uOffset, uValue);
		const uint uNext = ((uValue >> 8) & 0xFF) * 4;
		uOffset = uNext ? uOffset + uNext : 0;
	}
}

static void TakeFromBios(HOST *pHost, uint uOffset, uint uValue)
{
	if((uValue & 0xFF) != EXT_LEGACY)
	{
		return;
	}
	if(uValue & LEGACY_BIOS)
	{
		UsbWrite(pHost->pRegisters, uOffset, uValue | LEGACY_SYSTEM);
		if(!UsbWaitRegister(pHost->pRegisters, uOffset, LEGACY_BIOS, 0, 1000))
		{
			Serial->Log("USB: the BIOS does not let go of the xHCI controller, taking it.");
			UsbWrite(pHost->pRegisters, uOffset, (uValue & ~LEGACY_BIOS) | LEGACY_SYSTEM);
		}
	}
	const uint uControl = UsbRead(pHost->pRegisters, uOffset + 4);
	UsbWrite(pHost->pRegisters, uOffset + 4, (uControl & LEGACY_SMI_KEEP) | LEGACY_SMI_CLEAR);
}

//Which ports are for USB 3. A plug for both has two of them.
static void FindProtocol(HOST *pHost, uint uOffset, uint uValue)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	if((uValue & 0xFF) != EXT_PROTOCOL)
	{
		return;
	}
	const uint uPorts = UsbRead(pHost->pRegisters, uOffset + 8);
	const uint uFirst = uPorts & 0xFF;
	for(uint uPort = uFirst; uPort < uFirst + ((uPorts >> 8) & 0xFF) && uPort <= USB_MAX_PORTS; uPort++)
	{
		pXhci->bUsb3[uPort] = (uValue >> 24) >= 3;
	}
}

//Some chipsets of Intel can give their ports to this controller or to EHCI. Here they are faster.
static void TakeIntelPorts(HOST *pHost)
{
	const ushort uId = pHost->Pci.uDeviceId;
	if(pHost->Pci.uVendor != PCI_INTEL || (uId != 0x1E31 && uId != 0x8C31 && uId != 0x9C31 && uId != 0x8D31 && uId != 0x9CB1))
	{
		return;
	}
	PCI::Write(&pHost->Pci, INTEL_USB3_ENABLE, PCI::Read(&pHost->Pci, INTEL_USB3_MASK));
	PCI::Write(&pHost->Pci, INTEL_USB2_ROUTE, PCI::Read(&pHost->Pci, INTEL_USB2_MASK));
}

//The controller wants some memory for itself.
static bool GiveScratchPages(HOST *pHost)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	const uint uParams = UsbRead(pHost->pRegisters, CAP_PARAMS2);
	const uint uCount = (((uParams >> 21) & 31) << 5) | (uParams >> 27);
	if(!uCount)
	{
		return true;
	}
	ui64 *pList = (ui64 *)UsbPages((uCount * sizeof(ui64) + USB_PAGE - 1) / USB_PAGE);
	byte *pPages = (byte *)Mem->AllocPages(uCount, 0); //Up to 4 MB, too much for UsbPages(). It is given only once, when the kernel starts.
	if(!pList || !pPages)
	{
		return false;
	}
	for(uint uPage = 0; uPage < uCount; uPage++)
	{
		pList[uPage] = DeviceAddress(pPages + uPage * USB_PAGE);
	}
	pXhci->pContexts[0] = DeviceAddress(pList);
	return true;
}

static bool Xhci_Start(HOST *pHost)
{
	volatile byte *pRegisters = pHost->pRegisters;
	XHCI *pXhci = (XHCI *)calloc(sizeof(XHCI), 1);
	const uint uLength = UsbRead(pRegisters, CAP_LENGTH);
	const uint uDoorbells = UsbRead(pRegisters, CAP_DOORBELLS) & ~3u;
	const uint uRuntime = UsbRead(pRegisters, CAP_RUNTIME) & ~31u;
	if(!pXhci || uLength == 0xFFFFFFFFu || uDoorbells + 1024 > pHost->uRegisterBytes || uRuntime + 64 > pHost->uRegisterBytes)
	{
		return false;
	}
	pHost->pData = pXhci;
	pXhci->uVersion = uLength >> 16;
	pXhci->pOperational = pRegisters + (uLength & 0xFF);
	pXhci->pDoorbells = pRegisters + uDoorbells;
	pXhci->pRuntime = pRegisters + uRuntime;
	volatile byte *pOperational = pXhci->pOperational;

	EachCapability(pHost, TakeFromBios);
	(void)UsbWaitRegister(pOperational, OP_STATUS, STATUS_NOT_READY, 0, 1000);
	UsbWrite(pOperational, OP_COMMAND, UsbRead(pOperational, OP_COMMAND) & ~(COMMAND_RUN | COMMAND_INTERRUPTS));
	(void)UsbWaitRegister(pOperational, OP_STATUS, STATUS_HALTED, STATUS_HALTED, 100);
	UsbWrite(pOperational, OP_COMMAND, UsbRead(pOperational, OP_COMMAND) | COMMAND_RESET);
	Sleep(2); //Some of Intel hang when a register is read in the first millisecond.
	if(!UsbWaitRegister(pOperational, OP_COMMAND, COMMAND_RESET, 0, 2000) || !UsbWaitRegister(pOperational, OP_STATUS, STATUS_NOT_READY, 0, 2000)
		|| !(UsbRead(pOperational, OP_PAGE_SIZE) & 1))
	{
		return false;
	}

	const uint uParams = UsbRead(pRegisters, CAP_PARAMS1);
	pXhci->uSlots = uParams & 0xFF;
	pXhci->uContextBytes = (UsbRead(pRegisters, CAP_PARAMS3) & 4) ? 64 : 32;
	pHost->uPorts = uParams >> 24;
	pHost->uMaxBytes = 0x10000;
	EachCapability(pHost, FindProtocol);

	uint *pTable = (uint *)UsbPages(1);
	pXhci->pContexts = (volatile ui64 *)UsbPages(1);
	pXhci->pEvents = (TRB *)UsbPages(1);
	pXhci->uEventCycle = 1;
	if(!pTable || !pXhci->pContexts || !pXhci->pEvents || !MakeRing(&pXhci->Commands) || !GiveScratchPages(pHost))
	{
		return false;
	}
	pTable[0] = DeviceAddress(pXhci->pEvents);
	pTable[2] = RING_TRBS;

	UsbWrite(pOperational, OP_CONFIG, (UsbRead(pOperational, OP_CONFIG) & ~0xFFu) | pXhci->uSlots);
	WriteAddress(pOperational, OP_CONTEXTS, DeviceAddress(pXhci->pContexts));
	WriteAddress(pOperational, OP_COMMAND_RING, DeviceAddress(pXhci->Commands.pTrbs) | RING_CYCLE);
	UsbWrite(pXhci->pRuntime, INT_TABLE_SIZE, 1);
	WriteAddress(pXhci->pRuntime, INT_DEQUEUE, DeviceAddress(pXhci->pEvents));
	WriteAddress(pXhci->pRuntime, INT_TABLE, DeviceAddress(pTable)); //This starts the ring, so it is the last.
	UsbWrite(pOperational, OP_STATUS, STATUS_CLEAR);
	TakeIntelPorts(pHost);
	UsbWrite(pOperational, OP_COMMAND, UsbRead(pOperational, OP_COMMAND) | COMMAND_RUN);
	if(!UsbWaitRegister(pOperational, OP_STATUS, STATUS_HALTED, 0, 1000))
	{
		return false;
	}
	for(uint uPort = 0; uPort < pHost->uPorts; uPort++)
	{
		const uint uStatus = UsbRead(pOperational, OP_PORTS + uPort * 16);
		if(!(uStatus & PORT_POWER))
		{
			UsbWrite(pOperational, OP_PORTS + uPort * 16, (uStatus & PORT_KEEP) | PORT_POWER);
		}
	}
	return true;
}

static void Xhci_Stop(HOST *pHost)
{
	XHCI *pXhci = (XHCI *)pHost->pData;
	UsbWrite(pXhci->pOperational, OP_COMMAND, UsbRead(pXhci->pOperational, OP_COMMAND) & ~(COMMAND_RUN | COMMAND_INTERRUPTS));
	(void)UsbWaitRegister(pXhci->pOperational, OP_STATUS, STATUS_HALTED, STATUS_HALTED, 100);
	UsbWrite(pXhci->pOperational, OP_COMMAND, UsbRead(pXhci->pOperational, OP_COMMAND) | COMMAND_RESET);
	Sleep(2);
	(void)UsbWaitRegister(pXhci->pOperational, OP_COMMAND, COMMAND_RESET, 0, 500);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Xhci_PortStatus(USBPORTS *pPorts, uint uPort)
{
	XHCI *pXhci = (XHCI *)pPorts->pHost->pData;
	const uint uRegister = OP_PORTS + (uPort - 1) * 16;
	const uint uStatus = UsbRead(pXhci->pOperational, uRegister);
	if(uStatus == 0xFFFFFFFFu)
	{
		return 0;
	}
	if(uStatus & PORT_CHANGES)
	{
		UsbWrite(pXhci->pOperational, uRegister, (uStatus & PORT_KEEP) | (uStatus & PORT_CHANGES));
	}
	const uint uLink = uStatus & PORT_LINK;
	if(pXhci->bUsb3[uPort] && !(uStatus & PORT_RESET) && (uLink == PORT_LINK_INACTIVE || uLink == PORT_LINK_TEST))
	{
		UsbWrite(pXhci->pOperational, uRegister, (uStatus & PORT_KEEP) | PORT_WARM_RESET); //The connection is broken. The device appears again after this.
		return 0;
	}
	return ((uStatus & PORT_CONNECTED) ? USBPORT_CONNECTED : 0) | ((uStatus & PORT_CHANGE_CONNECT) ? USBPORT_CHANGED : 0);
}

static uint Xhci_ResetPort(USBPORTS *pPorts, uint uPort)
{
	XHCI *pXhci = (XHCI *)pPorts->pHost->pData;
	const uint uRegister = OP_PORTS + (uPort - 1) * 16;
	uint uStatus = UsbRead(pXhci->pOperational, uRegister);

	//A USB 3 device is ready without a reset. It only needs one if it did not answer.
	if(!pXhci->bUsb3[uPort] || !(uStatus & PORT_ENABLED) || pPorts->uTries[uPort] > 1)
	{
		UsbWrite(pXhci->pOperational, uRegister, (uStatus & PORT_KEEP) | PORT_RESET);
		(void)UsbWaitRegister(pXhci->pOperational, uRegister, PORT_CHANGE_RESET, PORT_CHANGE_RESET, 1000);
		(void)UsbWaitRegister(pXhci->pOperational, uRegister, PORT_RESET, 0, 100);
		(void)UsbWaitRegister(pXhci->pOperational, uRegister, PORT_ENABLED, PORT_ENABLED, 100);
		uStatus = UsbRead(pXhci->pOperational, uRegister);
		UsbWrite(pXhci->pOperational, uRegister, (uStatus & PORT_KEEP) | (uStatus & PORT_CHANGES & ~PORT_CHANGE_CONNECT));
	}
	if((uStatus & (PORT_CONNECTED | PORT_ENABLED)) != (PORT_CONNECTED | PORT_ENABLED))
	{
		return 0;
	}
	const uint uSpeed = (uStatus >> 10) & 15;
	return (uSpeed > USB_SUPER) ? USB_SUPER : uSpeed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Clears the input, and copies the slot from what the controller has. Returns the input of the slot itself.
static volatile uint *PrepareInput(XHCI *pXhci, SLOT *pSlot, uint uDrop, uint uAdd)
{
	memset(pSlot->pInput, 0, USB_PAGE);
	volatile uint *pControl = Context(pXhci, pSlot->pInput, 0);
	volatile uint *pInput = Context(pXhci, pSlot->pInput, 1);
	volatile uint *pOutput = Context(pXhci, pSlot->pOutput, 0);
	pControl[0] = uDrop;
	pControl[1] = uAdd;
	for(uint uWord = 0; uWord < 3; uWord++)
	{
		pInput[uWord] = pOutput[uWord];
	}
	return pInput;
}

//Describes a pipe in the input.
static void DescribePipe(XHCI *pXhci, SLOT *pSlot, const USBPIPE *pPipe)
{
	const XHCIPIPE *pHostPipe = (const XHCIPIPE *)pPipe->pHostPipe;
	const byte uSpeed = pPipe->pDevice->uSpeed;
	const bool bIn = (pPipe->uEndpoint & USB_IN) != 0;
	volatile uint *pContext = Context(pXhci, pSlot->pInput, pHostPipe->uNumber + 1);
	uint uInterval = 0;
	if(pPipe->uType == USB_INTERRUPT)
	{
		//As a power of two of 125 microseconds. The fast devices say it like that, the others in milliseconds.
		if(uSpeed == USB_HIGH || uSpeed == USB_SUPER)
		{
			uInterval = (pPipe->uInterval > 16) ? 15 : pPipe->uInterval ? pPipe->uInterval - 1 : 0;
		}
		else{
			for(uInterval = 3; uInterval < 10 && (2u << (uInterval - 3)) <= pPipe->uInterval; uInterval++)
			{
			}
		}
	}
	const uint uBurst = (uSpeed == USB_SUPER) ? pPipe->uBurst : 0;
	const uint uType = (pPipe->uType == USB_CONTROL) ? 4 : pPipe->uType + (bIn ? 4 : 0);
	pContext[0] = uInterval << 16;
	pContext[1] = (3u << 1) | (uType << 3) | (uBurst << 8) | ((uint)pPipe->uMaxPacket << 16);
	pContext[2] = DeviceAddress(&pHostPipe->Ring.pTrbs[pHostPipe->Ring.uNext]) | pHostPipe->Ring.uCycle;
	pContext[3] = 0;
	const uint uPayload = (pPipe->uType == USB_INTERRUPT) ? pPipe->uMaxPacket * (uBurst + 1) : 0;
	pContext[4] = ((pPipe->uType == USB_CONTROL) ? 8 : (pPipe->uType == USB_INTERRUPT) ? pPipe->uMaxPacket : 3072) | (uPayload << 16);
}

static XHCIPIPE *MakePipe(USBPIPE *pPipe)
{
	XHCIPIPE *pHostPipe = (XHCIPIPE *)calloc(sizeof(XHCIPIPE), 1);
	if(pHostPipe && !MakeRing(&pHostPipe->Ring))
	{
		free(pHostPipe);
		pHostPipe = NULL;
	}
	if(pHostPipe)
	{
		pHostPipe->uNumber = pPipe->uEndpoint ? (pPipe->uEndpoint & 15) * 2 + ((pPipe->uEndpoint & USB_IN) ? 1 : 0) : 1;
	}
	pPipe->pHostPipe = pHostPipe;
	return pHostPipe;
}

static void FreePipe(USBPIPE *pPipe)
{
	XHCIPIPE *pHostPipe = (XHCIPIPE *)pPipe->pHostPipe;
	if(pHostPipe)
	{
		UsbFreePages((byte *)pHostPipe->Ring.pTrbs, 1);
		free(pHostPipe);
		pPipe->pHostPipe = NULL;
	}
}

//The events find a pipe through its slot, so it is changed with the lock.
static void SetPipe(HOST *pHost, SLOT *pSlot, uint uNumber, USBPIPE *pPipe)
{
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	pSlot->Pipes[uNumber] = pPipe;
	KLock_Release(&pHost->Lock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Xhci_RemoveDevice(USBDEVICE *pDevice)
{
	HOST *pHost = pDevice->pHost;
	XHCI *pXhci = (XHCI *)pHost->pData;
	SLOT *pSlot = (SLOT *)pDevice->pHostDevice;
	if(pSlot)
	{
		const bool bFree = !pSlot->uSlot || Command(pHost, TRB_DISABLE_SLOT, 0, pSlot->uSlot << 24) == CODE_SUCCESS;
		const uint uFlags = KLock_Acquire(&pHost->Lock);
		pXhci->pSlots[pSlot->uSlot] = NULL;
		KLock_Release(&pHost->Lock, uFlags);
		if(!bFree)
		{
			return; //It could still write there, so that memory is lost.
		}
		pXhci->pContexts[pSlot->uSlot] = pSlot->uSlot ? 0 : pXhci->pContexts[0];
		UsbFreePages(pSlot->pInput, 1);
		UsbFreePages((byte *)pSlot->pOutput, 1);
		free(pSlot);
		pDevice->pHostDevice = NULL;
	}
	FreePipe(&pDevice->Control);
}

//Gives the device a slot, its control pipe and an address.
static bool Xhci_AddDevice(USBDEVICE *pDevice)
{
	HOST *pHost = pDevice->pHost;
	XHCI *pXhci = (XHCI *)pHost->pData;
	SLOT *pSlot = (SLOT *)calloc(sizeof(SLOT), 1);
	XHCIPIPE *pHostPipe = MakePipe(&pDevice->Control);
	pDevice->pHostDevice = pSlot;
	if(!pSlot || !pHostPipe || !(pSlot->pInput = UsbPages(1)) || !(pSlot->pOutput = UsbPages(1))
		|| Command(pHost, TRB_ENABLE_SLOT, 0, 0, &pSlot->uSlot) != CODE_SUCCESS)
	{
		if(pSlot)
		{
			pSlot->uSlot = 0;
		}
		Xhci_RemoveDevice(pDevice);
		return false;
	}
	pXhci->pContexts[pSlot->uSlot] = DeviceAddress(pSlot->pOutput);
	SetPipe(pHost, pSlot, 1, &pDevice->Control);
	const uint uFlags = KLock_Acquire(&pHost->Lock);
	pXhci->pSlots[pSlot->uSlot] = pSlot;
	KLock_Release(&pHost->Lock, uFlags);

	volatile uint *pInput = PrepareInput(pXhci, pSlot, 0, 3);
	pInput[0] = pDevice->uRoute | ((uint)pDevice->uSpeed << 20) | (1u << 27);
	pInput[1] = (uint)pDevice->uRootPort << 16;
	pInput[2] = pDevice->pTranslator ? ((SLOT *)pDevice->pTranslator->pHostDevice)->uSlot | ((uint)pDevice->uTranslatorPort << 8) : 0;
	DescribePipe(pXhci, pSlot, &pDevice->Control);
	const uint uCode = Command(pHost, TRB_ADDRESS, DeviceAddress(pSlot->pInput), pSlot->uSlot << 24, NULL, ADDRESS_TIMEOUT);
	if(uCode != CODE_SUCCESS)
	{
		Serial->Log("USB: the device on port %u does not take an address (%u).", (uint)pDevice->uPort, uCode);
		Xhci_RemoveDevice(pDevice);
		return false;
	}
	Sleep(10); //It needs 2 to change it.
	pDevice->uAddress = Context(pXhci, pSlot->pOutput, 0)[3] & 0xFF;
	return true;
}

static bool Xhci_ChangeDevice(USBDEVICE *pDevice)
{
	HOST *pHost = pDevice->pHost;
	XHCI *pXhci = (XHCI *)pHost->pData;
	SLOT *pSlot = (SLOT *)pDevice->pHostDevice;
	MutexGuard Guard(&pHost->CommandLock);
	if(!pDevice->uHubPorts)
	{
		//The size of the packets of the control pipe.
		(void)PrepareInput(pXhci, pSlot, 0, 2);
		DescribePipe(pXhci, pSlot, &pDevice->Control);
		return Command(pHost, TRB_EVALUATE, DeviceAddress(pSlot->pInput), pSlot->uSlot << 24) == CODE_SUCCESS;
	}
	volatile uint *pInput = PrepareInput(pXhci, pSlot, 0, 1);
	pInput[0] |= 1u << 26;
	pInput[1] = (pInput[1] & 0x00FFFFFFu) | ((uint)pDevice->uHubPorts << 24);
	if(pDevice->uSpeed == USB_HIGH)
	{
		pInput[2] = (pInput[2] & ~0x00030000u) | ((uint)pDevice->uHubDelay << 16);
	}
	return Command(pHost, TRB_CONFIGURE, DeviceAddress(pSlot->pInput), pSlot->uSlot << 24) == CODE_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Tells the controller about a pipe, that it is gone, or both: then it forgets how many packets there were.
static bool Configure(HOST *pHost, USBPIPE *pPipe, bool bDrop, bool bAdd)
{
	MutexGuard Guard(&pHost->CommandLock); //A thread that uses a disk can be here at the same time as the USB thread.
	XHCI *pXhci = (XHCI *)pHost->pData;
	SLOT *pSlot = (SLOT *)pPipe->pDevice->pHostDevice;
	const uint uNumber = ((const XHCIPIPE *)pPipe->pHostPipe)->uNumber;
	volatile uint *pInput = PrepareInput(pXhci, pSlot, bDrop ? 1u << uNumber : 0, (bAdd ? 1u << uNumber : 0) | 1);
	uint uLast = 1;
	for(uint uIndex = 1; uIndex < 32; uIndex++)
	{
		if(pSlot->Pipes[uIndex] && (uIndex != uNumber || bAdd))
		{
			uLast = uIndex;
		}
	}
	pInput[0] = (pInput[0] & 0x07FFFFFFu) | (uLast << 27);
	if(bAdd)
	{
		DescribePipe(pXhci, pSlot, pPipe);
	}
	return Command(pHost, TRB_CONFIGURE, DeviceAddress(pSlot->pInput), pSlot->uSlot << 24) == CODE_SUCCESS;
}

static bool Xhci_OpenPipe(USBPIPE *pPipe)
{
	HOST *pHost = pPipe->pDevice->pHost;
	SLOT *pSlot = (SLOT *)pPipe->pDevice->pHostDevice;
	XHCIPIPE *pHostPipe = MakePipe(pPipe);
	if(!pHostPipe)
	{
		return false;
	}
	SetPipe(pHost, pSlot, pHostPipe->uNumber, pPipe);
	if(!Configure(pHost, pPipe, false, true))
	{
		SetPipe(pHost, pSlot, pHostPipe->uNumber, NULL);
		FreePipe(pPipe);
		return false;
	}
	return true;
}

//Stops the pipe, whatever it does. The next transfer starts at the next free place of its ring.
static void StopPipe(USBPIPE *pPipe)
{
	HOST *pHost = pPipe->pDevice->pHost;
	XHCI *pXhci = (XHCI *)pHost->pData;
	SLOT *pSlot = (SLOT *)pPipe->pDevice->pHostDevice;
	XHCIPIPE *pHostPipe = (XHCIPIPE *)pPipe->pHostPipe;
	const uint uTarget = (pSlot->uSlot << 24) | (pHostPipe->uNumber << 16);
	for(uint uTry = 0; uTry < 3; uTry++)
	{
		//It can halt by itself until the command arrives, then that fails, and the other one is right.
		const uint uState = Context(pXhci, pSlot->pOutput, pHostPipe->uNumber)[0] & 7;
		if(uState != PIPE_RUNNING && uState != PIPE_HALTED)
		{
			break;
		}
		const uint uCode = Command(pHost, (uState == PIPE_HALTED) ? TRB_RESET_PIPE : TRB_STOP_PIPE, 0, uTarget);
		if(uCode == CODE_SUCCESS || !uCode)
		{
			break;
		}
	}
	RING *pRing = &pHostPipe->Ring;
	(void)Command(pHost, TRB_SET_DEQUEUE, DeviceAddress(&pRing->pTrbs[pRing->uNext]) | pRing->uCycle, uTarget);
}

static void Xhci_Cancel(USBTRANSFER *pTransfer)
{
	StopPipe(pTransfer->pPipe);
}

static void Xhci_ResetPipe(USBPIPE *pPipe)
{
	StopPipe(pPipe);
	if(pPipe->uType != USB_CONTROL)
	{
		(void)Configure(pPipe->pDevice->pHost, pPipe, true, true);
	}
}

static void Xhci_ClosePipe(USBPIPE *pPipe)
{
	HOST *pHost = pPipe->pDevice->pHost;
	XHCIPIPE *pHostPipe = (XHCIPIPE *)pPipe->pHostPipe;
	StopPipe(pPipe);
	(void)Configure(pHost, pPipe, true, false);
	SetPipe(pHost, (SLOT *)pPipe->pDevice->pHostDevice, pHostPipe->uNumber, NULL);
	FreePipe(pPipe);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Xhci_Submit(USBTRANSFER *pTransfer)
{
	USBPIPE *pPipe = pTransfer->pPipe;
	XHCI *pXhci = (XHCI *)pPipe->pDevice->pHost->pData;
	SLOT *pSlot = (SLOT *)pPipe->pDevice->pHostDevice;
	XHCIPIPE *pHostPipe = (XHCIPIPE *)pPipe->pHostPipe;
	RING *pRing = &pHostPipe->Ring;
	const uint uData = pTransfer->uBytes ? DeviceAddress(pTransfer->pData) : 0;
	pHostPipe->uCount = 0;
	if(pPipe->uType == USB_CONTROL)
	{
		const bool bIn = (pTransfer->Setup.uType & USB_IN) != 0;
		const uint *pSetup = (const uint *)&pTransfer->Setup;
		pHostPipe->uMoved = pTransfer->uBytes;
		pHostPipe->uFirst = Put(pRing, pSetup[0], pSetup[1], 8,
			TRB_TYPE(TRB_SETUP) | TRB_IMMEDIATE | (pTransfer->uBytes ? (bIn ? 3u << 16 : 2u << 16) : 0), true);
		pHostPipe->uCount = 2;
		if(pTransfer->uBytes)
		{
			(void)Put(pRing, uData, 0, pTransfer->uBytes, TRB_TYPE(TRB_DATA) | (bIn ? TRB_IN | TRB_SHORT : 0), false);
			pHostPipe->uCount = 3;
		}
		(void)Put(pRing, 0, 0, 0, TRB_TYPE(TRB_STATUS) | TRB_TELL | ((bIn && pTransfer->uBytes) ? 0 : TRB_IN), false);
	}
	else{
		uint uDone = 0;
		do
		{
			const uint uRoom = TRB_MAX_BYTES - ((uData + uDone) & (TRB_MAX_BYTES - 1));
			const uint uLeft = pTransfer->uBytes - uDone;
			const uint uPart = (uLeft < uRoom) ? uLeft : uRoom;
			const uint uAfter = uLeft - uPart;
			//How much comes after this one: in packets, or in kilobytes for the first versions.
			uint uRest = (pXhci->uVersion >= 0x100) ? (uAfter + pPipe->uMaxPacket - 1) / pPipe->uMaxPacket : uLeft >> 10;
			uRest = (uRest < 31) ? uRest : 31;
			const uint uIndex = Put(pRing, uData + uDone, 0, uPart | (uRest << 17),
				TRB_TYPE(TRB_NORMAL) | TRB_SHORT | (uAfter ? TRB_CHAIN : TRB_TELL), uDone == 0);
			pHostPipe->uFirst = (uDone == 0) ? uIndex : pHostPipe->uFirst;
			pHostPipe->uCount++;
			uDone += uPart;
		} while(uDone < pTransfer->uBytes);
	}
	Release(pRing, pHostPipe->uFirst);
	RingDoorbell(pXhci, pSlot->uSlot, pHostPipe->uNumber);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const USBHOSTDRIVER gXhciDriver = { "xHCI", Xhci_Start, Xhci_Stop, Xhci_EnableInterrupts, Xhci_Acknowledge, Xhci_Check, Xhci_PortStatus, Xhci_ResetPort,
	Xhci_AddDevice, Xhci_RemoveDevice, Xhci_ChangeDevice, Xhci_OpenPipe, Xhci_ClosePipe, Xhci_Submit, Xhci_Cancel, Xhci_ResetPipe, true };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

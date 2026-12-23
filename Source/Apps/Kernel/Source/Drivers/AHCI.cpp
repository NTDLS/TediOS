////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _AHCI_CPP_
#define _AHCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for SATA controllers in AHCI mode. See AHCI.h, and the "Serial ATA AHCI 1.3.1 Specification" of Intel, which the names of the
        registers come from.

    Each port of a controller has registers of its own, and three things in memory: a list of commands, of which this only uses the first, a
        table with the command itself and where its data is, and a place where the controller writes what the device answers.

    When a command fails, the port stands still until its driver stops and starts it again, see Recover().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "AHCI.h"
#include "ATADisks.h"
#include "PCI.h"
#include "SerialPort.h"
#include "Timer.H"

#include "../Core/IoApic.h"
#include "../Core/IRQ.H"
#include "../Core/Locks.h"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Core/Smp.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define AHCI_CONTROLLERS	4
#define AHCI_PORTS			32		//Of one controller, and the most that are used.

//The registers of the controller.
#define REG_CAP				0x00
#define REG_GHC				0x04
#define REG_IS				0x08	//The ports that want to interrupt.
#define REG_PI				0x0C	//The ports that there are.
#define REG_VERSION			0x10
#define REG_CAP2			0x24
#define REG_BOHC			0x28	//Who has the controller, the BIOS or the system.

//The registers of a port.
#define PORT_BASE			0x100
#define PORT_BYTES			0x80
#define PORT_CLB			0x00	//Where the list of commands is.
#define PORT_CLBU			0x04
#define PORT_FB				0x08	//Where the answers go.
#define PORT_FBU			0x0C
#define PORT_IS				0x10
#define PORT_IE				0x14
#define PORT_CMD			0x18
#define PORT_TFD			0x20	//The status of the device, with the bits of ATADisks.h.
#define PORT_SIG			0x24	//What kind of device it is.
#define PORT_SSTS			0x28
#define PORT_SCTL			0x2C
#define PORT_SERR			0x30
#define PORT_CI				0x38	//The commands that are not done yet.

#define CAP_STAGGERED		(1u << 27)	//The disks start one after the other, when they are told.
#define CAP_CLO				(1u << 24)
#define CAP_KEEP			(CAP_STAGGERED | (1u << 28))	//What the BIOS sets, and a reset can clear.
#define GHC_RESET			(1u << 0)
#define GHC_INTERRUPTS		(1u << 1)
#define GHC_AHCI			(1u << 31)
#define CAP2_HANDOFF		(1u << 0)
#define BOHC_BIOS			(1u << 0)
#define BOHC_SYSTEM			(1u << 1)
#define BOHC_BUSY			(1u << 4)

#define CMD_START			(1u << 0)
#define CMD_SPIN_UP			(1u << 1)
#define CMD_POWER_ON		(1u << 2)
#define CMD_CLEAR_BUSY		(1u << 3)
#define CMD_ANSWERS			(1u << 4)
#define CMD_ANSWERS_RUN		(1u << 14)
#define CMD_LIST_RUNS		(1u << 15)
#define CMD_PACKETS			(1u << 24)	//It is a CD drive.
#define CMD_CONNECTION		(15u << 28)
#define CMD_ACTIVE			(1u << 28)	//Wakes the connection.

#define SSTS_DEVICE			0x0F
#define SSTS_CONNECTED		0x03
#define SCTL_RESET			0x01
#define SCTL_NO_SLEEP		0x300		//The connection stays on.

#define SIG_DISK			0x00000101u
#define SIG_PACKETS			0xEB140101u

//PORT_IS and PORT_IE.
#define INT_ANSWERS			0x0000000Bu
#define INT_DEVICE_ERROR	(1u << 30)
#define INT_FATAL			((1u << 29) | (1u << 28) | (1u << 27) | (1u << 24) | (1u << 4))	//Of the bus, the connection, or this driver.
#define INT_ERRORS			(INT_DEVICE_ERROR | INT_FATAL)

#define HEADER_FIS_WORDS	5			//The command has 20 bytes.
#define HEADER_PACKET		(1u << 5)
#define HEADER_WRITE		(1u << 6)
#define HEADER_ONE_PIECE	(1u << 16)

#define FIS_COMMAND			0x27
#define FIS_IS_COMMAND		0x80

#define ATA_IDENTIFY		0xEC
#define ATA_IDENTIFY_PACKET	0xA1
#define ATA_PACKET			0xA0
#define PACKET_BYTES		12
#define PACKET_PIECE		0xF800u		//The most that a CD drive sends at once without DMA. It has 16 bits, and this is a multiple of its sectors.

#define COMMAND_TIMEOUT		10000		//Milliseconds. A sleeping disk can take several seconds.
#define READY_TIMEOUT		10000		//After a reset.
#define CONNECT_TIME		100			//What a device gets to appear if the BIOS did not have it running.
#define STOP_TIMEOUT		500
#define COMMAND_TRIES		3
#define SPIN_TIME			50			//Microseconds before a thread waits.
#define WAIT_SLICE			5			//Milliseconds to wait for an interrupt before the registers are read again.
#define SILENT_WAITS		20			//Waits that ended without any interrupt, after which the controller is polled.

#define PORT_MEMORY			2048		//LIST_BYTES, ANSWER_BYTES, and the COMMANDTABLE.
#define LIST_BYTES			1024		//32 COMMANDHEADERs. It must start at a multiple of this.
#define ANSWER_BYTES		256

#define PCI_INTEL			0x8086
#define PCI_INTEL_PORTS		0x90		//The upper half says which ports are on.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Command_Header {
	uint uFlags;
	volatile uint uBytes;			//That were moved.
	uint uTable;
	uint uTableHigh;
	uint uReserved[4];
} COMMANDHEADER;

typedef struct _tag_Command_Table {
	byte uFis[64];					//The command.
	byte uPacket[64];				//For a CD drive.
	uint uData;						//One piece of memory for the data.
	uint uDataHigh;
	uint uReserved;
	uint uDataBytes;				//Minus 1.
} COMMANDTABLE;

//Fails to compile if the size is wrong.
typedef char COMMANDHEADER_SIZE_CHECK[sizeof(COMMANDHEADER) == 32 ? 1 : -1];
typedef char COMMANDTABLE_SIZE_CHECK[sizeof(COMMANDTABLE) == 144 ? 1 : -1];

typedef struct _tag_Controller {
	PCIDEVICE Pci;
	volatile byte *pRegisters;
	uint uVersion;
	uint uPorts;					//REG_PI.
	uint uDevices;					//In gPorts.
	bool bInterrupts;				//False while it is polled.
	byte uIrq;						//0xFF with messages.
	volatile uint uInterrupts;
	uint uSilentWaits;
} CONTROLLER;

typedef struct _tag_Port {
	CONTROLLER *pController;
	uint uNumber;					//Of the controller.
	volatile byte *pRegisters;
	COMMANDHEADER *pHeader;
	COMMANDTABLE *pTable;
	bool bPackets;
	bool bLba48;
	bool bDma;
	bool bDirection;				//A CD drive behind an adapter: it has to be told that it sends.
	volatile uint uReasons;			//PORT_IS, collected by the interrupt handler.
	WAITQUEUE Queue;
	ushort Identity[AHCI_IDENTIFY_WORDS];
} PORT;

static CONTROLLER gControllers[AHCI_CONTROLLERS];
static uint gControllerCount;
static PORT *gPorts[AHCI_PORTS];	//With a device that works.
static uint gPortCount;
static byte *gBuffer;				//AHCI_BUFFER_BYTES, on its way to or from a device.
static bool gBroken;
static SPINLOCK gReasonsLock;		//PORT_IS and uReasons of all ports.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The compiler may not move reads and writes of memory over this. The processor does not do that with those that matter here.
static inline void KeepOrder(void)
{
	__asm__ __volatile__ ("" : : : "memory");
}

static uint Read(volatile byte *pRegisters, uint uRegister)
{
	return *(volatile uint *)(pRegisters + uRegister);
}

static void Write(volatile byte *pRegisters, uint uRegister, uint uValue)
{
	*(volatile uint *)(pRegisters + uRegister) = uValue;
}

//Clears the bits of uMask, and then sets uBits.
static void Change(volatile byte *pRegisters, uint uRegister, uint uMask, uint uBits)
{
	Write(pRegisters, uRegister, (Read(pRegisters, uRegister) & ~uMask) | uBits);
}

//Waits until uRegister has uValue in the bits of uMask. Returns false if that takes longer than uTimeout milliseconds.
static bool WaitBits(volatile byte *pRegisters, uint uRegister, uint uMask, uint uValue, uint uTimeout)
{
	const ui64 uStart = GetMicroseconds();
	while((Read(pRegisters, uRegister) & uMask) != uValue)
	{
		const ui64 uPassed = GetMicroseconds() - uStart;
		if(uPassed > (ui64)uTimeout * 1000)
		{
			return (Read(pRegisters, uRegister) & uMask) == uValue; //A virtual machine can stand still in between.
		}
		if(uPassed > 2000 && Scheduler::CanWait())
		{
			Sleep(1);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Clears the reasons for an interrupt, by writing them back.
static void ClearReasons(PORT *pPort)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gReasonsLock); //An interrupt handler that is still at work on another CPU would add the old ones again.
	const uint uOld = Read(pPort->pRegisters, PORT_IS);
	if(uOld)
	{
		Write(pPort->pRegisters, PORT_IS, uOld);
	}
	pPort->uReasons = 0;
	Spin_Release(&gReasonsLock);
	Irq_Restore(uFlags);
}

//And the errors of the connection. The device can not report its status while there are any.
static void ClearErrors(PORT *pPort)
{
	Write(pPort->pRegisters, PORT_SERR, Read(pPort->pRegisters, PORT_SERR));
	ClearReasons(pPort);
}

//Why the port wanted to interrupt since ClearReasons(). The order matters: the interrupt handler adds to uReasons before it clears the register, so
//	what is not in the register anymore is there.
static uint Reasons(PORT *pPort)
{
	const uint uNew = Read(pPort->pRegisters, PORT_IS);
	return uNew | AtomicLoad(&pPort->uReasons);
}

//No more commands. Returns false if the port does not stop.
static bool StopPort(volatile byte *pRegisters)
{
	Change(pRegisters, PORT_CMD, CMD_START | CMD_CONNECTION, 0);
	return WaitBits(pRegisters, PORT_CMD, CMD_LIST_RUNS, 0, STOP_TIMEOUT);
}

//The port must be stopped, and the device not busy.
static void StartPort(PORT *pPort)
{
	Change(pPort->pRegisters, PORT_CMD, CMD_CONNECTION | CMD_PACKETS, CMD_START | (pPort->bPackets ? CMD_PACKETS : 0));
	(void)Read(pPort->pRegisters, PORT_CMD);
}

static bool IsReady(PORT *pPort, uint uTimeout)
{
	return WaitBits(pPort->pRegisters, PORT_TFD, ATA_STATUS_BSY | ATA_STATUS_DRQ, 0, uTimeout);
}

//Resets the connection and with it the device, while the port is stopped. Returns false if the device does not come back.
static bool ResetDevice(PORT *pPort)
{
	Write(pPort->pRegisters, PORT_SCTL, SCTL_NO_SLEEP | SCTL_RESET);
	(void)Read(pPort->pRegisters, PORT_SCTL);
	Sleep(2); //1 is enough, but a sleep can end a little early.
	Write(pPort->pRegisters, PORT_SCTL, SCTL_NO_SLEEP);
	if(!WaitBits(pPort->pRegisters, PORT_SSTS, SSTS_DEVICE, SSTS_CONNECTED, 1000))
	{
		return false;
	}
	ClearErrors(pPort); //The device reports its status after this.
	return IsReady(pPort, READY_TIMEOUT);
}

//After a command that failed: makes the port ready for the next one. With bReset the device gets a reset in any case.
static bool Recover(PORT *pPort, bool bReset)
{
	const bool bStopped = StopPort(pPort->pRegisters);
	ClearErrors(pPort);
	if(!bStopped || bReset || (Read(pPort->pRegisters, PORT_TFD) & (ATA_STATUS_BSY | ATA_STATUS_DRQ)))
	{
		if(!ResetDevice(pPort))
		{
			return false;
		}
	}
	StartPort(pPort);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is the command done, or has it failed?
static bool IsEnded(PORT *pPort)
{
	return !(Read(pPort->pRegisters, PORT_CI) & 1) || (Reasons(pPort) & INT_ERRORS);
}

//Waits until IsEnded(). The queue generation is read before that, so that an interrupt in between ends the wait at once.
static bool WaitForEnd(PORT *pPort, uint uTimeout)
{
	CONTROLLER *pController = pPort->pController;
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		const uint uSeen = pPort->Queue.uGeneration;
		if(IsEnded(pPort))
		{
			return true;
		}
		const ui64 uPassed = GetMicroseconds() - uStart;
		if(uPassed > (ui64)uTimeout * 1000)
		{
			return IsEnded(pPort); //A virtual machine can stand still between the two lines above, and the disk was done meanwhile.
		}
		if(uPassed < SPIN_TIME || !Scheduler::CanWait())
		{
			continue;
		}
		if(!pController->bInterrupts || IRQ_HasGivenUp(pController->uIrq))
		{
			if(uPassed > 1000)
			{
				Sleep(1); //It is a slow disk, others can use the CPU.
			}
			continue;
		}
		if(Scheduler::Wait(&pPort->Queue, uSeen, WAIT_SLICE, false) == WAKE_TIMEOUT && pController->uInterrupts == 0
			&& ++pController->uSilentWaits >= SILENT_WAITS)
		{
			pController->bInterrupts = false;
			Change(pController->pRegisters, REG_GHC, GHC_INTERRUPTS, 0);
			Serial->Log("AHCI: the controller never interrupted, polling instead.");
		}
	}
}

//Runs the command that is in the table, with uBytes of gBuffer. Returns false if it failed, the port is ready for the next one then.
static bool Run(PORT *pPort, uint uBytes, uint uFlags, uint uTimeout)
{
	COMMANDTABLE *pTable = pPort->pTable;
	pTable->uData = DeviceAddress(gBuffer);
	pTable->uDataHigh = 0;
	pTable->uReserved = 0;
	pTable->uDataBytes = uBytes - 1;
	pPort->pHeader->uFlags = HEADER_FIS_WORDS | uFlags | (uBytes ? HEADER_ONE_PIECE : 0);
	pPort->pHeader->uBytes = 0;
	pPort->pHeader->uTable = DeviceAddress(pTable);
	pPort->pHeader->uTableHigh = 0;

	//It is stopped if the device did not answer anymore after an earlier command. Maybe it does now.
	if((!(Read(pPort->pRegisters, PORT_CMD) & CMD_START) || !IsReady(pPort, 1000)) && !Recover(pPort, true))
	{
		return false;
	}
	ClearReasons(pPort);
	KeepOrder(); //All of it must be in memory before the controller starts.
	Write(pPort->pRegisters, PORT_CI, 1);

	const bool bEnded = WaitForEnd(pPort, uTimeout);
	KeepOrder(); //The data is only read after this.
	const uint uReasons = Reasons(pPort);
	const uint uStatus = Read(pPort->pRegisters, PORT_TFD);
	if(bEnded && !(uReasons & INT_ERRORS) && !(uStatus & (ATA_STATUS_ERROR | ATA_STATUS_DF)))
	{
		//All of it, else the rest of the buffer is from before. Not for short answers, a controller may only count with DMA.
		return uBytes <= SECTOR_SIZE || pPort->pHeader->uBytes == uBytes;
	}

	//A CD drive refuses a command to say that it has something to report, that is normal.
	if(!pPort->bPackets || !bEnded || (uReasons & INT_FATAL))
	{
		Serial->Log("AHCI: port %u, command 0x%x failed: %s, status 0x%x, reasons 0x%x, connection 0x%x.", pPort->uNumber, (uint)pTable->uFis[2],
			bEnded ? "ended" : "no end", uStatus, uReasons, Read(pPort->pRegisters, PORT_SERR));
	}
	if(!Recover(pPort, !bEnded || (uReasons & INT_FATAL)))
	{
		Serial->Log("AHCI: port %u does not answer anymore.", pPort->uNumber);
	}
	return false;
}

//Puts a command in the table. A sector has 48 bits there, and the count 16, both can mean something else for a command that moves none.
static void SetCommand(PORT *pPort, byte uCommand, uint uSector, uint uCount, byte uDevice)
{
	byte *pFis = pPort->pTable->uFis;
	memset(pPort->pTable, 0, sizeof(COMMANDTABLE));
	pFis[0] = FIS_COMMAND;
	pFis[1] = FIS_IS_COMMAND;
	pFis[2] = uCommand;
	pFis[4] = uSector & 0xFF;
	pFis[5] = (uSector >> 8) & 0xFF;
	pFis[6] = (uSector >> 16) & 0xFF;
	pFis[7] = uDevice;
	pFis[8] = (uSector >> 24) & 0xFF; //The two bytes after it are 0: sectors have 32 bits here.
	pFis[12] = uCount & 0xFF;
	pFis[13] = (uCount >> 8) & 0xFF;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool AHCI::Transfer(uint uPort, uint uSector, uint uCount, byte *pOut, const byte *pIn)
{
	if(uPort >= gPortCount || gPorts[uPort]->bPackets)
	{
		return false;
	}
	PORT *pPort = gPorts[uPort];
	const bool bWrite = !pOut;
	const uint uMost = AHCI_BUFFER_BYTES / SECTOR_SIZE; //256, which the commands with 8 bits for it write as 0.
	while(uCount > 0)
	{
		const uint uPart = (uCount < uMost) ? uCount : uMost;
		const uint uBytes = uPart * SECTOR_SIZE;
		const bool bLba48 = pPort->bLba48;
		if(!bLba48 && (ui64)uSector + uPart > ATA_LBA28_SECTORS)
		{
			return false;
		}
		bool bDone = false;
		for(uint uTry = 0; uTry < COMMAND_TRIES && !bDone; uTry++)
		{
			if(bWrite && pIn)
			{
				memcpy(gBuffer, pIn, uBytes);
			}
			else if(bWrite)
			{
				memset(gBuffer, 0, uBytes);
			}
			const byte uCommand = bLba48 ? (bWrite ? ATA_WRITE_DMA_EXT : ATA_READ_DMA_EXT) : (bWrite ? ATA_WRITE_DMA : ATA_READ_DMA);
			SetCommand(pPort, uCommand, bLba48 ? uSector : uSector & 0x00FFFFFF, bLba48 ? uPart : uPart & 0xFF,
				0x40 | (bLba48 ? 0 : (uSector >> 24) & 0x0F));
			bDone = Run(pPort, uBytes, bWrite ? HEADER_WRITE : 0, COMMAND_TIMEOUT);
		}
		if(!bDone)
		{
			return false;
		}
		if(pOut)
		{
			memcpy(pOut, gBuffer, uBytes);
			pOut += uBytes;
		}
		pIn = pIn ? pIn + uBytes : NULL;
		uSector += uPart;
		uCount -= uPart;
	}
	return true;
}

bool AHCI::Command(uint uPort, byte uCommand, uint uTimeout)
{
	if(uPort >= gPortCount)
	{
		return false;
	}
	SetCommand(gPorts[uPort], uCommand, 0, 0, 0x40);
	return Run(gPorts[uPort], 0, 0, uTimeout);
}

bool AHCI::Packet(uint uPort, const byte *pPacket, void *pOut, uint uBytes)
{
	if(uPort >= gPortCount || !gPorts[uPort]->bPackets || uBytes > AHCI_BUFFER_BYTES || (uBytes & 1))
	{
		return false;
	}
	PORT *pPort = gPorts[uPort];
	const bool bDma = pPort->bDma && uBytes >= SECTOR_SIZE; //The short answers can have any size, which not all drives send with DMA.
	const uint uLimit = (uBytes < PACKET_PIECE) ? uBytes : PACKET_PIECE; //It is where the upper bytes of the sector are in other commands.
	SetCommand(pPort, ATA_PACKET, bDma ? 0 : uLimit << 8, 0, 0);
	pPort->pTable->uFis[3] = bDma ? (pPort->bDirection ? 5 : 1) : 0;
	memcpy(pPort->pTable->uPacket, pPacket, PACKET_BYTES);
	if(!Run(pPort, uBytes, HEADER_PACKET, COMMAND_TIMEOUT))
	{
		return false;
	}
	if(uBytes)
	{
		memcpy(pOut, gBuffer, uBytes);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint AHCI::PortCount(void)
{
	return gPortCount;
}

bool AHCI::IsCDDrive(uint uPort)
{
	return uPort < gPortCount && gPorts[uPort]->bPackets;
}

const ushort *AHCI::Identity(uint uPort)
{
	return (uPort < gPortCount) ? gPorts[uPort]->Identity : NULL;
}

bool AHCI::HasController(uint uBus, uint uDevice, uint uFunction)
{
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		const PCIDEVICE *pPci = &gControllers[uIndex].Pci;
		if(pPci->uBus == uBus && pPci->uDevice == uDevice && pPci->uFunction == uFunction)
		{
			return true;
		}
	}
	return false;
}

bool AHCI::HasBrokenPort(void)
{
	return gBroken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Asks the BIOS to let go of the controller. Most do not need that.
static void TakeFromBios(CONTROLLER *pController)
{
	if(pController->uVersion < 0x00010200 || !(Read(pController->pRegisters, REG_CAP2) & CAP2_HANDOFF))
	{
		return;
	}
	Change(pController->pRegisters, REG_BOHC, 0, BOHC_SYSTEM);
	if(!WaitBits(pController->pRegisters, REG_BOHC, BOHC_BIOS, 0, 25) && (Read(pController->pRegisters, REG_BOHC) & BOHC_BUSY))
	{
		(void)WaitBits(pController->pRegisters, REG_BOHC, BOHC_BIOS, 0, 2000);
	}
}

//Resets the controller, without losing what the BIOS set in it. Returns false if it does not come back.
static bool ResetController(CONTROLLER *pController)
{
	volatile byte *pRegisters = pController->pRegisters;
	const bool bIntel = (pController->Pci.uVendor == PCI_INTEL);
	const uint uPortsOn = PCI::Read(&pController->Pci, PCI_INTEL_PORTS);

	const uint uKeep = Read(pRegisters, REG_CAP) & CAP_KEEP;
	const uint uPorts = Read(pRegisters, REG_PI);
	Change(pRegisters, REG_GHC, 0, GHC_AHCI | GHC_RESET);
	if(!WaitBits(pRegisters, REG_GHC, GHC_RESET, 0, 1000))
	{
		return false;
	}
	Change(pRegisters, REG_GHC, GHC_INTERRUPTS, GHC_AHCI);

	if((Read(pRegisters, REG_CAP) & CAP_KEEP) != uKeep)
	{
		Change(pRegisters, REG_CAP, CAP_KEEP, uKeep);
	}
	if(Read(pRegisters, REG_PI) != uPorts)
	{
		Write(pRegisters, REG_PI, uPorts);
	}
	if(bIntel && PCI::Read(&pController->Pci, PCI_INTEL_PORTS) != uPortsOn)
	{
		PCI::Write(&pController->Pci, PCI_INTEL_PORTS, uPortsOn);
	}
	const uint uCount = (Read(pRegisters, REG_CAP) & 31) + 1;
	pController->uPorts = uPorts ? uPorts : (uCount == 32) ? 0xFFFFFFFFu : (1u << uCount) - 1; //Some old ones do not say which ports they have.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the port its memory, and turns it on. The device can report itself after that.
static PORT *PreparePort(CONTROLLER *pController, uint uNumber)
{
	PORT *pPort = (PORT *)calloc(sizeof(PORT), 1);
	byte *pMemory = (byte *)calloc(PORT_MEMORY + LIST_BYTES, 1);
	if(!pPort || !pMemory)
	{
		return NULL;
	}
	pMemory += (LIST_BYTES - DeviceAddress(pMemory) % LIST_BYTES) % LIST_BYTES;
	pPort->pController = pController;
	pPort->uNumber = uNumber;
	pPort->pRegisters = pController->pRegisters + PORT_BASE + uNumber * PORT_BYTES;
	pPort->pHeader = (COMMANDHEADER *)pMemory;
	pPort->pTable = (COMMANDTABLE *)(pMemory + LIST_BYTES + ANSWER_BYTES);

	volatile byte *pRegisters = pPort->pRegisters;
	Write(pRegisters, PORT_IE, 0);
	(void)StopPort(pRegisters);
	Change(pRegisters, PORT_CMD, CMD_ANSWERS | CMD_CONNECTION, 0);
	(void)WaitBits(pRegisters, PORT_CMD, CMD_ANSWERS_RUN, 0, STOP_TIMEOUT);
	Write(pRegisters, PORT_CLB, DeviceAddress(pMemory));
	Write(pRegisters, PORT_CLBU, 0);
	Write(pRegisters, PORT_FB, DeviceAddress(pMemory + LIST_BYTES));
	Write(pRegisters, PORT_FBU, 0);
	Write(pRegisters, PORT_SCTL, SCTL_NO_SLEEP);
	ClearErrors(pPort);
	Change(pRegisters, PORT_CMD, CMD_CONNECTION, CMD_ANSWERS | CMD_SPIN_UP | CMD_POWER_ON | CMD_ACTIVE);
	return pPort;
}

//Finds out what is connected to the port, which has a connection. Returns false if it is nothing that can be used.
static bool StartDevice(PORT *pPort)
{
	ClearErrors(pPort);
	if(!IsReady(pPort, READY_TIMEOUT) && !ResetDevice(pPort))
	{
		gBroken = true;
		Serial->Log("AHCI: the device on port %u does not get ready, status 0x%x.", pPort->uNumber, Read(pPort->pRegisters, PORT_TFD));
		return false;
	}
	const uint uKind = Read(pPort->pRegisters, PORT_SIG);
	if(uKind != SIG_DISK && uKind != SIG_PACKETS)
	{
		gBroken = true;
		Serial->Log("AHCI: port %u has no disk and no CD drive, but 0x%x.", pPort->uNumber, uKind); //Several disks on one port, for example.
		return false;
	}
	pPort->bPackets = (uKind == SIG_PACKETS);
	StartPort(pPort);

	bool bDone = false;
	for(uint uTry = 0; uTry < COMMAND_TRIES && !bDone; uTry++)
	{
		SetCommand(pPort, pPort->bPackets ? ATA_IDENTIFY_PACKET : ATA_IDENTIFY, 0, 0, 0);
		memset(gBuffer, 0, SECTOR_SIZE);
		bDone = Run(pPort, SECTOR_SIZE, 0, COMMAND_TIMEOUT);
	}
	if(!bDone)
	{
		gBroken = true;
		Serial->Log("AHCI: the device on port %u does not say what it is.", pPort->uNumber);
		return false;
	}
	memcpy(pPort->Identity, gBuffer, sizeof(pPort->Identity));
	const ushort *pWords = pPort->Identity;
	pPort->bDma = (pWords[49] & 0x0100) != 0;
	pPort->bLba48 = !pPort->bPackets && (pWords[83] & 0x0400);
	pPort->bDirection = pPort->bPackets && (pWords[62] & 0x8000);

	if(pPort->bPackets)
	{
		return (pWords[0] >> 14) == 2 && ((pWords[0] >> 8) & 0x1F) == 5 && (pWords[0] & 3) == 0; //A CD or DVD drive, with packets of 12 bytes.
	}
	const bool bLarge = ((pWords[106] & 0xD000) == 0x5000) && (((uint)pWords[118] << 16) | pWords[117]) != SECTOR_SIZE / 2;
	if(bLarge || !pPort->bDma || !(pWords[49] & 0x0200))
	{
		gBroken = true;
		Serial->Log("AHCI: the disk on port %u can not be used, it %s.", pPort->uNumber, bLarge ? "does not have sectors of 512 bytes" : "is too old");
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Turns on a controller, and adds what is connected to it to gPorts.
static void StartController(CONTROLLER *pController)
{
	volatile byte *pRegisters = pController->pRegisters;

	Change(pRegisters, REG_GHC, 0, GHC_AHCI); //The other registers only work with it.
	pController->uVersion = Read(pRegisters, REG_VERSION);

	//What the BIOS had running comes back after the reset, and is waited for. If that was nothing, all ports get a moment.
	uint uExpected = 0;
	const uint uBefore = Read(pRegisters, REG_PI);
	for(uint uNumber = 0; uNumber < AHCI_PORTS; uNumber++)
	{
		if((uBefore & (1u << uNumber)) && (Read(pRegisters + PORT_BASE + uNumber * PORT_BYTES, PORT_SSTS) & SSTS_DEVICE) == SSTS_CONNECTED)
		{
			uExpected |= 1u << uNumber;
		}
	}
	TakeFromBios(pController);
	if(!ResetController(pController))
	{
		gBroken = true;
		Serial->Log("AHCI: the controller does not come back from its reset.");
		return;
	}

	PORT *pPorts[AHCI_PORTS];
	for(uint uNumber = 0; uNumber < AHCI_PORTS; uNumber++)
	{
		pPorts[uNumber] = (pController->uPorts & (1u << uNumber)) ? PreparePort(pController, uNumber) : NULL;
	}

	const bool bAll = !uExpected || (Read(pRegisters, REG_CAP) & CAP_STAGGERED);
	const ui64 uStart = GetMicroseconds();
	bool bMissing = true;
	while(bMissing)
	{
		const ui64 uPassed = GetMicroseconds() - uStart;
		bMissing = false;
		for(uint uNumber = 0; uNumber < AHCI_PORTS; uNumber++)
		{
			const uint uTime = (uExpected & (1u << uNumber)) ? 2000 : bAll ? CONNECT_TIME : 0; //Milliseconds.
			if(pPorts[uNumber] && uPassed < uTime * 1000
				&& (Read(pPorts[uNumber]->pRegisters, PORT_SSTS) & SSTS_DEVICE) != SSTS_CONNECTED)
			{
				bMissing = true;
			}
		}
	}

	for(uint uNumber = 0; uNumber < AHCI_PORTS; uNumber++)
	{
		PORT *pPort = pPorts[uNumber];
		if(!pPort)
		{
			gBroken = gBroken || (uExpected & (1u << uNumber));
			continue;
		}
		if((Read(pPort->pRegisters, PORT_SSTS) & SSTS_DEVICE) != SSTS_CONNECTED)
		{
			if(uExpected & (1u << uNumber))
			{
				gBroken = true;
				Serial->Log("AHCI: the device on port %u did not come back from the reset.", uNumber);
			}
			continue;
		}
		if(gPortCount < AHCI_PORTS && StartDevice(pPort))
		{
			gPorts[gPortCount++] = pPort;
		}
	}
}

void AHCI::Initialize(BootStatusMsg bootStatusMsg)
{
	PCIDEVICE Pci;
	if(PCI::FindClass(0x01, 0x04, &Pci))
	{
		//The disks can belong to a RAID, where writing to one of them alone would destroy it.
		Serial->Log("AHCI: controller %04x:%04x is in RAID mode, its disks are only used through the BIOS.", Pci.uVendor, Pci.uDeviceId);
	}
	for(uint uIndex = 0; gControllerCount < AHCI_CONTROLLERS && PCI::FindClass(0x01, 0x06, &Pci, uIndex); uIndex++)
	{
		const uint uAddress = Pci.uBars[5] & ~15u;
		if(PCI::Interface(&Pci) != 0x01 || !uAddress || (Pci.uBars[5] & 1))
		{
			continue; //Not AHCI, or the BIOS did not give it an address.
		}
		bool bMapped = true;
		const uint uEnd = uAddress + PORT_BASE + AHCI_PORTS * PORT_BYTES;
		for(uint uPage = uAddress & ~(MEMORY_PAGE_SIZE - 1u); uPage < uEnd && bMapped; uPage += MEMORY_PAGE_SIZE)
		{
			bMapped = Paging_MapRegisters(uPage) != NULL;
		}
		if(!bMapped)
		{
			Serial->Log("AHCI: the registers at 0x%x can not be used.", uAddress);
			continue;
		}
		if(!gBuffer && !(gBuffer = (byte *)malloc(AHCI_BUFFER_BYTES)))
		{
			return;
		}
		CONTROLLER *pController = &gControllers[gControllerCount];
		pController->Pci = Pci;
		pController->pRegisters = (volatile byte *)RegistersToPointer(uAddress);
		PCI::PowerOn(&Pci);
		PCI::Enable(&Pci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
		if(Read(pController->pRegisters, REG_GHC) == 0xFFFFFFFFu)
		{
			continue; //Nothing answers there.
		}
		gControllerCount++;
		const uint uBefore = gPortCount;
		StartController(pController);
		pController->uDevices = gPortCount - uBefore;

		char sText[96];
		const uint uVersion = pController->uVersion;
		snprintf(sText, sizeof(sText), "AHCI %u.%u controller %04x:%04x, %u device%s.", uVersion >> 16, (uVersion >> 8) & 0xFF, Pci.uVendor, Pci.uDeviceId,
			pController->uDevices, (pController->uDevices == 1) ? "" : "s");
		bootStatusMsg(BMS_VERBOSE, sText);
		Serial->Log("%s", sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For all controllers. It runs on any CPU and without the kernel lock. The reasons of a port are cleared before the bit of the port, else that is
//	set again at once.
static bool Service(void)
{
	bool bAny = false;
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		CONTROLLER *pController = &gControllers[uIndex];
		uint uPorts;
		for(uint uRound = 0; uRound < 8 && pController->uDevices && (uPorts = Read(pController->pRegisters, REG_IS)) != 0; uRound++)
		{
			Spin_Acquire(&gReasonsLock); //Interrupts are off here.
			for(uint uPort = 0; uPort < gPortCount; uPort++)
			{
				PORT *pPort = gPorts[uPort];
				if(pPort->pController == pController && (uPorts & (1u << pPort->uNumber)))
				{
					const uint uReasons = Read(pPort->pRegisters, PORT_IS);
					AtomicStore(&pPort->uReasons, pPort->uReasons | uReasons); //First, see Reasons().
					Write(pPort->pRegisters, PORT_IS, uReasons);
				}
			}
			Write(pController->pRegisters, REG_IS, uPorts);
			pController->uInterrupts++;
			bAny = true;
			Spin_Release(&gReasonsLock);
			for(uint uPort = 0; uPort < gPortCount; uPort++)
			{
				if(gPorts[uPort]->pController == pController && (uPorts & (1u << gPorts[uPort]->uNumber)))
				{
					Scheduler::WakeAll(&gPorts[uPort]->Queue);
				}
			}
		}
	}
	return bAny;
}

//The same for messages.
static void Interrupted(struct regs *r)
{
	(void)r;
	(void)Service();
}

void AHCI::StartInterrupts(BootStatusMsg bootStatusMsg)
{
	uint uVector = 0;	//All controllers that send messages use the same one.
	uint uLines = 0;	//The IRQs that have the handler, as bits.
	MutexGuard Guard(&gStorageLock); //No command may run meanwhile.
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		CONTROLLER *pController = &gControllers[uIndex];
		if(!pController->uDevices)
		{
			continue; //It may not even have come back from its reset.
		}
		const byte uIrq = PCI::Irq(&pController->Pci);
		char sText[64] = "SATA is polled.";
		pController->uIrq = 0xFF;
		bool bInterrupts = false;
		if(Smp::IsApicEnabled() && PCI::Capability(&pController->Pci, PCI_CAP_MSI)
			&& (uVector || (uVector = IRQ_AllocateVector("SATA (AHCI)", Interrupted, false)) != 0))
		{
			bInterrupts = PCI::EnableMsi(&pController->Pci, Scheduler::GetCpu(0)->uApicId, uVector);
			snprintf(sText, sizeof(sText), "SATA interrupts with messages.");
		}
		else if(uIrq < 16 && ((uLines & (1u << uIrq)) || IRQ_InstallPci(bootStatusMsg, uIrq, "SATA (AHCI)", Service)))
		{
			uLines |= 1u << uIrq;
			pController->uIrq = uIrq;
			snprintf(sText, sizeof(sText), "SATA interrupts with IRQ %u.", (uint)uIrq);
			bInterrupts = true;
		}
		bootStatusMsg(BMS_VERBOSE, sText);
		Serial->Log("AHCI: %s", sText);
		if(!bInterrupts)
		{
			continue;
		}
		for(uint uPort = 0; uPort < gPortCount; uPort++)
		{
			if(gPorts[uPort]->pController == pController)
			{
				ClearErrors(gPorts[uPort]);
				Write(gPorts[uPort]->pRegisters, PORT_IE, INT_ANSWERS | INT_ERRORS);
			}
		}
		pController->bInterrupts = true;
		Write(pController->pRegisters, REG_IS, 0xFFFFFFFFu);
		Change(pController->pRegisters, REG_GHC, 0, GHC_INTERRUPTS);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

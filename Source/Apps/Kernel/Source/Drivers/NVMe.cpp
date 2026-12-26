////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NVME_CPP_
#define _NVME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The driver for NVMe disks. See NVMe.h, and the "NVM Express Base Specification", which the names of the registers come from.

    A command is an entry of 64 bytes in a queue in memory. The driver then writes to a register, the doorbell of that queue, how far it has filled
        it. The controller puts its answer in a second queue, and the driver tells it with the doorbell of that one how far it has read. An answer
        is new when its "phase" bit is not the one of the last round through the queue.

    Each controller has two pairs of queues: "admin" for the commands about the controller itself, and one for reading and writing.

    A controller that does not answer, or says that it has failed, is turned off and on again, and gets its queues once more: see StartQueues().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "NVMe.h"
#include "ATADisks.h"
#include "PCI.h"
#include "SerialPort.h"
#include "Timer.H"

#include "../Core/IRQ.H"
#include "../Core/Locks.h"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Core/Smp.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NVME_CONTROLLERS	8

#define PCI_CLASS_STORAGE	0x01
#define PCI_SUBCLASS_NVME	0x08
#define PCI_INTERFACE_NVME	0x02	//Others only manage disks, and have none.

#define REG_CAP				0x00	//What the controller can do. 64 bits.
#define REG_VERSION			0x08
#define REG_MASK_ON			0x0C	//Only for the interrupt line and MSI: with MSI-X it must not be used.
#define REG_MASK_OFF		0x10
#define REG_CONFIG			0x14
#define REG_STATUS			0x1C
#define REG_ADMIN_SIZES		0x24
#define REG_ADMIN_COMMANDS	0x28	//Where the two admin queues are. 64 bits.
#define REG_ADMIN_ANSWERS	0x30
#define REG_DOORBELLS		0x1000

#define CAP_TIMEOUT_UNIT	500		//Milliseconds.
#define CAP_HIGH_NVM		(1u << 5)	//In the upper half: it knows the commands for reading and writing.

#define CONFIG_ENABLE		(1u << 0)
#define CONFIG_SHUTDOWN		(3u << 14)
#define CONFIG_SHUTDOWN_NOW	(1u << 14)
#define CONFIG_ENTRIES		((6u << 16) | (4u << 20))	//Commands have 2^6 bytes, answers 2^4. The rest is 0: pages of 4 KB.

#define STATUS_READY		(1u << 0)
#define STATUS_FATAL		(1u << 1)
#define STATUS_SHUTDOWN		(3u << 2)
#define STATUS_SHUTDOWN_OK	(2u << 2)

#define ADMIN_CREATE_COMMANDS	0x01
#define ADMIN_CREATE_ANSWERS	0x05
#define ADMIN_IDENTIFY			0x06
#define ADMIN_SET_FEATURES		0x09
#define IDENTIFY_DISK			0
#define IDENTIFY_CONTROLLER		1
#define IDENTIFY_LIST			2	//The numbers of the disks.
#define FEATURE_QUEUES			0x07

#define DISK_FLUSH			0x00
#define DISK_WRITE			0x01
#define DISK_READ			0x02

#define QUEUE_IN_ONE_PIECE	(1u << 0)
#define QUEUE_INTERRUPTS	(1u << 1)

#define ANSWER_PHASE		(1u << 16)
#define ANSWER_NO_RETRY		(1u << 31)
#define ANSWER_RESULT(uStatus)	(((uStatus) >> 17) & 0x7FF)		//0 if it worked.

#define QUEUE_ENTRIES		32			//At most 64, that is a page of commands. The controller can have less.
#define PAGE_BYTES			4096u
#define PAGES				6			//Of a controller, see CONTROLLER.
#define BUFFER_PAGES		(NVME_BUFFER_BYTES / PAGE_BYTES)

#define COMMAND_TIMEOUT		10000		//Milliseconds.
#define FLUSH_TIMEOUT		30000
#define SHUTDOWN_TIMEOUT	10000
#define READY_TIMEOUT		2000		//At least. The controller says how long it can take.
#define COMMAND_TRIES		3
#define SPIN_TIME			50			//Microseconds before a thread waits.
#define WAIT_SLICE			5			//Milliseconds to wait for an interrupt before the answers are looked at again.
#define SILENT_WAITS		20			//Waits that ended without any interrupt, after which the controller is polled.

#define GONE				0xFFFFFFFFu	//What a register has when no device is there.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Nvme_Command {
	uint uCommand;				//The upper half is a number that the answer has too.
	uint uDisk;
	uint uReserved[4];
	uint uData;					//The first page of the data.
	uint uDataHigh;
	uint uMore;					//The second one, or a list of all the others.
	uint uMoreHigh;
	uint uArguments[6];
} NVMECOMMAND;

typedef struct _tag_Nvme_Answer {
	volatile uint uValue;
	volatile uint uReserved;
	volatile uint uQueue;		//The lower half: how many commands the controller has taken.
	volatile uint uStatus;		//ANSWER_*. The lower half is the number of the command.
} NVMEANSWER;

//Fails to compile if the size is wrong.
typedef char NVMECOMMAND_SIZE_CHECK[sizeof(NVMECOMMAND) == 64 ? 1 : -1];
typedef char NVMEANSWER_SIZE_CHECK[sizeof(NVMEANSWER) == 16 ? 1 : -1];

typedef struct _tag_Nvme_Queue {
	uint uNumber;				//0 for admin.
	uint uEntries;
	NVMECOMMAND *pCommands;
	NVMEANSWER *pAnswers;
	volatile uint *pCommandBell;
	volatile uint *pAnswerBell;
	uint uNextCommand;
	volatile uint uNextAnswer;	//Also for the interrupt handler, like uPhase.
	volatile uint uPhase;		//ANSWER_PHASE of an answer that is new, or 0.
} NVMEQUEUE;

enum NVMEINTERRUPTS {
	NVME_POLLED = 0,
	NVME_MESSAGES,
	NVME_LINE
};

typedef struct _tag_Nvme_Controller {
	PCIDEVICE Pci;
	volatile byte *pRegisters;
	uint uVersion;
	uint uReadyTimeout;			//Milliseconds.
	uint uMostBytes;			//That one command can move.
	bool bCache;				//It has one that can lose what was written, so Flush() is needed.
	bool bDead;					//It did not come back from a reset.
	uint uDisks;				//In gDisks.
	NVMEQUEUE Admin;
	NVMEQUEUE Disk;
	uint *pList;				//The pages of gBuffer after the first, for commands that move more than two.
	byte *pIdentify;			//A page for what the controller says about itself and its disks.
	ushort uLastId;

	NVMEINTERRUPTS Interrupts;
	bool bMsiX;
	byte uIrq;					//0xFF with messages.
	bool bMasked;				//The line is off until the answer was read. With gLineLock.
	bool bTaken;				//An answer was read whose interrupt may still be on its way. With gLineLock.
	volatile uint uInterrupts;
	uint uSilentWaits;
	WAITQUEUE Queue;
} CONTROLLER;

typedef struct _tag_Nvme_Disk {
	CONTROLLER *pController;
	uint uNumber;				//Of the controller, from 1.
	ATADISKINFO Info;
} NVMEDISK;

static CONTROLLER gControllers[NVME_CONTROLLERS];
static uint gControllerCount;
static NVMEDISK *gDisks[NVME_DISKS];
static uint gDiskCount;
static byte *gBuffer;			//NVME_BUFFER_BYTES, on its way to or from a disk. Starts at a page.
static bool gBroken;
static SPINLOCK gLineLock;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The compiler may not move reads and writes of memory over this. The processor does not do that with those that matter here.
static inline void KeepOrder(void)
{
	__asm__ __volatile__ ("" : : : "memory");
}

static uint Read(const CONTROLLER *pController, uint uRegister)
{
	return *(volatile uint *)(pController->pRegisters + uRegister);
}

static void Write(CONTROLLER *pController, uint uRegister, uint uValue)
{
	*(volatile uint *)(pController->pRegisters + uRegister) = uValue;
}

//A register for an address. The upper half is 0, see DeviceAddress().
static void WriteAddress(CONTROLLER *pController, uint uRegister, const volatile void *pMemory)
{
	Write(pController, uRegister, DeviceAddress(pMemory));
	Write(pController, uRegister + 4, 0);
}

//Waits until REG_STATUS has uValue in the bits of uMask. Returns false if that takes longer than uTimeout milliseconds, or the controller has gone. With
//	bFatal also if it says that it has failed.
static bool WaitStatus(CONTROLLER *pController, uint uMask, uint uValue, uint uTimeout, bool bFatal)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		const ui64 uPassed = GetMicroseconds() - uStart; //Before the register: a virtual machine can stand still in between.
		const uint uStatus = Read(pController, REG_STATUS);
		if(uStatus == GONE)
		{
			return false;
		}
		if((uStatus & uMask) == uValue)
		{
			return true;
		}
		if((bFatal && (uStatus & STATUS_FATAL)) || uPassed > (ui64)uTimeout * 1000)
		{
			return false;
		}
		if(uPassed > 2000 && Scheduler::CanWait())
		{
			Sleep(1);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is there an answer that was not read yet? Also for the interrupt handler.
static bool HasAnswer(const NVMEQUEUE *pQueue)
{
	return (pQueue->pAnswers[pQueue->uNextAnswer].uStatus & ANSWER_PHASE) == pQueue->uPhase;
}

//Goes on to the next answer, and tells the controller.
static void TakeAnswer(CONTROLLER *pController, NVMEQUEUE *pQueue)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gLineLock); //The interrupt handler reads the place of the answer.
	if(++pQueue->uNextAnswer == pQueue->uEntries)
	{
		pQueue->uNextAnswer = 0;
		pQueue->uPhase ^= ANSWER_PHASE;
	}
	*pQueue->pAnswerBell = pQueue->uNextAnswer;
	pController->bTaken = !pController->bMasked;
	if(pController->bMasked)
	{
		pController->bMasked = false;
		Write(pController, REG_MASK_OFF, 1);
	}
	Spin_Release(&gLineLock);
	Irq_Restore(uFlags);
}

//Waits until there is an answer. The queue generation is read before looking, so that an interrupt in between ends the wait at once.
static bool WaitForAnswer(CONTROLLER *pController, const NVMEQUEUE *pQueue, uint uTimeout)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		const uint uSeen = pController->Queue.uGeneration;
		if(HasAnswer(pQueue))
		{
			return true;
		}
		const ui64 uPassed = GetMicroseconds() - uStart;
		if(uPassed > (ui64)uTimeout * 1000)
		{
			return HasAnswer(pQueue); //A virtual machine can stand still between the two lines above, and the disk was done meanwhile.
		}
		if(uPassed < SPIN_TIME)
		{
			continue;
		}
		const uint uStatus = Read(pController, REG_STATUS);
		if(uStatus == GONE || (uStatus & STATUS_FATAL))
		{
			return HasAnswer(pQueue);
		}
		if(!Scheduler::CanWait())
		{
			continue;
		}
		if(pController->Interrupts == NVME_POLLED || IRQ_HasGivenUp(pController->uIrq))
		{
			if(uPassed > 1000)
			{
				Sleep(1); //Others can use the CPU.
			}
			continue;
		}
		if(Scheduler::Wait(&pController->Queue, uSeen, WAIT_SLICE, false) == WAKE_TIMEOUT && pController->uInterrupts == 0
			&& ++pController->uSilentWaits >= SILENT_WAITS)
		{
			if(pController->Interrupts == NVME_LINE)
			{
				Write(pController, REG_MASK_ON, 1);
			}
			pController->Interrupts = NVME_POLLED;
			Serial->Log("NVMe: the controller never interrupted, polling instead.");
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum RUNRESULT {
	RUN_OK = 0,
	RUN_FAILED,			//The controller refused the command, or the disk could not do it. Maybe the next time.
	RUN_REFUSED,		//It will never work.
	RUN_NO_ANSWER		//Nothing works before the next StartQueues().
};

//Puts the command in the queue, and waits for its answer.
static RUNRESULT Run(CONTROLLER *pController, NVMEQUEUE *pQueue, NVMECOMMAND *pCommand, uint uTimeout)
{
	const uint uId = ++pController->uLastId & 0xFFFF;
	const uint uCode = pCommand->uCommand;
	pCommand->uCommand = uCode | (uId << 16);
	pQueue->pCommands[pQueue->uNextCommand] = *pCommand;
	pQueue->uNextCommand = (pQueue->uNextCommand + 1) % pQueue->uEntries;
	KeepOrder(); //All of it must be in memory before the controller looks.
	*pQueue->pCommandBell = pQueue->uNextCommand;

	while(WaitForAnswer(pController, pQueue, uTimeout))
	{
		KeepOrder(); //The data is only read after this.
		const uint uStatus = pQueue->pAnswers[pQueue->uNextAnswer].uStatus;
		TakeAnswer(pController, pQueue);
		if((uStatus & 0xFFFF) != uId)
		{
			Serial->Log("NVMe: an answer to command %u, but %u is running.", uStatus & 0xFFFF, uId);
			continue;
		}
		if(!ANSWER_RESULT(uStatus))
		{
			return RUN_OK;
		}
		Serial->Log("NVMe: %s command 0x%x failed with 0x%x.", pQueue->uNumber ? "disk" : "admin", uCode, ANSWER_RESULT(uStatus));
		return (uStatus & ANSWER_NO_RETRY) ? RUN_REFUSED : RUN_FAILED;
	}
	Serial->Log("NVMe: no answer to %s command 0x%x, status 0x%x.", pQueue->uNumber ? "disk" : "admin", uCode, Read(pController, REG_STATUS));
	return RUN_NO_ANSWER;
}

//A command about the controller, whose data goes to pIdentify if it has any.
static bool RunAdmin(CONTROLLER *pController, uint uCommand, uint uDisk, const void *pMemory, uint uArgument0, uint uArgument1)
{
	NVMECOMMAND Command;
	memset(&Command, 0, sizeof(Command));
	Command.uCommand = uCommand;
	Command.uDisk = uDisk;
	Command.uData = pMemory ? DeviceAddress(pMemory) : 0;
	Command.uArguments[0] = uArgument0;
	Command.uArguments[1] = uArgument1;
	return Run(pController, &pController->Admin, &Command, COMMAND_TIMEOUT) == RUN_OK;
}

static bool Identify(CONTROLLER *pController, uint uWhat, uint uDisk)
{
	memset(pController->pIdentify, 0, PAGE_BYTES);
	return RunAdmin(pController, ADMIN_IDENTIFY, uDisk, pController->pIdentify, uWhat, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Turns the controller off, which makes it forget its queues. Returns false if it does not answer.
static bool TurnOff(CONTROLLER *pController)
{
	const uint uConfig = Read(pController, REG_CONFIG);
	if(uConfig == GONE)
	{
		return false;
	}
	if(uConfig & CONFIG_ENABLE)
	{
		//It must not be turned off while it is still starting. That it does not get ready is no reason to give up, it can have failed.
		(void)WaitStatus(pController, STATUS_READY, STATUS_READY, pController->uReadyTimeout, true);
		Write(pController, REG_CONFIG, uConfig & ~(CONFIG_ENABLE | CONFIG_SHUTDOWN));
	}
	return WaitStatus(pController, STATUS_READY, 0, pController->uReadyTimeout, false);
}

static void ClearQueue(NVMEQUEUE *pQueue)
{
	memset(pQueue->pCommands, 0, PAGE_BYTES);
	memset(pQueue->pAnswers, 0, PAGE_BYTES);
	pQueue->uNextCommand = 0;
	pQueue->uNextAnswer = 0;
	pQueue->uPhase = ANSWER_PHASE;
}

//Turns the controller off and on, with empty queues. For the start, and after it has failed. Returns false if it does not come back.
static bool StartQueues(CONTROLLER *pController)
{
	if(!TurnOff(pController))
	{
		return false;
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gLineLock);
	ClearQueue(&pController->Admin);
	ClearQueue(&pController->Disk);
	pController->bMasked = false;
	Spin_Release(&gLineLock);
	Irq_Restore(uFlags);

	const uint uLast = pController->Admin.uEntries - 1;
	Write(pController, REG_ADMIN_SIZES, uLast | (uLast << 16));
	WriteAddress(pController, REG_ADMIN_COMMANDS, pController->Admin.pCommands);
	WriteAddress(pController, REG_ADMIN_ANSWERS, pController->Admin.pAnswers);
	Write(pController, REG_CONFIG, CONFIG_ENTRIES);
	Write(pController, REG_CONFIG, CONFIG_ENTRIES | CONFIG_ENABLE);
	if(!pController->bMsiX)
	{
		//Turning it off has also cleared this. No command runs yet, so nothing can interrupt before.
		Write(pController, (pController->Interrupts == NVME_POLLED) ? REG_MASK_ON : REG_MASK_OFF, 0xFFFFFFFFu);
	}
	if(!WaitStatus(pController, STATUS_READY, STATUS_READY, pController->uReadyTimeout, true))
	{
		return false;
	}

	//One pair of queues, the numbers in the command are one less. Some controllers want to hear that first, others do not know it.
	(void)RunAdmin(pController, ADMIN_SET_FEATURES, 0, NULL, FEATURE_QUEUES, 0);
	const NVMEQUEUE *pQueue = &pController->Disk;
	const uint uSize = pQueue->uNumber | ((pQueue->uEntries - 1) << 16);
	return RunAdmin(pController, ADMIN_CREATE_ANSWERS, 0, pQueue->pAnswers, uSize, QUEUE_IN_ONE_PIECE | QUEUE_INTERRUPTS)
		&& RunAdmin(pController, ADMIN_CREATE_COMMANDS, 0, pQueue->pCommands, uSize, QUEUE_IN_ONE_PIECE | (pQueue->uNumber << 16));
}

//Runs a command for a disk, again if it fails. uBytes of gBuffer are its data.
static bool RunDisk(NVMEDISK *pDisk, uint uCode, uint uSector, uint uBytes, uint uTimeout)
{
	CONTROLLER *pController = pDisk->pController;
	for(uint uTry = 0; uTry < COMMAND_TRIES && !pController->bDead; uTry++)
	{
		NVMECOMMAND Command;
		memset(&Command, 0, sizeof(Command));
		Command.uCommand = uCode;
		Command.uDisk = pDisk->uNumber;
		if(uBytes)
		{
			Command.uData = DeviceAddress(gBuffer);
			Command.uMore = (uBytes <= PAGE_BYTES) ? 0 : (uBytes <= 2 * PAGE_BYTES) ? DeviceAddress(gBuffer + PAGE_BYTES) : DeviceAddress(pController->pList);
			Command.uArguments[0] = uSector;
			Command.uArguments[2] = uBytes / SECTOR_SIZE - 1;
		}
		const RUNRESULT Result = Run(pController, &pController->Disk, &Command, uTimeout);
		if(Result == RUN_OK)
		{
			return true;
		}
		if(Result == RUN_REFUSED)
		{
			return false;
		}
		if(Result == RUN_NO_ANSWER)
		{
			pController->bDead = !StartQueues(pController); //It may still write to the buffer before this.
			Serial->Log("NVMe: the controller %s.", pController->bDead ? "does not answer anymore" : "was reset");
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NVMe::Transfer(uint uDisk, uint uSector, uint uCount, byte *pOut, const byte *pIn)
{
	if(uDisk >= gDiskCount)
	{
		return false;
	}
	NVMEDISK *pDisk = gDisks[uDisk];
	if(uSector > pDisk->Info.uSectors || uCount > pDisk->Info.uSectors - uSector)
	{
		return false;
	}
	const uint uMost = pDisk->pController->uMostBytes / SECTOR_SIZE;
	while(uCount > 0)
	{
		const uint uPart = (uCount < uMost) ? uCount : uMost;
		const uint uBytes = uPart * SECTOR_SIZE;
		if(!pOut && pIn)
		{
			memcpy(gBuffer, pIn, uBytes);
		}
		else if(!pOut)
		{
			memset(gBuffer, 0, uBytes);
		}
		if(!RunDisk(pDisk, pOut ? DISK_READ : DISK_WRITE, uSector, uBytes, COMMAND_TIMEOUT))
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

bool NVMe::Flush(uint uDisk)
{
	return uDisk < gDiskCount && (!gDisks[uDisk]->pController->bCache || RunDisk(gDisks[uDisk], DISK_FLUSH, 0, 0, FLUSH_TIMEOUT));
}

void NVMe::Stop(void)
{
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++) //All at once, it can take a while.
	{
		CONTROLLER *pController = &gControllers[uIndex];
		if(pController->uDisks && !pController->bDead)
		{
			Write(pController, REG_CONFIG, (Read(pController, REG_CONFIG) & ~CONFIG_SHUTDOWN) | CONFIG_SHUTDOWN_NOW);
		}
	}
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		CONTROLLER *pController = &gControllers[uIndex];
		if(pController->uDisks && !pController->bDead)
		{
			if(!WaitStatus(pController, STATUS_SHUTDOWN, STATUS_SHUTDOWN_OK, SHUTDOWN_TIMEOUT, false))
			{
				Serial->Log("NVMe: the controller did not confirm that it is ready to be turned off.");
			}
			pController->bDead = true;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NVMe::DiskCount(void)
{
	return gDiskCount;
}

const ATADISKINFO *NVMe::Info(uint uDisk)
{
	return (uDisk < gDiskCount) ? &gDisks[uDisk]->Info : NULL;
}

bool NVMe::HasController(uint uBus, uint uDevice, uint uFunction)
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

bool NVMe::IsBroken(void)
{
	return gBroken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Get16(const byte *pData)
{
	return pData[0] | ((uint)pData[1] << 8);
}

static uint Get32(const byte *pData)
{
	return Get16(pData) | (Get16(pData + 2) << 16);
}

//Texts have a fixed length, with spaces after them. pOut has uOutBytes, all 0.
static void CopyText(char *pOut, uint uOutBytes, const byte *pText, uint uBytes)
{
	uBytes = (uBytes < uOutBytes) ? uBytes : uOutBytes - 1;
	while(uBytes > 0 && (pText[uBytes - 1] <= ' ' || pText[uBytes - 1] > '~'))
	{
		uBytes--;
	}
	for(uint uIndex = 0; uIndex < uBytes; uIndex++)
	{
		pOut[uIndex] = (pText[uIndex] >= ' ' && pText[uIndex] <= '~') ? pText[uIndex] : ' ';
	}
}

//Adds the disk to gDisks if it can be used. pModel is what the controller has said about itself, like the name.
static void AddDisk(CONTROLLER *pController, uint uNumber, const ATADISKINFO *pModel)
{
	if(!Identify(pController, IDENTIFY_DISK, uNumber))
	{
		gBroken = true;
		return;
	}
	const byte *pData = pController->pIdentify;
	const uint uSectorsLow = Get32(pData), uSectorsHigh = Get32(pData + 4);
	if(!uSectorsLow && !uSectorsHigh)
	{
		return; //There is no disk with this number.
	}
	const uint uFormat = (pData[26] & 15) | ((pData[25] > 15) ? (pData[26] >> 1) & 0x30 : 0);
	const byte *pFormat = pData + 128 + uFormat * 4;
	if(Get16(pFormat) != 0 || (1u << (pFormat[2] & 31)) != SECTOR_SIZE)
	{
		gBroken = true;
		Serial->Log("NVMe: disk %u can not be used, its sectors have %u bytes and %u more. They must have 512.", uNumber, 1u << (pFormat[2] & 31), Get16(pFormat));
		return;
	}
	if(gDiskCount == NVME_DISKS)
	{
		gBroken = true;
		Serial->Log("NVMe: there are more than %u disks.", NVME_DISKS);
		return;
	}
	NVMEDISK *pDisk = (NVMEDISK *)calloc(sizeof(NVMEDISK), 1);
	if(!pDisk)
	{
		gBroken = true;
		return;
	}
	pDisk->pController = pController;
	pDisk->uNumber = uNumber;
	pDisk->Info = *pModel;
	pDisk->Info.bPresent = true;
	pDisk->Info.uBytesPerSector = SECTOR_SIZE;
	pDisk->Info.uSectors = uSectorsHigh ? 0xFFFFFFFFu : uSectorsLow; //Sectors have 32 bits: the first 2 TB.
	pDisk->Info.uCapacity = (ui64)pDisk->Info.uSectors * SECTOR_SIZE;
	gDisks[gDiskCount++] = pDisk;
	pController->uDisks++;
}

//Finds the disks of the controller. Returns false if it does not say what it is.
static bool FindDisks(CONTROLLER *pController)
{
	if(!Identify(pController, IDENTIFY_CONTROLLER, 0))
	{
		return false;
	}
	const byte *pData = pController->pIdentify;
	ATADISKINFO Model;
	memset(&Model, 0, sizeof(Model));
	CopyText(Model.sSerialNumber, sizeof(Model.sSerialNumber), pData + 4, 20);
	CopyText(Model.sModel, sizeof(Model.sModel), pData + 24, 40);
	CopyText(Model.sFirmwareRev, sizeof(Model.sFirmwareRev), pData + 64, 8);
	const uint uMostPages = pData[77]; //As a power of 2, or 0 if there is no limit.
	if(uMostPages > 0 && uMostPages < 16 && (PAGE_BYTES << uMostPages) < NVME_BUFFER_BYTES)
	{
		pController->uMostBytes = PAGE_BYTES << uMostPages;
	}
	pController->bCache = (pData[525] & 1) != 0;
	const uint uHighest = Get32(pData + 516);

	//The list has the numbers that there are. Version 1.0 does not have it, there they are all tried.
	uint uNumbers[NVME_DISKS];
	uint uCount = 0;
	if(pController->uVersion >= 0x00010100 && Identify(pController, IDENTIFY_LIST, 0))
	{
		while(uCount < NVME_DISKS && Get32(pController->pIdentify + uCount * 4))
		{
			uNumbers[uCount] = Get32(pController->pIdentify + uCount * 4);
			uCount++;
		}
	}
	if(!uCount)
	{
		for(; uCount < NVME_DISKS && uCount < uHighest; uCount++)
		{
			uNumbers[uCount] = uCount + 1;
		}
	}
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		AddDisk(pController, uNumbers[uIndex], &Model);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Memory that starts at a page, all 0.
static byte *AllocatePages(uint uPages)
{
	byte *pMemory = (byte *)calloc((uPages + 1) * PAGE_BYTES, 1);
	return pMemory ? pMemory + (PAGE_BYTES - DeviceAddress(pMemory) % PAGE_BYTES) % PAGE_BYTES : NULL;
}

static void PrepareQueue(CONTROLLER *pController, NVMEQUEUE *pQueue, uint uNumber, uint uEntries, uint uBellBytes, byte *pMemory)
{
	volatile byte *pBells = pController->pRegisters + REG_DOORBELLS + 2 * uNumber * uBellBytes;
	pQueue->uNumber = uNumber;
	pQueue->uEntries = uEntries;
	pQueue->pCommands = (NVMECOMMAND *)pMemory;
	pQueue->pAnswers = (NVMEANSWER *)(pMemory + PAGE_BYTES);
	pQueue->pCommandBell = (volatile uint *)pBells;
	pQueue->pAnswerBell = (volatile uint *)(pBells + uBellBytes);
}

//Makes the registers from uFrom to uTo available.
static bool MapRegisters(uintptr_t uFrom, uintptr_t uTo)
{
	for(uintptr_t uPage = uFrom & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1); uPage < uTo; uPage += MEMORY_PAGE_SIZE)
	{
		if(!Paging_MapRegisters(uPage))
		{
			return false;
		}
	}
	return true;
}

//Turns on a controller, and adds its disks to gDisks. Returns what is wrong with it, or NULL.
static const char *StartController(CONTROLLER *pController, uintptr_t uAddress)
{
	const uint uCap = Read(pController, REG_CAP), uCapHigh = Read(pController, REG_CAP + 4);
	pController->uVersion = Read(pController, REG_VERSION);
	pController->uReadyTimeout = (uCap >> 24) * CAP_TIMEOUT_UNIT;
	if(pController->uReadyTimeout < READY_TIMEOUT)
	{
		pController->uReadyTimeout = READY_TIMEOUT;
	}
	if(!(uCapHigh & CAP_HIGH_NVM) || ((uCapHigh >> 16) & 15) != 0)
	{
		return "it is of a kind that has no driver";
	}
	const uint uBellBytes = 4u << (uCapHigh & 15);
	if(!MapRegisters(uAddress + REG_DOORBELLS, uAddress + REG_DOORBELLS + 4 * uBellBytes))
	{
		return "its registers can not be used";
	}
	byte *pMemory = AllocatePages(PAGES);
	if(!pMemory || (!gBuffer && !(gBuffer = AllocatePages(BUFFER_PAGES))))
	{
		return "there is not enough memory";
	}
	const uint uMostEntries = (uCap & 0xFFFF) + 1;
	const uint uEntries = (uMostEntries < QUEUE_ENTRIES) ? uMostEntries : QUEUE_ENTRIES;
	PrepareQueue(pController, &pController->Admin, 0, QUEUE_ENTRIES, uBellBytes, pMemory); //The limit is not for this one.
	PrepareQueue(pController, &pController->Disk, 1, uEntries, uBellBytes, pMemory + 2 * PAGE_BYTES);
	pController->pList = (uint *)(pMemory + 4 * PAGE_BYTES);
	pController->pIdentify = pMemory + 5 * PAGE_BYTES;
	pController->uMostBytes = NVME_BUFFER_BYTES;
	for(uint uPage = 1; uPage < BUFFER_PAGES; uPage++)
	{
		pController->pList[(uPage - 1) * 2] = DeviceAddress(gBuffer + uPage * PAGE_BYTES); //The upper halves are 0.
	}
	if(!StartQueues(pController))
	{
		return "it does not start";
	}
	return FindDisks(pController) ? NULL : "it does not say what it is";
}

void NVMe::Initialize(BootStatusMsg bootStatusMsg)
{
	PCIDEVICE Pci;
	for(uint uIndex = 0; gControllerCount < NVME_CONTROLLERS && PCI::FindClass(PCI_CLASS_STORAGE, PCI_SUBCLASS_NVME, &Pci, uIndex); uIndex++)
	{
		if(PCI::Interface(&Pci) != PCI_INTERFACE_NVME)
		{
			continue;
		}
		const uintptr_t uAddress = PCI::MemoryBase(&Pci);
		if(!uAddress || !MapRegisters(uAddress, uAddress + REG_DOORBELLS))
		{
			Serial->Log("NVMe: the registers of controller %04x:%04x can not be used.", Pci.uVendor, Pci.uDeviceId);
			continue;
		}
		CONTROLLER *pController = &gControllers[gControllerCount];
		pController->Pci = Pci;
		pController->uIrq = 0xFF;
		pController->pRegisters = (volatile byte *)RegistersToPointer(uAddress);
		PCI::PowerOn(&Pci);
		PCI::Enable(&Pci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
		if(Read(pController, REG_STATUS) == GONE)
		{
			continue; //Nothing answers there.
		}
		gControllerCount++;
		const char *sProblem = StartController(pController, uAddress);
		if(sProblem)
		{
			gBroken = true;
			Serial->Log("NVMe: controller %04x:%04x can not be used, %s. Status 0x%x.", Pci.uVendor, Pci.uDeviceId, sProblem, Read(pController, REG_STATUS));
			continue;
		}

		char sText[96];
		const uint uVersion = pController->uVersion;
		snprintf(sText, sizeof(sText), "NVMe %u.%u controller %04x:%04x, %u disk%s.", uVersion >> 16, (uVersion >> 8) & 0xFF, Pci.uVendor, Pci.uDeviceId,
			pController->uDisks, (pController->uDisks == 1) ? "" : "s");
		bootStatusMsg(BMS_VERBOSE, sText);
		Serial->Log("%s", sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The handler for messages, of all controllers. It runs on any CPU and without the kernel lock.
static void Interrupted(struct regs *r)
{
	(void)r;
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		if(gControllers[uIndex].Interrupts == NVME_MESSAGES)
		{
			gControllers[uIndex].uInterrupts++;
			Scheduler::WakeAll(&gControllers[uIndex].Queue);
		}
	}
}

//The handler for the interrupt line. A controller holds it until its answer was read, which the thread does: so the line is turned off until then. If
//	the disk was so fast that the thread has already read it, the interrupt was still from this controller.
static bool Service(void)
{
	bool bAny = false;
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		CONTROLLER *pController = &gControllers[uIndex];
		if(pController->Interrupts != NVME_LINE)
		{
			continue;
		}
		Spin_Acquire(&gLineLock); //Interrupts are off here.
		const bool bMine = !pController->bMasked && (HasAnswer(&pController->Disk) || HasAnswer(&pController->Admin));
		if(bMine)
		{
			pController->bMasked = true;
			pController->uInterrupts++;
			Write(pController, REG_MASK_ON, 1);
			(void)Read(pController, REG_STATUS); //Only then the line is really off.
		}
		else if(pController->bTaken)
		{
			pController->uInterrupts++;
			bAny = true;
		}
		pController->bTaken = false;
		Spin_Release(&gLineLock);
		if(bMine)
		{
			bAny = true;
			Scheduler::WakeAll(&pController->Queue);
		}
	}
	return bAny;
}

void NVMe::StartInterrupts(BootStatusMsg bootStatusMsg)
{
	uint uVector = 0;	//All controllers that send messages use the same one.
	uint uLines = 0;	//The IRQs that have the handler, as bits.
	MutexGuard Guard(&gStorageLock); //No command may run meanwhile.
	for(uint uIndex = 0; uIndex < gControllerCount; uIndex++)
	{
		CONTROLLER *pController = &gControllers[uIndex];
		if(!pController->uDisks)
		{
			continue;
		}
		const byte uIrq = PCI::Irq(&pController->Pci);
		char sText[64] = "NVMe is polled.";
		Write(pController, REG_MASK_OFF, 0xFFFFFFFFu); //All answers were read. With MSI-X it can not be used anymore, but some still obey it.
		if(Smp::IsApicEnabled() && (PCI::Capability(&pController->Pci, PCI_CAP_MSIX) || PCI::Capability(&pController->Pci, PCI_CAP_MSI))
			&& (uVector || (uVector = IRQ_AllocateVector("NVMe", Interrupted, false)) != 0))
		{
			const uint uApicId = Scheduler::GetCpu(0)->uApicId;
			pController->bMsiX = PCI::EnableMsiX(&pController->Pci, uApicId, uVector);
			if(pController->bMsiX || PCI::EnableMsi(&pController->Pci, uApicId, uVector))
			{
				pController->Interrupts = NVME_MESSAGES;
				snprintf(sText, sizeof(sText), "NVMe interrupts with messages%s.", pController->bMsiX ? " (MSI-X)" : "");
			}
		}
		if(pController->Interrupts == NVME_POLLED && uIrq < 16 && ((uLines & (1u << uIrq)) || IRQ_InstallPci(bootStatusMsg, uIrq, "NVMe", Service)))
		{
			uLines |= 1u << uIrq;
			pController->uIrq = uIrq;
			pController->Interrupts = NVME_LINE;
			snprintf(sText, sizeof(sText), "NVMe interrupts with IRQ %u.", (uint)uIrq);
		}
		if(pController->Interrupts == NVME_POLLED)
		{
			Write(pController, REG_MASK_ON, 0xFFFFFFFFu);
		}
		bootStatusMsg(BMS_VERBOSE, sText);
		Serial->Log("%s", sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

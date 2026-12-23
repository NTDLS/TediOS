////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICDISKS_CPP_
#define _SYNTHETICDISKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The SCSI controllers of Hyper-V. In a generation 2 machine all disks and CD drives are on one, a generation 1 machine can have them besides its IDE disks.

    A controller is a device of the VMBus. A command goes to it as one packet: the command of SCSI, and where the memory for the data is. Hyper-V
        copies the data itself and answers. The answer has the status, and the reason if it failed ("sense").

    A controller has up to 64 places. The thread "SCSI" asks each of them what is in it, at the start and each time that Hyper-V says that something has
        changed: disks can be added and taken out while the machine runs. It gives them to ATADisks and SimpleFileSystem. From there on, the threads that
        read and write files use them. CONTROLLER::Lock keeps the two apart. It comes after gStorageLock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "SyntheticDisks.h"
#include "VMBus.h"

#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/ATADisks.h"
#include "../Drivers/BiosDisks.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The packets. All have the same size.

#define OP_ANSWER				1
#define OP_REMOVED				2		//From Hyper-V, like OP_CHANGED: a disk was taken out.
#define OP_COMMAND				3
#define OP_BEGIN				7		//The questions at the start, in this order.
#define OP_END					8
#define OP_VERSION				9
#define OP_PROPERTIES			10
#define OP_CHANGED				11		//There is another disk.

#define FLAG_WANT_ANSWER		1

#define DATA_OUT				0		//DISKPACKET.Command.uDirection.
#define DATA_IN					1
#define DATA_NONE				2

#define TRANSFER_ASYNC			0x08	//DISKPACKET.Command.uFlags.
#define TRANSFER_IN				0x40
#define TRANSFER_OUT			0x80

#define RESULT_MASK				0x3F	//DISKPACKET.Command.uResult.
#define RESULT_SUCCESS			0x01
#define RESULT_NO_DEVICE		0x08
#define RESULT_OTHER_LENGTH		0x12	//It has moved less than there is room for.
#define RESULT_NO_UNIT			0x20
#define RESULT_HAS_SENSE		0x80

#define STATUS_CHECK			2		//DISKPACKET.Command.uStatus: the sense says why it failed.

#define COMMAND_BYTES			52
#define SENSE_BYTES				20
#define COMMAND_SECONDS			60

typedef struct _tag_Disk_Command {
	ushort uSize;				//COMMAND_BYTES.
	byte uResult;				//RESULT_*
	byte uStatus;				//Of SCSI, 0 is good.
	byte uPort;
	byte uPath;
	byte uTarget;
	byte uUnit;					//The place on the controller.
	byte uCommandBytes;
	byte uSenseBytes;
	byte uDirection;
	byte uReserved;
	uint uBytes;				//In the answer: how many were moved.
	union {
		byte Command[16];
		byte Sense[SENSE_BYTES];
	};
	ushort uReserved2;
	byte uQueueTag;
	byte uQueueAction;
	uint uFlags;
	uint uTimeout;				//Seconds.
	uint uSortKey;
} __attribute__((packed)) DISKCOMMAND;

typedef struct _tag_Disk_Properties {
	uint uReserved;
	ushort uMaxChannels;
	ushort uReserved2;
	uint uFlags;
	uint uMaxBytes;				//Of one command.
} DISKPROPERTIES;

typedef struct _tag_Disk_Packet {
	uint uOperation;			//OP_*
	uint uFlags;
	uint uStatus;				//0 is good.
	union {
		DISKCOMMAND Command;
		DISKPROPERTIES Properties;
		ushort uVersion;		//The next 2 bytes are the revision, always 0.
		byte Bytes[COMMAND_BYTES];
	};
} __attribute__((packed)) DISKPACKET;

typedef char DISKCOMMAND_SIZE_CHECK[sizeof(DISKCOMMAND) == COMMAND_BYTES ? 1 : -1];
typedef char DISKPACKET_SIZE_CHECK[sizeof(DISKPACKET) == 64 ? 1 : -1];

//What is asked for, the newest first: Windows 10, 8.1 and 8.
static const ushort gVersions[] = { 0x0602, 0x0600, 0x0501 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SCSI.

#define SCSI_TEST_READY			0x00
#define SCSI_SENSE				0x03
#define SCSI_INQUIRY			0x12
#define SCSI_CAPACITY			0x25
#define SCSI_READ				0x28
#define SCSI_WRITE				0x2A
#define SCSI_SYNC				0x35

#define PAGE_IDENTITY			0x83	//Of SCSI_INQUIRY: a number that no other disk has.

#define TYPE_DISK				0
#define TYPE_CD					5
#define TYPE_NONE				0xFF

#define SENSE_NOT_READY			2
#define SENSE_REFUSED			5		//It does not know the command.
#define SENSE_ATTENTION			6		//Something has changed.
#define SENSE_PROTECTED			7

//What Execute() returns.
#define EXECUTE_OK				0
#define EXECUTE_REFUSED			1		//See SenseKey().
#define EXECUTE_NO_UNIT			2
#define EXECUTE_BROKEN			3		//The controller does not do what it should.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONTROLLERS				4		//As many as VMBus.cpp has channels for.
#define UNITS					64		//Places on a controller.
#define BUFFER_BYTES			VMBUS_MAX_MEMORY
#define PACKET_BYTES			512		//More than the largest packet that Hyper-V sends.
#define WAIT_SLICE				1000	//Milliseconds.
#define WAIT_SLICES				120		//More than COMMAND_SECONDS: the disk of the host can be busy.
#define TRIES					4
#define START_WAIT				10000	//Milliseconds that the start of the kernel waits for the disks at most.
#define DISKS_STACK_SIZE		8192
#define IDENTITY_BYTES			64

typedef struct _tag_Controller {
	struct _tag_Vmbus_Channel * volatile pChannel; //NULL if there is none.
	bool bStarted;				//The questions at the start were answered.
	volatile bool bBroken;		//Not used anymore.
	volatile bool bScan;		//Something has changed.
	volatile bool bScanned;		//Its disks are known.
	byte *pBuffer;				//BUFFER_BYTES.
	uint uMaxBytes;				//Of one command.
	MUTEX Lock;					//For one command after the other, and pBuffer.

	SPINLOCK AnswerLock;		//For what follows, with interrupts off.
	ui64 uAsked;				//The number of the last question.
	volatile bool bAnswered;
	DISKPACKET Answer;
	byte Received[PACKET_BYTES];
	WAITQUEUE Queue;
} CONTROLLER;

typedef struct _tag_Unit {
	CONTROLLER *pController;	//NULL if this one is free.
	byte uNumber;				//Its place on the controller.
	volatile bool bReady;		//It was given to ATADisks.
	bool bFailed;				//It can not be used.
	byte Identity[IDENTITY_BYTES]; //Another disk can come to the same place.
	ATADISKINFO Info;
} UNIT;

static CONTROLLER gControllers[CONTROLLERS];
static UNIT gUnits[SYNTHETIC_DISKS];	//The number of a disk is its place in here.
static WAITQUEUE gWork;					//The thread waits for it, and who waits for the thread.
static bool gThread;					//It was created.

//The CD drive.
static CONTROLLER * volatile gCdController;	//NULL if there is none.
static byte gCdUnit;
static byte gCdSense[SENSE_BYTES];		//Why its last command failed. Hyper-V only says it once, with the command.
static bool gCdHasSense;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Questions and answers.

//Takes everything that has arrived. By the interrupt, and by the thread that waits.
static void TakePackets(CONTROLLER *pController)
{
	bool bWake = false, bChanged = false;
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pController->AnswerLock);
	VMBUSPACKET Packet;
	while(VMBus::Receive(pController->pChannel, pController->Received, PACKET_BYTES, &Packet))
	{
		const uint uBytes = Packet.uBytes - Packet.uOffset;
		const DISKPACKET *pData = (const DISKPACKET *)(pController->Received + Packet.uOffset);
		if(Packet.uType == VMBUS_PACKET_ANSWER)
		{
			if(Packet.uId == pController->uAsked && !pController->bAnswered)
			{
				memset(&pController->Answer, 0, sizeof(DISKPACKET));
				memcpy(&pController->Answer, pData, (uBytes < sizeof(DISKPACKET)) ? uBytes : sizeof(DISKPACKET));
				pController->bAnswered = true;
				bWake = true;
			}
		}
		else if(uBytes >= sizeof(uint) && (pData->uOperation == OP_CHANGED || pData->uOperation == OP_REMOVED))
		{
			pController->bScan = true;
			bChanged = true;
		}
	}
	Spin_Release(&pController->AnswerLock);
	Irq_Restore(uFlags);

	if(bWake)
	{
		Scheduler::WakeAll(&pController->Queue);
	}
	if(bChanged)
	{
		Scheduler::WakeAll(&gWork);
	}
}

//Counts the waits, and does not look at the clock: that jumps when the machine was saved and continues later.
static bool WaitForAnswer(CONTROLLER *pController)
{
	const ui64 uStart = GetMicroseconds();
	uint uSlices = 0;
	for(;;)
	{
		const uint uSeen = pController->Queue.uGeneration;
		if(pController->bAnswered)
		{
			return true;
		}
		if(!Scheduler::CanWait())
		{
			TakePackets(pController);
			if(GetMicroseconds() - uStart > (ui64)WAIT_SLICES * WAIT_SLICE * 1000)
			{
				return pController->bAnswered;
			}
		}
		else if(Scheduler::Wait(&pController->Queue, uSeen, WAIT_SLICE, false) == WAKE_TIMEOUT)
		{
			TakePackets(pController);
			if(++uSlices >= WAIT_SLICES)
			{
				return pController->bAnswered;
			}
		}
	}
}

//Sends a packet and waits for the answer, which is in CONTROLLER::Answer then. With uBytes from or to pBuffer. With CONTROLLER::Lock.
static bool Ask(CONTROLLER *pController, DISKPACKET *pPacket, uint uBytes)
{
	if(pController->bBroken)
	{
		return false;
	}
	pPacket->uFlags = FLAG_WANT_ANSWER;
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pController->AnswerLock);
	const ui64 uNumber = ++pController->uAsked;
	pController->bAnswered = false;
	Spin_Release(&pController->AnswerLock);
	Irq_Restore(uFlags);

	const bool bSent = uBytes ? VMBus::SendWithMemory(pController->pChannel, pPacket, sizeof(DISKPACKET), uNumber, pController->pBuffer, uBytes)
		: VMBus::Send(pController->pChannel, pPacket, sizeof(DISKPACKET), uNumber, true);
	if(!bSent || !WaitForAnswer(pController))
	{
		//Hyper-V may still use the buffer, so there can be no other command.
		pController->bBroken = true;
		Serial->Log("SCSI: controller %u does not answer anymore", (uint)(pController - gControllers));
		return false;
	}
	return true;
}

//Runs a command of SCSI, with uBytes from or to pBuffer. With CONTROLLER::Lock. Returns EXECUTE_*, and how much was moved in pMoved.
static uint Execute(CONTROLLER *pController, uint uUnit, const byte *pCommand, uint uCommandBytes, uint uBytes, bool bIn, uint *pMoved = NULL)
{
	DISKPACKET Packet;
	memset(&Packet, 0, sizeof(Packet));
	Packet.uOperation = OP_COMMAND;
	DISKCOMMAND *pOut = &Packet.Command;
	pOut->uSize = COMMAND_BYTES;
	pOut->uUnit = uUnit;
	pOut->uCommandBytes = uCommandBytes;
	pOut->uSenseBytes = SENSE_BYTES;
	pOut->uDirection = !uBytes ? DATA_NONE : bIn ? DATA_IN : DATA_OUT;
	pOut->uBytes = uBytes;
	pOut->uFlags = TRANSFER_ASYNC | (!uBytes ? 0 : bIn ? TRANSFER_IN : TRANSFER_OUT);
	pOut->uTimeout = COMMAND_SECONDS;
	memcpy(pOut->Command, pCommand, uCommandBytes);
	if(!Ask(pController, &Packet, uBytes))
	{
		return EXECUTE_BROKEN;
	}

	const DISKCOMMAND *pAnswer = &pController->Answer.Command;
	const uint uResult = pAnswer->uResult & RESULT_MASK;
	if(pMoved)
	{
		*pMoved = (pAnswer->uBytes < uBytes) ? pAnswer->uBytes : uBytes;
	}
	if(uResult == RESULT_NO_UNIT || uResult == RESULT_NO_DEVICE)
	{
		return EXECUTE_NO_UNIT;
	}
	return (pAnswer->uStatus == 0 && (uResult == RESULT_SUCCESS || uResult == RESULT_OTHER_LENGTH)) ? EXECUTE_OK : EXECUTE_REFUSED;
}

//Why the last command was refused, NULL if it is not known. With CONTROLLER::Lock.
static const byte *Sense(const CONTROLLER *pController)
{
	const DISKCOMMAND *pAnswer = &pController->Answer.Command;
	return (pAnswer->uStatus == STATUS_CHECK && (pAnswer->uResult & RESULT_HAS_SENSE)) ? pAnswer->Sense : NULL;
}

//SENSE_*, 0 if it is not known.
static uint SenseKey(const CONTROLLER *pController)
{
	const byte *pSense = Sense(pController);
	return pSense ? pSense[2] & 15 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The start of a controller, and what is on it.

static bool StartController(CONTROLLER *pController)
{
	MutexGuard Guard(&pController->Lock);
	DISKPACKET Packet;
	memset(&Packet, 0, sizeof(Packet));
	Packet.uOperation = OP_BEGIN;
	if(!Ask(pController, &Packet, 0) || pController->Answer.uStatus)
	{
		return false;
	}
	bool bAccepted = false;
	for(uint uIndex = 0; uIndex < sizeof(gVersions) / sizeof(gVersions[0]) && !bAccepted; uIndex++)
	{
		memset(&Packet, 0, sizeof(Packet));
		Packet.uOperation = OP_VERSION;
		Packet.uVersion = gVersions[uIndex];
		if(!Ask(pController, &Packet, 0))
		{
			return false;
		}
		bAccepted = pController->Answer.uStatus == 0;
	}
	memset(&Packet, 0, sizeof(Packet));
	Packet.uOperation = OP_PROPERTIES;
	if(!bAccepted || !Ask(pController, &Packet, 0) || pController->Answer.uStatus)
	{
		return false;
	}
	pController->uMaxBytes = BUFFER_BYTES;
	const uint uMaxBytes = pController->Answer.Properties.uMaxBytes & ~(MEMORY_PAGE_SIZE - 1);
	if(uMaxBytes && uMaxBytes < BUFFER_BYTES)
	{
		pController->uMaxBytes = uMaxBytes;
	}
	memset(&Packet, 0, sizeof(Packet));
	Packet.uOperation = OP_END;
	return Ask(pController, &Packet, 0) && pController->Answer.uStatus == 0;
}

static uint BigEndian(const byte *pData)
{
	return ((uint)pData[0] << 24) | ((uint)pData[1] << 16) | ((uint)pData[2] << 8) | pData[3];
}

//Copies text of a fixed length, without the spaces at its end.
static void CopyText(char *sOut, const byte *pText, uint uLength)
{
	uint uEnd = 0;
	for(uint uIndex = 0; uIndex < uLength; uIndex++)
	{
		sOut[uIndex] = (pText[uIndex] >= ' ' && pText[uIndex] <= '~') ? pText[uIndex] : ' ';
		uEnd = (sOut[uIndex] != ' ') ? uIndex + 1 : uEnd;
	}
	sOut[uEnd] = '\0';
}

//What is in this place? Returns TYPE_*, and pInfo gets its name. With CONTROLLER::Lock.
static byte Identify(CONTROLLER *pController, uint uUnit, ATADISKINFO *pInfo)
{
	const byte Inquiry[6] = { SCSI_INQUIRY, 0, 0, 0, 36, 0 };
	uint uMoved = 0;
	memset(pController->pBuffer, 0, 36);
	if(Execute(pController, uUnit, Inquiry, sizeof(Inquiry), 36, true, &uMoved) != EXECUTE_OK || uMoved < 5 || (pController->pBuffer[0] >> 5))
	{
		return TYPE_NONE; //The highest bits say that there could be something, but is not.
	}
	const byte *pAnswer = pController->pBuffer;
	memset(pInfo, 0, sizeof(ATADISKINFO));
	CopyText(pInfo->sModel, pAnswer + 8, 8);
	const uint uLength = strlen(pInfo->sModel);
	if(uLength)
	{
		pInfo->sModel[uLength] = ' ';
	}
	CopyText(pInfo->sModel + uLength + (uLength ? 1 : 0), pAnswer + 16, 16);
	CopyText(pInfo->sFirmwareRev, pAnswer + 32, 4);
	return pAnswer[0] & 0x1F;
}

//The number that only this disk has, all 0 if it does not say it. With CONTROLLER::Lock.
static void ReadIdentity(CONTROLLER *pController, uint uUnit, byte *pOut)
{
	const byte Inquiry[6] = { SCSI_INQUIRY, 1, PAGE_IDENTITY, 0, IDENTITY_BYTES, 0 };
	memset(pController->pBuffer, 0, IDENTITY_BYTES);
	uint uMoved = 0;
	const bool bGood = Execute(pController, uUnit, Inquiry, sizeof(Inquiry), IDENTITY_BYTES, true, &uMoved) == EXECUTE_OK;
	memset(pOut, 0, IDENTITY_BYTES);
	memcpy(pOut, pController->pBuffer, bGood ? uMoved : 0);
}

//Runs a command that reads the size. A disk can have something to report first, like that it is new. With CONTROLLER::Lock.
static bool AskSize(UNIT *pUnit, const byte *pCommand, uint uCommandBytes, uint uBytes)
{
	for(uint uTry = 0; uTry < TRIES; uTry++)
	{
		uint uMoved = 0;
		const uint uResult = Execute(pUnit->pController, pUnit->uNumber, pCommand, uCommandBytes, uBytes, true, &uMoved);
		if(uResult == EXECUTE_OK && uMoved >= uBytes)
		{
			return true;
		}
		if(uResult == EXECUTE_BROKEN || uResult == EXECUTE_NO_UNIT)
		{
			return false;
		}
	}
	return false;
}

//The size of a disk. False if it can not be used. With CONTROLLER::Lock.
static bool ReadSize(UNIT *pUnit)
{
	const byte *pAnswer = pUnit->pController->pBuffer;
	const byte Capacity[10] = { SCSI_CAPACITY, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	if(!AskSize(pUnit, Capacity, sizeof(Capacity), 8))
	{
		Serial->Log("SCSI: disk %s does not say how large it is", pUnit->Info.sModel);
		return false;
	}
	if(BigEndian(pAnswer + 4) != SECTOR_SIZE)
	{
		Serial->Log("SCSI: disk %s has sectors of %u bytes, only %u are supported", pUnit->Info.sModel, BigEndian(pAnswer + 4), SECTOR_SIZE);
		return false;
	}
	const uint uLast = BigEndian(pAnswer);
	pUnit->Info.uSectors = (uLast == 0xFFFFFFFFu) ? uLast : uLast + 1; //Sectors have 32 bits: the first 2 TB.
	pUnit->Info.uBytesPerSector = SECTOR_SIZE;
	pUnit->Info.uCapacity = (ui64)pUnit->Info.uSectors * SECTOR_SIZE;
	pUnit->Info.bPresent = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the disk to the rest of the kernel.
static void Publish(UNIT *pUnit)
{
	MutexGuard Guard(&gStorageLock);
	pUnit->bReady = true;
	const ushort uChannel = ATA->AddOther(ATA_KIND_SYNTHETIC, pUnit - gUnits, &pUnit->Info);
	if(!uChannel)
	{
		pUnit->bReady = false;
		pUnit->bFailed = true;
		Serial->Log("SCSI: disk %s is one too many", pUnit->Info.sModel);
		return;
	}
	Serial->Log("SCSI: disk %s with %u sectors, place %u of controller %u, is channel %u", pUnit->Info.sModel, pUnit->Info.uSectors,
		(uint)pUnit->uNumber, (uint)(pUnit->pController - gControllers), (uint)uChannel);
	if(SFS)
	{
		SFS->AttachDisk(uChannel, 0, pUnit->Info.uSectors);
	}
}

//Takes it out of the system.
static void Withdraw(UNIT *pUnit)
{
	MutexGuard Guard(&gStorageLock);
	const ushort uChannel = ATA->OtherChannel(ATA_KIND_SYNTHETIC, pUnit - gUnits);
	if(uChannel)
	{
		if(SFS)
		{
			SFS->DetachDisk(uChannel, 0);
		}
		ATA->RemoveOther(ATA_KIND_SYNTHETIC, pUnit - gUnits);
		Serial->Log("SCSI: disk %s on channel %u is gone", pUnit->Info.sModel, (uint)uChannel);
	}
	memset(pUnit, 0, sizeof(UNIT));
}

static UNIT *FindUnit(const CONTROLLER *pController, uint uNumber)
{
	for(uint uDisk = 0; uDisk < SYNTHETIC_DISKS; uDisk++)
	{
		if(gUnits[uDisk].pController == pController && (!pController || gUnits[uDisk].uNumber == uNumber))
		{
			return &gUnits[uDisk];
		}
	}
	return NULL;
}

//Looks at one place, and tells the rest of the kernel if something else is there now.
static void ScanUnit(CONTROLLER *pController, uint uNumber)
{
	ATADISKINFO Info;
	byte Identity[IDENTITY_BYTES];
	Scheduler::Lock(&pController->Lock);
	const byte uType = Identify(pController, uNumber, &Info);
	if(uType == TYPE_DISK)
	{
		ReadIdentity(pController, uNumber, Identity);
	}
	Scheduler::Unlock(&pController->Lock);
	if(pController->bBroken)
	{
		return; //That says nothing about the disks.
	}

	if(uType == TYPE_CD && !gCdController)
	{
		gCdUnit = uNumber;
		gCdHasSense = false;
		gCdController = pController;
		Serial->Log("SCSI: CD drive %s, place %u of controller %u", Info.sModel, uNumber, (uint)(pController - gControllers));
	}
	else if(uType != TYPE_CD && gCdController == pController && gCdUnit == uNumber)
	{
		gCdController = NULL;
	}

	UNIT *pUnit = FindUnit(pController, uNumber);
	if(pUnit && (uType != TYPE_DISK || memcmp(pUnit->Identity, Identity, IDENTITY_BYTES) != 0))
	{
		Withdraw(pUnit);
		pUnit = NULL;
	}
	if(pUnit || uType != TYPE_DISK)
	{
		return;
	}
	pUnit = FindUnit(NULL, 0);
	if(!pUnit)
	{
		Serial->Log("SCSI: there are more than %u disks", SYNTHETIC_DISKS);
		return;
	}
	pUnit->uNumber = uNumber;
	pUnit->Info = Info;
	memcpy(pUnit->Identity, Identity, IDENTITY_BYTES);
	pUnit->pController = pController;
	Scheduler::Lock(&pController->Lock);
	pUnit->bFailed = !ReadSize(pUnit);
	Scheduler::Unlock(&pController->Lock);
	if(!pUnit->bFailed)
	{
		Publish(pUnit);
	}
}

static void DisksThread(void *pArgument)
{
	(void)pArgument;
	(void)Bkl::ReleaseAll(); //The locks of the controllers are enough.
	for(;;)
	{
		const uint uSeen = gWork.uGeneration;
		for(uint uIndex = 0; uIndex < CONTROLLERS; uIndex++)
		{
			CONTROLLER *pController = &gControllers[uIndex];
			if(!pController->pChannel || pController->bBroken || !pController->bScan)
			{
				continue;
			}
			pController->bScan = false; //First: something can change meanwhile.
			if(!pController->bStarted && !(pController->bStarted = StartController(pController)))
			{
				pController->bBroken = true;
				Serial->Log("SCSI: controller %u can not be used", uIndex);
			}
			for(uint uUnit = 0; uUnit < UNITS && !pController->bBroken; uUnit++)
			{
				ScanUnit(pController, uUnit);
			}
			pController->bScanned = true;
			Scheduler::WakeAll(&gWork);
		}
		(void)Scheduler::Wait(&gWork, uSeen, WAIT_FOREVER, false);
	}
}

uint SyntheticDisks::WaitForDisks(void)
{
	const uint uStart = GetTickCount();
	if(!VMBus::WaitForOpen(&gDisksService, START_WAIT))
	{
		return 0;
	}
	for(;;)
	{
		const uint uSeen = gWork.uGeneration;
		bool bWaiting = false;
		for(uint uIndex = 0; uIndex < CONTROLLERS; uIndex++)
		{
			const CONTROLLER *pController = &gControllers[uIndex];
			bWaiting = bWaiting || (pController->pChannel && !pController->bScanned && !pController->bBroken);
		}
		if(!bWaiting || GetTickCount() - uStart >= START_WAIT)
		{
			break;
		}
		(void)Scheduler::Wait(&gWork, uSeen, 100, false);
	}
	uint uCount = 0;
	for(uint uDisk = 0; uDisk < SYNTHETIC_DISKS; uDisk++)
	{
		uCount += gUnits[uDisk].bReady ? 1 : 0;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//At most CONTROLLER::uMaxBytes, through the buffer.
static bool MoveSectors(UNIT *pUnit, uint uSector, uint uCount, byte *pOut, const byte *pIn)
{
	CONTROLLER *pController = pUnit->pController;
	const uint uBytes = uCount * SECTOR_SIZE;
	const byte Request[10] = { (byte)(pOut ? SCSI_READ : SCSI_WRITE), 0, (byte)(uSector >> 24), (byte)(uSector >> 16), (byte)(uSector >> 8), (byte)uSector,
		0, (byte)(uCount >> 8), (byte)uCount, 0 };
	MutexGuard Guard(&pController->Lock);
	if(pIn)
	{
		memcpy(pController->pBuffer, pIn, uBytes);
	}
	else if(!pOut)
	{
		memset(pController->pBuffer, 0, uBytes);
	}
	for(uint uTry = 0; uTry < TRIES; uTry++)
	{
		uint uMoved = 0;
		const uint uResult = Execute(pController, pUnit->uNumber, Request, sizeof(Request), uBytes, pOut != NULL, &uMoved);
		if(uResult == EXECUTE_OK && uMoved == uBytes)
		{
			if(pOut)
			{
				memcpy(pOut, pController->pBuffer, uBytes);
			}
			return true;
		}
		const uint uKey = (uResult == EXECUTE_REFUSED) ? SenseKey(pController) : 0;
		if(uKey == SENSE_ATTENTION)
		{
			continue; //It only had something to report.
		}
		Serial->Log("SCSI: disk %s failed at sector %u (%u, result 0x%x, status %u, sense %u)", pUnit->Info.sModel, uSector, uResult,
			(uint)pController->Answer.Command.uResult, (uint)pController->Answer.Command.uStatus, uKey);
		if(uResult == EXECUTE_BROKEN || uResult == EXECUTE_NO_UNIT || uKey == SENSE_PROTECTED)
		{
			return false;
		}
		if(uKey == SENSE_NOT_READY)
		{
			Sleep(500);
		}
	}
	return false;
}

bool SyntheticDisks::Transfer(uint uDisk, uint uSector, uint uCount, byte *pOut, const byte *pIn)
{
	UNIT *pUnit = (uDisk < SYNTHETIC_DISKS) ? &gUnits[uDisk] : NULL;
	if(!pUnit || !pUnit->bReady || uSector >= pUnit->Info.uSectors || uCount > pUnit->Info.uSectors - uSector)
	{
		return false;
	}
	const uint uMaxSectors = pUnit->pController->uMaxBytes / SECTOR_SIZE;
	while(uCount > 0)
	{
		const uint uPart = (uCount < uMaxSectors) ? uCount : uMaxSectors;
		if(!MoveSectors(pUnit, uSector, uPart, pOut, pIn))
		{
			return false;
		}
		pOut = pOut ? pOut + uPart * SECTOR_SIZE : NULL;
		pIn = pIn ? pIn + uPart * SECTOR_SIZE : NULL;
		uSector += uPart;
		uCount -= uPart;
	}
	return true;
}

bool SyntheticDisks::Finish(uint uDisk)
{
	UNIT *pUnit = (uDisk < SYNTHETIC_DISKS) ? &gUnits[uDisk] : NULL;
	if(!pUnit || !pUnit->bReady)
	{
		return false;
	}
	CONTROLLER *pController = pUnit->pController;
	MutexGuard Guard(&pController->Lock);
	const byte Sync[10] = { SCSI_SYNC, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	for(uint uTry = 0; uTry < TRIES; uTry++)
	{
		const uint uResult = Execute(pController, pUnit->uNumber, Sync, sizeof(Sync), 0, false);
		if(uResult == EXECUTE_OK || (uResult == EXECUTE_REFUSED && SenseKey(pController) == SENSE_REFUSED)) //It has no cache.
		{
			return true;
		}
		if(uResult != EXECUTE_REFUSED)
		{
			break;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SyntheticDisks::HasCDDrive(void)
{
	return gCdController != NULL;
}

bool SyntheticDisks::Packet(const byte *pPacket, void *pOut, uint uBytes)
{
	CONTROLLER *pController = gCdController;
	if(!pController || uBytes > pController->uMaxBytes)
	{
		return false;
	}
	MutexGuard Guard(&pController->Lock);
	if(pPacket[0] == SCSI_SENSE && gCdHasSense)
	{
		memcpy(pOut, gCdSense, (uBytes < SENSE_BYTES) ? uBytes : SENSE_BYTES);
		gCdHasSense = false;
		return uBytes <= SENSE_BYTES;
	}
	uint uMoved = 0;
	const uint uResult = Execute(pController, gCdUnit, pPacket, 12, uBytes, true, &uMoved);
	const byte *pSense = (uResult == EXECUTE_REFUSED) ? Sense(pController) : NULL;
	gCdHasSense = pSense != NULL;
	if(pSense)
	{
		memcpy(gCdSense, pSense, SENSE_BYTES);
	}
	if(uResult != EXECUTE_OK || uMoved != uBytes)
	{
		return false;
	}
	if(uBytes)
	{
		memcpy(pOut, pController->pBuffer, uBytes);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For the VMBus.

//By the interrupt of the bus.
static void DisksArrived(struct _tag_Vmbus_Channel *pChannel)
{
	for(uint uIndex = 0; uIndex < CONTROLLERS; uIndex++)
	{
		if(gControllers[uIndex].pChannel == pChannel)
		{
			TakePackets(&gControllers[uIndex]);
		}
	}
}

//By the thread of the bus. The questions come later, by our own thread.
static void DisksOpened(struct _tag_Vmbus_Channel *pChannel)
{
	CONTROLLER *pController = NULL;
	for(uint uIndex = 0; uIndex < CONTROLLERS && !pController; uIndex++)
	{
		pController = gControllers[uIndex].pChannel ? NULL : &gControllers[uIndex];
	}
	if(BIOSDISK_INSTEAD_OF_ATA || !pController || !(pController->pBuffer = (byte *)Mem->AllocPages(BUFFER_BYTES / MEMORY_PAGE_SIZE, 0)))
	{
		return;
	}
	pController->bScan = true;
	pController->pChannel = pChannel;
	if(!gThread)
	{
		gThread = Scheduler::CreateThread("SCSI", DisksThread, NULL, DISKS_STACK_SIZE) != NULL;
	}
	Scheduler::WakeAll(&gWork);
}

//ba6163d9-04a1-4d29-b605-72e2ffb1dc7f
const VMBUSSERVICE gDisksService = { "SCSI controller",
	{ 0xD9, 0x63, 0x61, 0xBA, 0xA1, 0x04, 0x29, 0x4D, 0xB6, 0x05, 0x72, 0xE2, 0xFF, 0xB1, 0xDC, 0x7F },
	false, DisksOpened, NULL, DisksArrived, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

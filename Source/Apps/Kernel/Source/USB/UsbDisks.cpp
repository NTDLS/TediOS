////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USBDISKS_CPP_
#define _USBDISKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    USB disks. See "Universal Serial Bus Mass Storage Class, Bulk-Only Transport" of the USB Implementers Forum, and the "SCSI Block Commands" of T10.

    Each command is a block of 31 bytes on one bulk pipe, then the data, and then an answer of 13 bytes on the other. The commands are those of SCSI.

    A device can have several disks in it (LUNs), like the slots of a card reader. Each of them is a UNIT here. The USB thread starts them one after
        the other, and gives those that work to ATADisks and SimpleFileSystem. From there on, the threads that read and write files use them.
        BULKDEVICE::Lock keeps the two apart. It comes after gStorageLock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "USB.h"
#include "UsbDisks.h"
#include "UsbHost.h"

#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/ATADisks.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BULK_PROTOCOL		0x50	//USBINTERFACE.uProtocol.
#define BULK_GET_LUNS		0xFE	//Requests.
#define BULK_RESET			0xFF
#define COMMAND_SIGNATURE	0x43425355u
#define ANSWER_SIGNATURE	0x53425355u
#define COMMAND_BYTES		31
#define ANSWER_BYTES		13

#define SCSI_TEST_READY		0x00
#define SCSI_SENSE			0x03	//Why the last command failed.
#define SCSI_INQUIRY		0x12
#define SCSI_START_STOP		0x1B
#define SCSI_CAPACITY		0x25
#define SCSI_READ			0x28
#define SCSI_WRITE			0x2A
#define SCSI_SYNC			0x35

#define SENSE_NOT_READY		2
#define SENSE_REFUSED		5		//It does not know the command.
#define SENSE_ATTENTION		6		//Something has changed.
#define SENSE_PROTECTED		7
#define REASON_CHANGED		0x28	//Another card is in the slot.
#define REASON_EMPTY		0x3A	//There is none.

#define BUFFER_PAGES		16
#define BUFFER_BYTES		(BUFFER_PAGES * USB_PAGE)
#define DISK_TIMEOUT		10000	//Milliseconds. A disk can have to start turning first.
#define TRIES				3
#define START_TIME			10000	//Milliseconds that a disk gets to become ready.
#define EMPTY_TIME			2000	//Between two looks at an empty slot.

//What a command can do.
#define RESULT_OK			0
#define RESULT_REFUSED		1		//See Sense().
#define RESULT_BROKEN		2		//The device does not do what it should.

//UNIT.uState.
#define UNIT_UNUSED			0
#define UNIT_STARTING		1
#define UNIT_READY			2
#define UNIT_EMPTY			3
#define UNIT_LOST			4		//The card was changed. It has to be taken out of the system, and starts again.
#define UNIT_FAILED			5
#define UNIT_KNOWN			6		//All is known about it, it only has to be given to the rest of the kernel.

typedef struct _tag_Bulk_Device {
	USBDEVICE *pDevice;
	byte uInterface;
	uint uUnits;
	USBPIPE In;
	USBPIPE Out;
	byte *pCommand;				//One page, also for the answer.
	byte *pBuffer;				//BUFFER_PAGES.
	uint uMaxPart;				//Of one transfer.
	uint uTag;
	MUTEX Lock;
} BULKDEVICE;

typedef struct _tag_Unit {
	BULKDEVICE *pBulk;
	byte uNumber;				//In the device.
	volatile uint uState;
	uint uSince;				//GetTickCount() when it got that.
	uint uCheckedAt;
	bool bRemovable;
	ATADISKINFO Info;
} UNIT;

typedef struct _tag_Command_Block {
	uint uSignature;
	uint uTag;
	uint uBytes;
	byte uFlags;
	byte uUnit;
	byte uCommandBytes;
	byte Command[16];
} __attribute__((packed)) COMMANDBLOCK;

typedef struct _tag_Answer_Block {
	uint uSignature;
	uint uTag;
	uint uLeft;					//That was not moved.
	byte uStatus;				//0 if it worked, 1 if not, 2 if the two do not understand each other.
} __attribute__((packed)) ANSWERBLOCK;

typedef char COMMANDBLOCK_SIZE_CHECK[sizeof(COMMANDBLOCK) == COMMAND_BYTES ? 1 : -1];
typedef char ANSWERBLOCK_SIZE_CHECK[sizeof(ANSWERBLOCK) == ANSWER_BYTES ? 1 : -1];

static UNIT gUnits[USB_DISKS];		//The number of a disk is its place in here.
static volatile bool gBroken;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Move(USBPIPE *pPipe, byte *pData, uint uBytes, uint *pMoved)
{
	USBTRANSFER Transfer;
	memset(&Transfer, 0, sizeof(Transfer));
	Transfer.pPipe = pPipe;
	Transfer.pData = pData;
	Transfer.uBytes = uBytes;
	const uint uStatus = UsbRun(&Transfer, DISK_TIMEOUT);
	*pMoved = (uStatus == USB_DONE) ? Transfer.uMoved : 0;
	return uStatus;
}

//The device and this driver start over with the next command.
static uint Recover(BULKDEVICE *pBulk)
{
	if(!pBulk->pDevice->bGone)
	{
		(void)UsbControl(pBulk->pDevice, USB_CLASS_INTERFACE, BULK_RESET, 0, pBulk->uInterface, NULL, 0);
		(void)UsbClearHalt(&pBulk->In);
		(void)UsbClearHalt(&pBulk->Out);
	}
	return RESULT_BROKEN;
}

//Reads the answer to a command. Returns RESULT_*.
static uint ReadAnswer(BULKDEVICE *pBulk, uint *pLeft)
{
	ANSWERBLOCK *pAnswer = (ANSWERBLOCK *)(pBulk->pCommand + 512);
	uint uMoved = 0;
	uint uStatus = Move(&pBulk->In, (byte *)pAnswer, ANSWER_BYTES, &uMoved);
	if(uStatus == USB_STALL)
	{
		(void)UsbClearHalt(&pBulk->In);
		uStatus = Move(&pBulk->In, (byte *)pAnswer, ANSWER_BYTES, &uMoved);
	}
	if(uStatus != USB_DONE || uMoved != ANSWER_BYTES || pAnswer->uSignature != ANSWER_SIGNATURE || pAnswer->uTag != pBulk->uTag || pAnswer->uStatus > 1)
	{
		return Recover(pBulk);
	}
	*pLeft = pAnswer->uLeft;
	return pAnswer->uStatus ? RESULT_REFUSED : RESULT_OK;
}

//Runs a command, with uBytes from or to pBuffer. With BULKDEVICE::Lock. Returns RESULT_*, and how much was moved in pMoved.
static uint Command(BULKDEVICE *pBulk, uint uUnit, const byte *pCommand, uint uCommandBytes, uint uBytes, bool bIn, uint *pMoved = NULL)
{
	if(pBulk->pDevice->bGone)
	{
		return RESULT_BROKEN;
	}
	COMMANDBLOCK *pBlock = (COMMANDBLOCK *)pBulk->pCommand;
	memset(pBlock, 0, sizeof(COMMANDBLOCK));
	pBlock->uSignature = COMMAND_SIGNATURE;
	pBlock->uTag = ++pBulk->uTag;
	pBlock->uBytes = uBytes;
	pBlock->uFlags = bIn ? USB_IN : 0;
	pBlock->uUnit = uUnit;
	pBlock->uCommandBytes = uCommandBytes;
	memcpy(pBlock->Command, pCommand, uCommandBytes);
	uint uMoved = 0;
	if(Move(&pBulk->Out, (byte *)pBlock, COMMAND_BYTES, &uMoved) != USB_DONE || uMoved != COMMAND_BYTES)
	{
		return Recover(pBulk);
	}

	USBPIPE *pPipe = bIn ? &pBulk->In : &pBulk->Out;
	uint uDone = 0;
	while(uDone < uBytes)
	{
		const uint uPart = (uBytes - uDone < pBulk->uMaxPart) ? uBytes - uDone : pBulk->uMaxPart;
		const uint uStatus = Move(pPipe, pBulk->pBuffer + uDone, uPart, &uMoved);
		if(uStatus == USB_STALL)
		{
			(void)UsbClearHalt(pPipe); //It has no more data. The answer says why.
			break;
		}
		if(uStatus != USB_DONE)
		{
			return Recover(pBulk);
		}
		uDone += uMoved;
		if(uMoved < uPart)
		{
			break;
		}
	}
	uint uLeft = 0;
	const uint uResult = ReadAnswer(pBulk, &uLeft);
	if(pMoved)
	{
		*pMoved = (uLeft < uBytes && uBytes - uLeft < uDone) ? uBytes - uLeft : uDone;
	}
	return uResult;
}

//Why the last command failed: SENSE_* in the lower byte, and REASON_* in the next one.
static uint Sense(BULKDEVICE *pBulk, uint uUnit)
{
	const byte Request[6] = { SCSI_SENSE, 0, 0, 0, 18, 0 };
	uint uMoved = 0;
	if(Command(pBulk, uUnit, Request, sizeof(Request), 18, true, &uMoved) != RESULT_OK || uMoved < 14)
	{
		return 0;
	}
	return (pBulk->pBuffer[2] & 15) | ((uint)pBulk->pBuffer[12] << 8);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

static void ReadSerial(USBDEVICE *pDevice, char *sOut, uint uSize)
{
	byte Text[128];
	sOut[0] = '\0';
	const int iMoved = pDevice->uSerialText ? UsbControl(pDevice, USB_IN, USB_GET_DESCRIPTOR, (USB_DESC_STRING << 8) | pDevice->uSerialText, 0x0409, Text, sizeof(Text)) : 0;
	uint uLength = 0;
	for(int iAt = 2; iAt + 1 < iMoved && iAt + 1 < Text[0] && uLength < uSize - 1; iAt += 2)
	{
		if(Text[iAt] > ' ' && Text[iAt] <= '~')
		{
			sOut[uLength++] = Text[iAt]; //16 bits for each character.
		}
	}
	sOut[uLength] = '\0';
}

static void SetState(UNIT *pUnit, uint uState)
{
	pUnit->uSince = GetTickCount();
	pUnit->uState = uState;
}

static void Fail(UNIT *pUnit, const char *sReason)
{
	Serial->Log("USB: disk %04x:%04x %s.", (uint)pUnit->pBulk->pDevice->uVendor, (uint)pUnit->pBulk->pDevice->uProduct, sReason);
	gBroken = true;
	SetState(pUnit, UNIT_FAILED);
}

//Gives the disk to the rest of the kernel.
static void Publish(UNIT *pUnit)
{
	MutexGuard Guard(&gStorageLock);
	const uint uDisk = pUnit - gUnits;
	SetState(pUnit, UNIT_READY);
	const ushort uChannel = ATA->AddOther(ATA_KIND_USB, uDisk, &pUnit->Info);
	if(!uChannel)
	{
		Fail(pUnit, "is one too many");
		return;
	}
	Serial->Log("USB: disk %s with %u sectors is channel %u.", pUnit->Info.sModel, pUnit->Info.uSectors, (uint)uChannel);
	if(SFS)
	{
		SFS->AttachDisk(uChannel, 0, pUnit->Info.uSectors);
	}
}

//Takes it out of the system.
static void Withdraw(UNIT *pUnit)
{
	MutexGuard Guard(&gStorageLock);
	const ushort uChannel = ATA->OtherChannel(ATA_KIND_USB, pUnit - gUnits);
	if(uChannel)
	{
		if(SFS)
		{
			SFS->DetachDisk(uChannel, 0);
		}
		ATA->RemoveOther(ATA_KIND_USB, pUnit - gUnits);
	}
}

//Is the disk ready, and how large is it? One step at a time, so that nobody has to wait for a disk that starts slowly.
static void StartUnit(UNIT *pUnit)
{
	BULKDEVICE *pBulk = pUnit->pBulk;
	MutexGuard Guard(&pBulk->Lock);
	pUnit->uCheckedAt = GetTickCount();
	const byte Ready[6] = { SCSI_TEST_READY, 0, 0, 0, 0, 0 };
	uint uResult = Command(pBulk, pUnit->uNumber, Ready, sizeof(Ready), 0, false);
	if(uResult != RESULT_OK)
	{
		const uint uSense = (uResult == RESULT_REFUSED) ? Sense(pBulk, pUnit->uNumber) : 0;
		if((uSense >> 8) == REASON_EMPTY)
		{
			SetState(pUnit, UNIT_EMPTY);
		}
		else if(pUnit->uState == UNIT_EMPTY && (uSense & 0xFF) == SENSE_ATTENTION)
		{
			SetState(pUnit, UNIT_STARTING); //There is a card now.
		}
		else if(GetTickCount() - pUnit->uSince > START_TIME)
		{
			Fail(pUnit, "does not become ready");
		}
		else if((uSense & 0xFF) == SENSE_NOT_READY)
		{
			const byte Start[6] = { SCSI_START_STOP, 0, 0, 0, 1, 0 };
			(void)Command(pBulk, pUnit->uNumber, Start, sizeof(Start), 0, false); //Some only start turning when they are told to.
		}
		return;
	}

	const byte Inquiry[6] = { SCSI_INQUIRY, 0, 0, 0, 36, 0 };
	uint uMoved = 0;
	if(Command(pBulk, pUnit->uNumber, Inquiry, sizeof(Inquiry), 36, true, &uMoved) != RESULT_OK || uMoved < 5)
	{
		Fail(pUnit, "does not say what it is");
		return;
	}
	byte *pAnswer = pBulk->pBuffer;
	memset(pAnswer + uMoved, 0, 36 - uMoved);
	if(pAnswer[0] & 0x1F)
	{
		Serial->Log("USB: device %04x:%04x is no disk but type %u.", (uint)pBulk->pDevice->uVendor, (uint)pBulk->pDevice->uProduct, (uint)(pAnswer[0] & 0x1F));
		SetState(pUnit, UNIT_FAILED); //Like a CD drive.
		return;
	}
	ATADISKINFO *pInfo = &pUnit->Info;
	memset(pInfo, 0, sizeof(ATADISKINFO));
	pUnit->bRemovable = (pAnswer[1] & 0x80) != 0;
	CopyText(pInfo->sModel, pAnswer + 8, 8);
	const uint uLength = strlen(pInfo->sModel);
	if(uLength)
	{
		pInfo->sModel[uLength] = ' ';
	}
	CopyText(pInfo->sModel + uLength + (uLength ? 1 : 0), pAnswer + 16, 16);
	CopyText(pInfo->sFirmwareRev, pAnswer + 32, 4);

	const byte Capacity[10] = { SCSI_CAPACITY, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	if(Command(pBulk, pUnit->uNumber, Capacity, sizeof(Capacity), 8, true, &uMoved) != RESULT_OK || uMoved < 8)
	{
		(void)Sense(pBulk, pUnit->uNumber);
		if(GetTickCount() - pUnit->uSince > START_TIME)
		{
			Fail(pUnit, "does not say how large it is");
		}
		return;
	}
	const uint uLast = BigEndian(pAnswer);
	if(BigEndian(pAnswer + 4) != SECTOR_SIZE)
	{
		Fail(pUnit, "has sectors of another size than 512 bytes");
		return;
	}
	pInfo->uSectors = (uLast == 0xFFFFFFFFu) ? uLast : uLast + 1; //Sectors have 32 bits: the first 2 TB.
	pInfo->uBytesPerSector = SECTOR_SIZE;
	pInfo->uCapacity = (ui64)pInfo->uSectors * SECTOR_SIZE;
	pInfo->bPresent = true;
	ReadSerial(pBulk->pDevice, pInfo->sSerialNumber, sizeof(pInfo->sSerialNumber));
	SetState(pUnit, UNIT_KNOWN);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FreeBulk(BULKDEVICE *pBulk)
{
	UsbClose(&pBulk->In);
	UsbClose(&pBulk->Out);
	UsbFreePages(pBulk->pCommand, 1);
	UsbFreePages(pBulk->pBuffer, BUFFER_PAGES);
	free(pBulk);
}

static void UsbDisks_Detach(void *pContext)
{
	BULKDEVICE *pBulk = (BULKDEVICE *)pContext;
	for(uint uUnit = 0; uUnit < USB_DISKS; uUnit++)
	{
		if(gUnits[uUnit].pBulk == pBulk)
		{
			Withdraw(&gUnits[uUnit]);
			memset(&gUnits[uUnit], 0, sizeof(UNIT));
			Serial->Log("USB: disk %u is gone.", uUnit);
		}
	}
	FreeBulk(pBulk);
}

bool UsbDisks_Attach(USBDEVICE *pDevice, const USBINTERFACE *pInterface)
{
	if(pInterface->uProtocol != BULK_PROTOCOL || !pInterface->BulkIn.uMaxPacket || !pInterface->BulkOut.uMaxPacket)
	{
		gBroken = true;
		return false;
	}
	BULKDEVICE *pBulk = (BULKDEVICE *)calloc(sizeof(BULKDEVICE), 1);
	if(!pBulk)
	{
		return false;
	}
	pBulk->pDevice = pDevice;
	pBulk->uInterface = pInterface->uNumber;
	pBulk->pCommand = UsbPages(1);
	pBulk->pBuffer = UsbPages(BUFFER_PAGES);
	const HOST *pHost = pDevice->pHost;
	const uint uMaxPacket = (pInterface->BulkIn.uMaxPacket < pInterface->BulkOut.uMaxPacket) ? pInterface->BulkIn.uMaxPacket : pInterface->BulkOut.uMaxPacket;
	pBulk->uMaxPart = pHost->uMaxBytes;
	if(pHost->uMaxPackets && pHost->uMaxPackets * uMaxPacket < pBulk->uMaxPart)
	{
		pBulk->uMaxPart = pHost->uMaxPackets * uMaxPacket;
	}
	if(!pBulk->pCommand || !pBulk->pBuffer || !UsbOpen(&pBulk->In, pDevice, &pInterface->BulkIn) || !UsbOpen(&pBulk->Out, pDevice, &pInterface->BulkOut)
		|| !UsbAddFunction(pDevice, UsbDisks_Detach, pBulk))
	{
		gBroken = true;
		FreeBulk(pBulk);
		return false;
	}
	byte uLast = 0;
	(void)UsbControl(pDevice, USB_IN | USB_CLASS_INTERFACE, BULK_GET_LUNS, 0, pBulk->uInterface, &uLast, 1); //Those with one may refuse this.
	pBulk->uUnits = (uLast & 15) + 1;
	uint uFound = 0;
	for(uint uUnit = 0; uUnit < USB_DISKS && uFound < pBulk->uUnits; uUnit++)
	{
		UNIT *pUnit = &gUnits[uUnit];
		if(pUnit->uState == UNIT_UNUSED)
		{
			pUnit->pBulk = pBulk;
			pUnit->uNumber = uFound++;
			SetState(pUnit, UNIT_STARTING);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool UsbDisks::Work(void)
{
	bool bMore = false;
	for(uint uUnit = 0; uUnit < USB_DISKS; uUnit++)
	{
		UNIT *pUnit = &gUnits[uUnit];
		if(pUnit->uState == UNIT_LOST)
		{
			Serial->Log("USB: another card is in the slot of disk %u.", uUnit);
			Withdraw(pUnit);
			SetState(pUnit, UNIT_STARTING);
		}
		if(pUnit->uState == UNIT_STARTING || (pUnit->uState == UNIT_EMPTY && GetTickCount() - pUnit->uCheckedAt > EMPTY_TIME))
		{
			StartUnit(pUnit);
			if(pUnit->uState == UNIT_KNOWN)
			{
				Publish(pUnit);
			}
			bMore = bMore || pUnit->uState == UNIT_STARTING;
		}
	}
	if(bMore)
	{
		Sleep(20);
	}
	return bMore;
}

uint UsbDisks::Count(void)
{
	uint uCount = 0;
	for(uint uUnit = 0; uUnit < USB_DISKS; uUnit++)
	{
		uCount += (gUnits[uUnit].uState == UNIT_READY) ? 1 : 0;
	}
	return uCount;
}

bool UsbDisks::IsBroken(void)
{
	return gBroken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//At most BUFFER_BYTES, through the buffer.
static bool MoveSectors(UNIT *pUnit, uint uSector, uint uCount, byte *pOut, const byte *pIn)
{
	BULKDEVICE *pBulk = pUnit->pBulk;
	const uint uBytes = uCount * SECTOR_SIZE;
	const byte Request[10] = { (byte)(pOut ? SCSI_READ : SCSI_WRITE), 0, (byte)(uSector >> 24), (byte)(uSector >> 16), (byte)(uSector >> 8), (byte)uSector,
		0, (byte)(uCount >> 8), (byte)uCount, 0 };
	MutexGuard Guard(&pBulk->Lock);
	for(uint uTry = 0; uTry < TRIES && !pBulk->pDevice->bGone; uTry++)
	{
		if(pIn)
		{
			memcpy(pBulk->pBuffer, pIn, uBytes);
		}
		else if(!pOut)
		{
			memset(pBulk->pBuffer, 0, uBytes);
		}
		uint uMoved = 0;
		const uint uResult = Command(pBulk, pUnit->uNumber, Request, sizeof(Request), uBytes, pOut != NULL, &uMoved);
		if(uResult == RESULT_OK && uMoved == uBytes)
		{
			if(pOut)
			{
				memcpy(pOut, pBulk->pBuffer, uBytes);
			}
			return true;
		}
		const uint uSense = (uResult == RESULT_REFUSED) ? Sense(pBulk, pUnit->uNumber) : 0;
		if((uSense >> 8) == REASON_EMPTY || (uSense >> 8) == REASON_CHANGED)
		{
			pUnit->uState = UNIT_LOST;
			USB::Wake();
			return false;
		}
		Serial->Log("USB: disk %s failed at sector %u (%u, 0x%x).", pUnit->Info.sModel, uSector, uResult, uSense);
		if((uSense & 0xFF) == SENSE_PROTECTED)
		{
			return false;
		}
		if((uSense & 0xFF) == SENSE_NOT_READY)
		{
			Sleep(500);
		}
	}
	return false;
}

bool UsbDisks::Transfer(uint uDisk, uint uSector, uint uCount, byte *pOut, const byte *pIn)
{
	UNIT *pUnit = (uDisk < USB_DISKS) ? &gUnits[uDisk] : NULL;
	if(!pUnit || pUnit->uState != UNIT_READY || uSector >= pUnit->Info.uSectors || uCount > pUnit->Info.uSectors - uSector)
	{
		return false;
	}
	while(uCount > 0)
	{
		const uint uPart = (uCount < BUFFER_BYTES / SECTOR_SIZE) ? uCount : BUFFER_BYTES / SECTOR_SIZE;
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

bool UsbDisks::Finish(uint uDisk, bool bStop)
{
	UNIT *pUnit = (uDisk < USB_DISKS) ? &gUnits[uDisk] : NULL;
	if(!pUnit || pUnit->uState != UNIT_READY)
	{
		return false;
	}
	BULKDEVICE *pBulk = pUnit->pBulk;
	MutexGuard Guard(&pBulk->Lock);
	const byte Sync[10] = { SCSI_SYNC, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	const uint uResult = Command(pBulk, pUnit->uNumber, Sync, sizeof(Sync), 0, false);
	const bool bWritten = uResult == RESULT_OK || (uResult == RESULT_REFUSED && (Sense(pBulk, pUnit->uNumber) & 0xFF) == SENSE_REFUSED); //Most sticks have no cache.
	if(bStop && !pUnit->bRemovable)
	{
		const byte Stop[6] = { SCSI_START_STOP, 0, 0, 0, 0, 0 };
		(void)Command(pBulk, pUnit->uNumber, Stop, sizeof(Stop), 0, false);
	}
	return bWritten;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

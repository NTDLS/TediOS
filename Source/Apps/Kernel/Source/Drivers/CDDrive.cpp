////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CDDRIVE_CPP_
#define _CDDRIVE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CD and DVD drive driver (ATAPI). Finds the first drive on the two IDE controllers, and reads its sectors with
        programmed I/O. While the drive works, other threads run until it interrupts, see IDE.h.

    These drives use the same ports as hard disks, but get their commands in packets of 12 bytes. After a command fails,
        another one ("request sense") tells why. That is also how the drive reports that the disc was replaced.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "AHCI.h"
#include "ATADisks.h"
#include "CDDrive.h"
#include "IDE.h"
#include "Timer.H"

#include "../Core/Ports.h"
#include "../FileSystems/SimpleFileSystem.h"
#include "../HyperV/SyntheticDisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ATAPI_PACKET			0xA0	//Commands of the controller.
#define ATAPI_IDENTIFY			0xA1

#define PACKET_SIZE				12
#define PACKET_TEST_READY		0x00
#define PACKET_REQUEST_SENSE	0x03
#define PACKET_READ				0x28
#define PACKET_GET_EVENT		0x4A
#define EVENT_MEDIA				0x10	//For PACKET_GET_EVENT: what happened to the disc.
#define EVENT_SIZE				8

#define SENSE_SIZE				18
#define SENSE_NOT_READY			0x02
#define SENSE_CHANGED			0x06	//The disc was replaced, or the drive was reset.
#define SENSE_NO_DISC			0x3A	//Details of SENSE_NOT_READY.
#define SENSE_STARTING			0x04

#define CD_TIMEOUT			10000	//Milliseconds, a disc needs time to start spinning.
#define CD_MAX_TRIES			4
#define CD_READ_SECTORS			(AHCI_BUFFER_BYTES / CD_SECTOR_SIZE) //The most in one command.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CDDrive *CD = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDDrive::Initialize(BootStatusMsg bootStatusMsg)
{
	this->bPresent = false;
	this->bChanged = true;

	for(ushort uChannel = 0; uChannel < 2 && !this->bPresent; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < ATA_DISKS_PER_CHANNEL && !this->bPresent; uDisk++)
		{
			this->bPresent = !ATA->Disk(uChannel, uDisk) && this->Identify(uChannel, uDisk);
		}
	}

	for(uint uPort = 0; uPort < AHCI::PortCount() && !this->bPresent; uPort++)
	{
		if(AHCI::IsCDDrive(uPort))
		{
			this->bPresent = true;
			this->bSata = true;
			this->uPort = uPort;
		}
	}

	if(this->IsPresent())
	{
        char sText[96];
        snprintf(sText, sizeof(sText), "CD-ROM assigned to drive %c:.", CD_DISK_LETTER);
        bootStatusMsg(BMS_VERBOSE, sText);
	}
	else {
        bootStatusMsg(BMS_VERBOSE, "CD-ROM not present.");
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A machine of Hyper-V can get a drive while it runs. Not if a hard disk already has its letter.
bool CDDrive::IsPresent(void)
{
	const char sLetter[] = { CD_DISK_LETTER, ':', '\0' };
	if(!this->bPresent && SyntheticDisks::HasCDDrive() && !(SFS && SFS->GetDisk(sLetter)))
	{
		this->bSynthetic = true;
		this->bPresent = true;
	}
	return this->bPresent;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDDrive::HasChanged(void)
{
	return this->bChanged;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CDDrive::ClearChanged(void)
{
	this->bChanged = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waits until the drive is no longer busy, and at least one of the bits in uMask is set (0 = any status).
bool CDDrive::Wait(uchar uMask)
{
	for(int iRead = 0; iRead < 4; iRead++)
	{
		inportb(this->uBase + PORT_ATA_STATUS); //The status is not valid until 400 nanoseconds after a command.
	}
	return IDE::Wait(this->uBase, uMask, CD_TIMEOUT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDDrive::Select(void)
{
	if(!this->Wait(0))
	{
		return false;
	}
	outportb(this->uBase + PORT_ATA_DRIVE, this->uDevice);
	return this->Wait(0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDDrive::Identify(ushort uChannel, ushort uDisk)
{
	this->uBase = uChannel ? PORT_ATA_SECBASE : PORT_ATA_PRIBASE;
	this->uDevice = uDisk ? 0xB0 : 0xA0;

	//Without a controller or drive, the status is 0xFF or 0. A drive can be 0 until its first command, so also try that.
	outportb(this->uBase + PORT_ATA_DRIVE, this->uDevice);
	Sleep(1);
	if(inportb(this->uBase + PORT_ATA_STATUS) == 0xFF || !this->Select())
	{
		return false;
	}

	outportb(this->uBase + PORT_ATA_COMMAND, ATAPI_IDENTIFY);
	Sleep(1);
	if(inportb(this->uBase + PORT_ATA_STATUS) == 0 || !this->Wait(ATA_STATUS_DRQ | ATA_STATUS_ERROR)
		|| !(inportb(this->uBase + PORT_ATA_STATUS) & ATA_STATUS_DRQ))
	{
		return false;
	}

	ushort uType = 0;
	for(uint uWord = 0; uWord < 256; uWord++)
	{
		const ushort uValue = inportw(this->uBase + PORT_ATA_DATA);
		if(uWord == 0)
		{
			uType = uValue;
		}
	}

	//It uses packets (2), is a CD or DVD drive (5), and the packets have 12 bytes (0).
	return (uType >> 14) == 2 && ((uType >> 8) & 0x1F) == 5 && (uType & 3) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sends one command, and reads exactly uBytes of its result.
bool CDDrive::SendPacket(const byte *pPacket, void *pOut, uint uBytes)
{
	if(this->bSata)
	{
		return AHCI::Packet(this->uPort, pPacket, pOut, uBytes);
	}
	if(this->bSynthetic)
	{
		return SyntheticDisks::Packet(pPacket, pOut, uBytes);
	}
	if(!this->Select())
	{
		return false;
	}

	outportb(this->uBase + PORT_ATA_ERROR, 0);	//No DMA.
	outportb(this->uBase + PORT_ATA_CYL_LO, CD_SECTOR_SIZE & 0xFF); //The most bytes to transfer at once.
	outportb(this->uBase + PORT_ATA_CYL_HI, CD_SECTOR_SIZE >> 8);
	outportb(this->uBase + PORT_ATA_COMMAND, ATAPI_PACKET);

	if(!this->Wait(ATA_STATUS_DRQ | ATA_STATUS_ERROR)
		|| (inportb(this->uBase + PORT_ATA_STATUS) & ATA_STATUS_ERROR))
	{
		return false;
	}
	for(uint uByte = 0; uByte < PACKET_SIZE; uByte += 2)
	{
		const ushort uValue = pPacket[uByte] | (pPacket[uByte + 1] << 8);
		outportw(this->uBase + PORT_ATA_DATA, uValue);
	}

	//The drive decides how much it sends at once. It is done when it no longer requests a transfer.
	byte *pBytes = (byte *)pOut;
	uint uDone = 0;

	while(true)
	{
		if(!this->Wait(0))
		{
			return false;
		}

		const uchar uStatus = inportb(this->uBase + PORT_ATA_STATUS);
		if(uStatus & ATA_STATUS_ERROR)
		{
			return false;
		}
		if(!(uStatus & ATA_STATUS_DRQ))
		{
			return uDone == uBytes;
		}

		const uint uPart = inportb(this->uBase + PORT_ATA_CYL_LO) | (inportb(this->uBase + PORT_ATA_CYL_HI) << 8);
		if(uPart > 0 && !(uPart & 1) && uDone + uPart <= uBytes)
		{
			//The usual case: all of it fits, so read it with one instruction.
			inportsw(this->uBase + PORT_ATA_DATA, pBytes + uDone, uPart / 2);
			uDone += uPart;
			continue;
		}
		for(uint uByte = 0; uByte < uPart; uByte += 2)
		{
			const ushort uValue = inportw(this->uBase + PORT_ATA_DATA);
			if(uDone + 2 <= uBytes)
			{
				pBytes[uDone++] = uValue & 0xFF;
				pBytes[uDone++] = uValue >> 8;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Did something happen to the disc? When the disc of a virtual machine is replaced, Hyper-V takes the old one out, and only puts the new one in after
//	the system has asked for this.
bool CDDrive::TakeEvent(void)
{
	byte Packet[PACKET_SIZE];
	byte Event[EVENT_SIZE];
	memset(Packet, 0, sizeof(Packet));
	memset(Event, 0, sizeof(Event));
	Packet[0] = PACKET_GET_EVENT;
	Packet[1] = 1; //Answers at once, also if nothing happened.
	Packet[4] = EVENT_MEDIA;
	Packet[8] = EVENT_SIZE;
	return this->SendPacket(Packet, Event, EVENT_SIZE) && (Event[4] & 0x0F);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sends a command, and repeats it if the drive was not ready for it yet.
CDSTATUS CDDrive::Execute(const byte *pPacket, void *pOut, uint uBytes)
{
	if(!this->IsPresent())
	{
		return CD_FAILED;
	}

	const uint uStartTicks = GetTickCount();
	uint uTry = 0;
	uint uEvents = 0;

	while(uTry < CD_MAX_TRIES)
	{
		if(this->SendPacket(pPacket, pOut, uBytes))
		{
			return CD_READY;
		}

		byte Sense[SENSE_SIZE];
		byte Packet[PACKET_SIZE];
		memset(Packet, 0, sizeof(Packet));
		Packet[0] = PACKET_REQUEST_SENSE;
		Packet[4] = SENSE_SIZE;
		if(!this->SendPacket(Packet, Sense, SENSE_SIZE))
		{
			return CD_FAILED;
		}

		const byte uReason = Sense[2] & 0x0F;
		const byte uDetails = Sense[12];

		if(uReason == SENSE_CHANGED)
		{
			this->bChanged = true;
		}
		else if(uReason == SENSE_NOT_READY && uDetails == SENSE_STARTING)
		{
			if(GetTickCount() - uStartTicks > CD_TIMEOUT)
			{
				return CD_NO_DISC;
			}
			Sleep(100);
			continue;
		}
		else if(uReason == SENSE_NOT_READY && uDetails == SENSE_NO_DISC)
		{
			this->bChanged = true;
			if(this->bSynthetic && uEvents++ < CD_MAX_TRIES && this->TakeEvent())
			{
				Sleep(100);
				continue;
			}
			return CD_NO_DISC;
		}
		uTry++;
	}

	return CD_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CDSTATUS CDDrive::Check(void)
{
	byte Packet[PACKET_SIZE];
	memset(Packet, 0, sizeof(Packet));
	Packet[0] = PACKET_TEST_READY;
	return this->Execute(Packet, NULL, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CDSTATUS CDDrive::Read(uint uSector, uint uCount, void *pOut)
{
	byte *pBytes = (byte *)pOut;
	while(uCount > 0)
	{
		const uint uPart = (uCount < CD_READ_SECTORS) ? uCount : CD_READ_SECTORS;
		byte Packet[PACKET_SIZE];
		memset(Packet, 0, sizeof(Packet));
		Packet[0] = PACKET_READ;
		Packet[2] = uSector >> 24;
		Packet[3] = uSector >> 16;
		Packet[4] = uSector >> 8;
		Packet[5] = uSector;
		Packet[7] = uPart >> 8;
		Packet[8] = uPart;
		const CDSTATUS Status = this->Execute(Packet, pBytes, uPart * CD_SECTOR_SIZE);
		if(Status != CD_READY)
		{
			return Status;
		}
		pBytes += uPart * CD_SECTOR_SIZE;
		uSector += uPart;
		uCount -= uPart;
	}
	return CD_READY;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

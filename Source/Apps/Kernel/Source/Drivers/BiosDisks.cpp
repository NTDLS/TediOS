////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BIOSDISKS_CPP_
#define _BIOSDISKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Disks through the BIOS, see BiosDisks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "BiosDisks.h"
#include "AHCI.h"
#include "NVMe.h"
#include "ATADisks.h"
#include "SerialPort.h"
#include "../Core/BIOS.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../FileSystems/FileManager.h"
#include "../USB/USB.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BiosDisks *BIOSDisks = NULL;

//Memory below 1 MB that the BIOS can reach, see BIOS.cpp for the rest. DS is 0 during the call.
#define PACKET_ADDRESS		0x7900u	//DISKPACKET.
#define PARAMS_ADDRESS		0x7A00u	//DRIVEPARAMS.
#define BUFFER_ADDRESS		0x10000u	//The sectors, on their way to or from the disk. Does not cross 64 KB.
#define BUFFER_SECTORS		127			//The most that some BIOSes move in one call.

#define DISK_TRIES			3			//A USB stick can fail once while it wakes up.
#define COMPARE_BYTES		(COMPARE_SECTORS * BIOSDISK_SECTOR_SIZE)
#define COMPARE_SECTORS		2			//The superblock and the start of the boot loader, on an SFS disk.
#define PATH_SIGNATURE		0xBEDD		//EDD 3.0: the information about the interface is there.

//The cache. A call of the BIOS is slow, and the file system reads the same directories and the same part of its map often.
#define LINE_SECTORS		16			//What is read at once, also when only a part is needed.
#define LINE_BYTES			(LINE_SECTORS * BIOSDISK_SECTOR_SIZE)
#define CACHE_LINES			64			//512 KB, only with a disk that is used through the BIOS.
#define NO_LINE				0xFFFFFFFFu

#pragma pack(push, 1)
typedef struct _tag_Disk_Packet { //For functions 0x42 and 0x43.
	byte uSize;				//16.
	byte uReserved;
	ushort uCount;			//Sectors. The BIOS changes it to what it moved.
	ushort uOffset;			//Of the buffer.
	ushort uSegment;
	uint uSectorLow;		//The first sector.
	uint uSectorHigh;
} DISKPACKET;

typedef struct _tag_Drive_Params { //For function 0x48.
	ushort uSize;			//Of this buffer, then what the BIOS filled in.
	ushort uFlags;
	uint uCylinders;
	uint uHeads;
	uint uSectorsPerTrack;
	uint uSectorsLow;		//All sectors.
	uint uSectorsHigh;
	ushort uBytesPerSector;
	uint uConfiguration;	//EDD 2.0.
	ushort uPathSignature;	//EDD 3.0 from here: PATH_SIGNATURE.
	byte uPathLength;
	byte uReserved1[3];
	char sHostBus[4];		//Like "PCI" or "ISA", with spaces.
	char sInterface[8];		//Like "USB", "ATA" or "SATA", with spaces.
	byte uInterfacePath[8];
	byte uDevicePath[8];
	byte uReserved2;
	byte uChecksum;
} DRIVEPARAMS;
#pragma pack(pop)

//Fails to compile if the size is wrong.
typedef char DISKPACKET_SIZE_CHECK[sizeof(DISKPACKET) == 16 ? 1 : -1];
typedef char DRIVEPARAMS_SIZE_CHECK[sizeof(DRIVEPARAMS) == 0x42 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BiosDisks::Initialize(BootStatusMsg bootStatusMsg)
{
	this->uCount = 0;

	//IRQ 14 and 15 belong to the two IDE controllers. The BIOS can wait for them, but only gets them when ATADisks does
	//	not use that controller.
	this->uIrqs = 0;
	SYSCHANNELINFO Channel;
	if(!ATA->GetChannelInfo(0, &Channel) || !Channel.bPresent)
	{
		this->uIrqs |= (1 << 14);
	}
	if(!ATA->GetChannelInfo(1, &Channel) || !Channel.bPresent)
	{
		this->uIrqs |= (1 << 15);
	}

	//Function 8 of the first hard disk gives the number of hard disks.
	BIOSREGS Regs;
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = 0x0800;
	Regs.edx = BIOSDISK_FIRST_DRIVE;
	CallBIOSWithTimer(BIOS_INT_DISK, &Regs, this->uIrqs);
	uint uDrives = (Regs.uFlags & BIOS_FLAG_CARRY) ? 0 : (Regs.edx & 0xFF);
	if(uDrives > BIOSDISK_MAX_DISKS)
	{
		uDrives = BIOSDISK_MAX_DISKS;
	}

	if(!uDrives)
	{
		return true;
	}
	if(!(this->pFirst = (byte *)malloc(BIOSDISK_MAX_DISKS * COMPARE_BYTES)))
	{
		bootStatusMsg(BMS_FAIL, "Not enough memory for the disks of the BIOS.");
		return true;
	}
	for(uint uDrive = 0; uDrive < uDrives; uDrive++)
	{
		//A disk that can not be read is no use.
		BIOSDISKINFO *pDisk = &this->Disks[this->uCount];
		if(this->Probe((byte)(BIOSDISK_FIRST_DRIVE + uDrive), pDisk) && this->Transfer(pDisk->uDrive, 0, COMPARE_SECTORS, false))
		{
			memcpy(this->pFirst + this->uCount * COMPARE_BYTES, PhysicalToPointer(BUFFER_ADDRESS), COMPARE_BYTES);
			this->uCount++;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Can the BIOS still use the disk? Not if AHCI, NVMe or USB has its controller. If the BIOS does not say where the disk is, it is on one of the others, unless
//	there is one that they could not start.
bool BiosDisks::IsReachable(const BIOSDISKINFO *pDisk)
{
	if(pDisk->bHasPath)
	{
		return !AHCI::HasController(pDisk->uBus, pDisk->uDevice, pDisk->uFunction) && !NVMe::HasController(pDisk->uBus, pDisk->uDevice, pDisk->uFunction)
			&& !USB::HasController(pDisk->uBus, pDisk->uDevice, pDisk->uFunction);
	}
	if(strcmp(pDisk->sInterface, "USB") == 0)
	{
		return USB::ControllerCount() == 0;
	}
	return !AHCI::HasBrokenPort() && !NVMe::IsBroken() && (pDisk->sInterface[0] || !USB::IsBroken());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint BiosDisks::CountUsb(void)
{
	MutexGuard Guard(&gStorageLock); //A USB disk can appear at any time.
	uint uDisks = 0;
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		const BIOSDISKINFO *pDisk = &this->Disks[uIndex];
		if(pDisk->bHasPath ? USB::HasController(pDisk->uBus, pDisk->uDevice, pDisk->uFunction)
			: pDisk->sInterface[0] ? strcmp(pDisk->sInterface, "USB") == 0 : !this->IsAtaDisk(pDisk, this->pFirst + uIndex * COMPARE_BYTES))
		{
			uDisks++;
		}
	}
	return uDisks;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BiosDisks::Choose(BootStatusMsg bootStatusMsg)
{
	MutexGuard Guard(&gStorageLock); //A USB disk can appear at any time.
	uint uKept = 0;
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		const BIOSDISKINFO *pDisk = &this->Disks[uIndex];
		if(!BIOSDISK_INSTEAD_OF_ATA)
		{
			if(this->IsAtaDisk(pDisk, this->pFirst + uIndex * COMPARE_BYTES))
			{
				continue;
			}
			if(!this->IsReachable(pDisk))
			{
				Serial->Log("BIOS disks: drive 0x%x is on a SATA, NVMe or USB controller, but the driver for that can not use it.", (uint)pDisk->uDrive);
				continue;
			}
		}
		if(uKept != uIndex)
		{
			this->Disks[uKept] = *pDisk;
		}
		uKept++;
	}
	this->uCount = uKept;
	if(this->pFirst)
	{
		free(this->pFirst);
		this->pFirst = NULL;
	}

	if(this->uCount)
	{
		//Without the memory, it works without the cache.
		this->pCache = (byte *)malloc(CACHE_LINES * LINE_BYTES);
		this->pLines = (BIOSDISKLINE *)malloc(CACHE_LINES * sizeof(BIOSDISKLINE));
		if(!this->pCache || !this->pLines)
		{
			//The free() of the kernel does not take NULL.
			if(this->pCache)
			{
				free(this->pCache);
			}
			if(this->pLines)
			{
				free(this->pLines);
			}
			this->pCache = NULL;
			this->pLines = NULL;
		}
		for(uint uLine = 0; this->pLines && uLine < CACHE_LINES; uLine++)
		{
			this->pLines[uLine].uLine = NO_LINE;
			this->pLines[uLine].uUsed = 0;
		}
	}

	if(this->uCount > 0)
	{
	    char sText[96];
	    snprintf(sText, sizeof(sText), "%u bios disk%s found.", this->uCount, this->uCount == 1 ? "" : "s");
		bootStatusMsg(BMS_VERBOSE, sText);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Fills in pOut if the BIOS can reach the disk with LBA, and it has sectors of 512 bytes.
bool BiosDisks::Probe(byte uDrive, BIOSDISKINFO *pOut)
{
	memset(pOut, 0, sizeof(BIOSDISKINFO));
	pOut->uDrive = uDrive;

	//Function 0x41: are the functions with a disk packet there?
	BIOSREGS Regs;
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = 0x4100;
	Regs.ebx = 0x55AA;
	Regs.edx = uDrive;
	CallBIOSWithTimer(BIOS_INT_DISK, &Regs, this->uIrqs);
	if((Regs.uFlags & BIOS_FLAG_CARRY) || (Regs.ebx & 0xFFFF) != 0xAA55 || !(Regs.ecx & 0x0001))
	{
		return false;
	}

	//Function 0x48: the size of the disk.
	DRIVEPARAMS *pParams = (DRIVEPARAMS *)PhysicalToPointer(PARAMS_ADDRESS);
	memset(pParams, 0, sizeof(DRIVEPARAMS));
	pParams->uSize = sizeof(DRIVEPARAMS);
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = 0x4800;
	Regs.edx = uDrive;
	Regs.esi = PARAMS_ADDRESS;
	CallBIOSWithTimer(BIOS_INT_DISK, &Regs, this->uIrqs);
	if((Regs.uFlags & BIOS_FLAG_CARRY) || pParams->uBytesPerSector != BIOSDISK_SECTOR_SIZE
		|| (pParams->uSectorsLow == 0 && pParams->uSectorsHigh == 0))
	{
		return false;
	}
	pOut->uSectors = pParams->uSectorsHigh ? 0xFFFFFFFFu : pParams->uSectorsLow;

	if(pParams->uSize >= sizeof(DRIVEPARAMS) && pParams->uPathSignature == PATH_SIGNATURE)
	{
		uint uLength = 0;
		while(uLength < sizeof(pParams->sInterface) && uLength < BIOSDISK_MAX_INTERFACE - 1
			&& pParams->sInterface[uLength] > ' ' && pParams->sInterface[uLength] <= '~')
		{
			pOut->sInterface[uLength] = pParams->sInterface[uLength];
			uLength++;
		}
		pOut->sInterface[uLength] = '\0';
		if(strncmp(pParams->sHostBus, "PCI", 3) == 0)
		{
			pOut->bHasPath = true;
			pOut->uBus = pParams->uInterfacePath[0];
			pOut->uDevice = pParams->uInterfacePath[1];
			pOut->uFunction = pParams->uInterfacePath[2];
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is it a disk that ATADisks has too? Then it has about as many sectors, and the same first sectors. Two empty disks
//	of the same size look the same: then the BIOS disk is left out, which is safe.
bool BiosDisks::IsAtaDisk(const BIOSDISKINFO *pDisk, const byte *pFirst)
{
	byte *pAta = (byte *)malloc(COMPARE_BYTES);
	if(!pAta)
	{
		return true;
	}

	bool bFound = false;
	for(ushort uChannel = 0; uChannel < ATA->ChannelCount() && !bFound; uChannel++)
	{
		for(ushort uAtaDisk = 0; uAtaDisk < ATA_DISKS_PER_CHANNEL && !bFound; uAtaDisk++)
		{
			const ATADISKINFO *pInfo = ATA->Disk(uChannel, uAtaDisk);
			if(!pInfo)
			{
				continue;
			}

			//The BIOS can count a little differently, like whole cylinders.
			const uint uDifference = (pInfo->uSectors > pDisk->uSectors)
				? pInfo->uSectors - pDisk->uSectors : pDisk->uSectors - pInfo->uSectors;
			bFound = uDifference <= pInfo->uSectors / 64
				&& ATA->ReadSectors(uChannel, (uchar)uAtaDisk, 0, COMPARE_SECTORS, pAta)
				&& memcmp((void *)pFirst, pAta, COMPARE_BYTES) == 0;
		}
	}

	free(pAta);
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moves up to BUFFER_SECTORS sectors between the disk and BUFFER_ADDRESS.
bool BiosDisks::Transfer(byte uDrive, uint uSector, uint uCount, bool bWrite)
{
	for(uint uTry = 0; uTry < DISK_TRIES; uTry++)
	{
		DISKPACKET *pPacket = (DISKPACKET *)PhysicalToPointer(PACKET_ADDRESS);
		memset(pPacket, 0, sizeof(DISKPACKET));
		pPacket->uSize = sizeof(DISKPACKET);
		pPacket->uCount = (ushort)uCount;
		pPacket->uOffset = 0;
		pPacket->uSegment = BIOS_SEGMENT(BUFFER_ADDRESS);
		pPacket->uSectorLow = uSector;

		BIOSREGS Regs;
		memset(&Regs, 0, sizeof(Regs));
		Regs.eax = bWrite ? 0x4300 : 0x4200; //AL 0: a write is not verified.
		Regs.edx = uDrive;
		Regs.esi = PACKET_ADDRESS;
		CallBIOSWithTimer(BIOS_INT_DISK, &Regs, this->uIrqs);
		if(!(Regs.uFlags & BIOS_FLAG_CARRY))
		{
			return true;
		}

		//Function 0: reset the disk, then try again.
		memset(&Regs, 0, sizeof(Regs));
		Regs.edx = uDrive;
		CallBIOSWithTimer(BIOS_INT_DISK, &Regs, this->uIrqs);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads a part of one line of the cache. If it is not there, the whole line is read first, in place of the one that was not
//	used for the longest time.
bool BiosDisks::ReadCached(uint uIndex, uint uSector, uint uCount, byte *pOut)
{
	const uint uLine = uSector / LINE_SECTORS;
	uint uSlot = 0;
	for(uint uTry = 0; uTry < CACHE_LINES; uTry++)
	{
		if(this->pLines[uTry].uLine == uLine && this->pLines[uTry].uIndex == uIndex)
		{
			uSlot = uTry;
			break;
		}
		if(this->pLines[uTry].uUsed < this->pLines[uSlot].uUsed)
		{
			uSlot = uTry;
		}
	}
	BIOSDISKLINE *pLine = &this->pLines[uSlot];
	byte *pData = this->pCache + uSlot * LINE_BYTES;

	if(pLine->uLine != uLine || pLine->uIndex != uIndex)
	{
		pLine->uLine = NO_LINE;
		if(!this->Transfer(this->Disks[uIndex].uDrive, uLine * LINE_SECTORS, LINE_SECTORS, false))
		{
			return false;
		}
		memcpy(pData, PhysicalToPointer(BUFFER_ADDRESS), LINE_BYTES);
		pLine->uLine = uLine;
		pLine->uIndex = uIndex;
	}
	pLine->uUsed = ++this->uReads;
	memcpy(pOut, pData + (uSector % LINE_SECTORS) * BIOSDISK_SECTOR_SIZE, uCount * BIOSDISK_SECTOR_SIZE);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//After a write, or a try that failed: the sectors in the cache get what is in the buffer, or are forgotten.
void BiosDisks::UpdateCache(uint uIndex, uint uSector, uint uCount, bool bWritten)
{
	for(uint uSlot = 0; this->pCache && uSlot < CACHE_LINES; uSlot++)
	{
		BIOSDISKLINE *pLine = &this->pLines[uSlot];
		const uint uFirst = pLine->uLine * LINE_SECTORS;
		if(pLine->uLine == NO_LINE || pLine->uIndex != uIndex || uFirst + LINE_SECTORS <= uSector || uFirst >= uSector + uCount)
		{
			continue;
		}
		if(!bWritten)
		{
			pLine->uLine = NO_LINE;
			continue;
		}
		const uint uFrom = (uFirst > uSector) ? uFirst : uSector;
		const uint uTo = (uFirst + LINE_SECTORS < uSector + uCount) ? uFirst + LINE_SECTORS : uSector + uCount;
		memcpy(this->pCache + uSlot * LINE_BYTES + (uFrom - uFirst) * BIOSDISK_SECTOR_SIZE,
			(const byte *)PhysicalToPointer(BUFFER_ADDRESS) + (uFrom - uSector) * BIOSDISK_SECTOR_SIZE, (uTo - uFrom) * BIOSDISK_SECTOR_SIZE);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads to pOut, writes pIn, or writes zeros, in parts that fit in the buffer.
bool BiosDisks::Access(uint uIndex, uint uStartSector, uint uCount, byte *pOut, const byte *pIn, bool bZero)
{
	const BIOSDISKINFO *pDisk = this->Disk(uIndex);
	if(!pDisk || uCount == 0 || uStartSector >= pDisk->uSectors || uCount > pDisk->uSectors - uStartSector)
	{
		return false;
	}

	if(bZero)
	{
		memset(PhysicalToPointer(BUFFER_ADDRESS), 0, BUFFER_SECTORS * BIOSDISK_SECTOR_SIZE);
	}

	const bool bWrite = !pOut;
	while(uCount > 0)
	{
		uint uPart = (uCount < BUFFER_SECTORS) ? uCount : BUFFER_SECTORS;

		//A small read goes through the cache, up to the end of a line. Not the last sectors, when they are not a whole line.
		if(pOut && this->pCache && uCount < LINE_SECTORS
			&& uStartSector / LINE_SECTORS < pDisk->uSectors / LINE_SECTORS)
		{
			const uint uLeft = LINE_SECTORS - uStartSector % LINE_SECTORS;
			uPart = (uCount < uLeft) ? uCount : uLeft;
			if(!this->ReadCached(uIndex, uStartSector, uPart, pOut))
			{
				return false;
			}
			pOut += uPart * BIOSDISK_SECTOR_SIZE;
			uStartSector += uPart;
			uCount -= uPart;
			continue;
		}
		const uint uBytes = uPart * BIOSDISK_SECTOR_SIZE;

		if(pIn)
		{
			memcpy(PhysicalToPointer(BUFFER_ADDRESS), pIn, uBytes);
			pIn += uBytes;
		}
		const bool bDone = this->Transfer(pDisk->uDrive, uStartSector, uPart, bWrite);
		if(bWrite)
		{
			this->UpdateCache(uIndex, uStartSector, uPart, bDone);
		}
		if(!bDone)
		{
			return false;
		}
		if(pOut)
		{
			memcpy(pOut, PhysicalToPointer(BUFFER_ADDRESS), uBytes);
			pOut += uBytes;
		}

		uStartSector += uPart;
		uCount -= uPart;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint BiosDisks::Count(void)
{
	return this->uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const BIOSDISKINFO *BiosDisks::Disk(uint uIndex)
{
	return (uIndex < this->uCount) ? &this->Disks[uIndex] : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BiosDisks::ReadSectors(uint uIndex, uint uStartSector, uint uCount, void *pOut)
{
	return this->Access(uIndex, uStartSector, uCount, (byte *)pOut, NULL, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BiosDisks::WriteSectors(uint uIndex, uint uStartSector, uint uCount, const void *pIn)
{
	return this->Access(uIndex, uStartSector, uCount, NULL, (const byte *)pIn, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BiosDisks::ZeroSectors(uint uIndex, uint uStartSector, uint uCount)
{
	return this->Access(uIndex, uStartSector, uCount, NULL, NULL, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

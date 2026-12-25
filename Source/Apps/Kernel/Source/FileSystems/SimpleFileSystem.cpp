////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Simple File System, the file system of TediOS. Formats disks, and handles their files and directories.
    See "Documentation/Kernel/SFS-Format.md" for the layout of the disk.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "DiskCache.h"
#include "FileManager.h"
#include "SimpleFileSystem.h"

#include "../Core/Efi.h"
#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"

#include "../Drivers/ATADisks.h"
#include "../Drivers/BiosDisks.h"
#include "../Drivers/CDDrive.h"
#include "../Drivers/Clock.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SimpleFileSystem *SFS = NULL;

#define MAP_ENTRIES_PER_SECTOR		(SECTOR_SIZE / sizeof(uint))
#define DIRECTORY_ENTRIES_PER_SECTOR	(SECTOR_SIZE / sizeof(INDEXENTRY))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void GetFileTime(SYSFILETIME *pOut)
{
	SystemDate Date;
	SystemTime Time;
	GetDate(&Date);
	GetTime(&Time);

	pOut->uYear = Date.Year;
	pOut->uMonth = Date.Month;
	pOut->uDay = Date.Date;
	pOut->uHour = Time.Hour;
	pOut->uMinute = Time.Minute;
	pOut->uSecond = Time.Second;
	pOut->uReserved = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void EntryToInfo(const INDEXENTRY *pEntry, SYSFILEINFO *pOut)
{
	memcpy(pOut->sName, pEntry->sName, FILE_MAX_NAME);
	pOut->sName[FILE_MAX_NAME - 1] = '\0';
	pOut->uAttributes = pEntry->uAttributes;
	pOut->uSize = (pEntry->uAttributes & FILEATTRIB_DIRECTORY) ? 0 : pEntry->uSize;
	pOut->Created = pEntry->Created;
	pOut->Modified = pEntry->Modified;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::Initialize(BootStatusMsg bootStatusMsg)
{
    char sDisk[16];
	char sText[96];

	this->uDiskCount = 0;
	this->cBootDisk = 0;
	this->pDirectoryDisk = NULL;
	this->pMove = NULL;
	memset(this->Cache, 0, sizeof(this->Cache));
	this->uCacheUses = 0;
	this->pNames = (SFSKNOWNNAME *)calloc(SFS_KNOWN_NAMES, sizeof(SFSKNOWNNAME));

	this->pData = (byte *) calloc(SFS_MAX_BLOCK_SIZE, 1);
	if(!this->pData)
	{
		bootStatusMsg(BMS_FAIL, "Not enough memory for the file system's data buffer.");
		return false;
	}

	this->pDirectory = (byte *) calloc(SFS_MAX_BLOCK_SIZE, 1);
	if(!this->pDirectory)
	{
		bootStatusMsg(BMS_FAIL, "Not enough memory for the file system's directory buffer.");
		return false;
	}

	IOCache = (DiskCache *) calloc(sizeof(DiskCache), 1);
	if(!IOCache)
	{
		bootStatusMsg(BMS_FAIL, "Not enough memory for the disk cache.");
		return false;
	}

	IOCache->Initialize(DeviceWrite); //Off until the kernel has read System\IOCache.yaml.

	//The ATA disks first: they keep their letters when a USB stick is added. BiosDisks only has disks that ATADisks
	//	does not have.
	for(ushort uChannel = 0; !BIOSDISK_INSTEAD_OF_ATA && uChannel < ATA->ChannelCount(); uChannel++)
	{
		for(ushort uDisk = 0; uDisk < ATA_DISKS_PER_CHANNEL; uDisk++)
		{
			ATADISKINFO *pInfo = ATA->Disk(uChannel, uDisk);
			if(pInfo)
			{
			    char sCapacity[16];

				this->AddDisk(uChannel, uDisk, pInfo->uSectors, sDisk, sizeof(sDisk));
                FriendlySize(sCapacity, sizeof(sCapacity), pInfo->uCapacity, 1);
                snprintf(sText, sizeof(sText), "%s %s %s.", sDisk, sCapacity, pInfo->sModel);
                bootStatusMsg(BMS_VERBOSE, sText);
			}
		}
	}

	for(uint uDisk = 0; uDisk < BIOSDisks->Count(); uDisk++)
	{
	    const BIOSDISKINFO *bdi = BIOSDisks->Disk(uDisk);
		this->AddDisk(SFS_BIOS_CHANNEL, (ushort)uDisk, bdi->uSectors, sDisk, sizeof(sDisk));
        snprintf(sText, sizeof(sText), "%s %s (BIOS).", sDisk, bdi->sInterface);
        bootStatusMsg(BMS_VERBOSE, sText);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a disk and mounts it if it is formatted, then puts its letter in sOutDisk. Nothing if there are SFS_MAX_DISKS.
void SimpleFileSystem::AddDisk(ushort uChannel, ushort uDisk, uint uSectors, char *sOutDisk, uint uOutDiskSz)
{
	snprintf(sOutDisk, uOutDiskSz, "Unformatted:");
	SFSENUMDISK *pDisk = this->GetDisk(SFS_NO_CHANNEL, 0); //The place of one that was taken out.
	if(!pDisk && this->uDiskCount < SFS_MAX_DISKS)
	{
		pDisk = &this->Disks[this->uDiskCount];
	}
	uint *pMap = pDisk ? (uint *) calloc(SFS_MAX_BLOCK_SIZE, 1) : NULL;
	if(!pMap)
	{
		return;
	}
	memset(pDisk, 0, sizeof(SFSENUMDISK));
	pDisk->uChannel = uChannel;
	pDisk->uDisk = uDisk;
	pDisk->uSectors = uSectors;
	pDisk->pMap = pMap;
	pDisk->bRemovable = (uChannel != SFS_BIOS_CHANNEL) && ATA->Kind(uChannel) == ATA_KIND_USB;
	if(pDisk == &this->Disks[this->uDiskCount])
	{
		this->uDiskCount++;
	}

	if(this->MountDisk(pDisk))
	{
		snprintf(sOutDisk, uOutDiskSz, "%c:", pDisk->cIdentifier);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::AttachDisk(ushort uChannel, ushort uDisk, uint uSectors)
{
	char sDisk[16];
	const uint uError = this->uLastError; //Of the process that did something last.
	this->AddDisk(uChannel, uDisk, uSectors, sDisk, sizeof(sDisk));
	this->uLastError = uError;
	Serial->Log("SFS: channel %u, disk %u is %s", (uint)uChannel, (uint)uDisk, this->GetDisk(uChannel, uDisk) ? sDisk : "one too many.");
}

//The disk is gone already, or will be used by nobody.
void SimpleFileSystem::DetachDisk(ushort uChannel, ushort uDisk)
{
	SFSENUMDISK *pDisk = this->GetDisk(uChannel, uDisk);
	if(pDisk)
	{
		this->UnmountDisk(pDisk);
		free(pDisk->pMap);
		memset(pDisk, 0, sizeof(SFSENUMDISK));
		pDisk->uChannel = SFS_NO_CHANNEL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Remembers why something failed. Always returns false, so that it can be used as the result of a function.
bool SimpleFileSystem::Fail(uint uError)
{
	this->uLastError = uError;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SimpleFileSystem::LastError(void)
{
	return this->uLastError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Finds the disk or CD that TediOS started from. If the kernel can not read it, this copies the files that the boot loader has loaded to a
		read-only disk in memory. This makes the shell available without a driver for the boot drive. Each file keeps its directories:
		"apps/shell.bxe" becomes X:\apps\shell.bxe.
*/
bool SimpleFileSystem::CreateBootDisk(BootStatusMsg bootStatusMsg, const BOOTINFO *pBoot)
{
    char sText[96];

	this->cBootDisk = 0;
	if(!pBoot || pBoot->uFileCount < 1 || pBoot->uFileCount > BOOT_MAX_FILES)
	{
	    bootStatusMsg(BMS_FAIL, "The boot loader has not loaded any applications.");
		return false;
	}

	//A disk or CD that has the files of the loader makes the memory disk unnecessary.
	const bool bFromCD = pBoot->uBootDrive >= BOOT_DRIVE_FIRST_CD && pBoot->uBootDrive != BOOT_DRIVE_UNKNOWN;
	if(bFromCD ? this->FindBootCD(pBoot) : this->FindBootDisk(pBoot))
	{
        snprintf(sText, sizeof(sText), "Boot disk %c:.", this->cBootDisk);
        bootStatusMsg(BMS_VERBOSE, sText);
		return true;
	}

	uint uSectors = pBoot->uFileCount; //Directory entries, there are several in each sector.
	for(uint uFile = 0; uFile < pBoot->uFileCount; uFile++)
	{
		const BOOTFILE *pFile = &pBoot->Files[uFile];
		if(pFile->uAddress < ONEMEGABYTE || pFile->uSize > BASE_MEMORY_ADDRESS - pFile->uAddress)
		{
		    //The memory manager uses that memory.
            bootStatusMsg(BMS_FAIL, "The applications that the boot loader has loaded are too large.");
			return false;
		}
		uSectors += (pFile->uSize / SECTOR_SIZE) + 1;
	}
	uSectors += SFS_RESERVED_SECTORS + 1;
	uSectors += (uSectors / (MAP_ENTRIES_PER_SECTOR - 1)) + 1; //The block map has to include itself.
	uSectors += uSectors / 16; //Files use more space if the blocks are larger than a sector.

	SFSENUMDISK *pDisk = &this->Disks[this->uDiskCount];
	memset(pDisk, 0, sizeof(SFSENUMDISK));
	pDisk->uChannel = SFS_BOOT_CHANNEL;
	pDisk->uDisk = SFS_BOOT_CHANNEL;
	pDisk->uSectors = uSectors;
	pDisk->pMemory = (byte *) calloc(uSectors, SECTOR_SIZE);
	pDisk->pMap = (uint *) calloc(SFS_MAX_BLOCK_SIZE, 1);
	if(!pDisk->pMemory || !pDisk->pMap)
	{
        bootStatusMsg(BMS_FAIL, "Not enough memory for the boot disk.");
		return false;
	}
	this->uDiskCount++;

	uint uTotalSteps = 1;
	for(uint uStep = 0; uStep < uTotalSteps; uStep++)
	{
		if(!this->FormatStep(pDisk->uChannel, pDisk->uDisk, uStep, &uTotalSteps))
		{
		    bootStatusMsg(BMS_FAIL, "Boot disk format failed.");
			return false;
		}
	}

	for(uint uFile = 0; uFile < pBoot->uFileCount; uFile++)
	{
		//Each directory in the name, like "apps/shell.bxe", is made first.
		const BOOTFILE *pFile = &pBoot->Files[uFile];
		const char *sNamePtr = pFile->sName;
		char sPath[4 + BOOT_NAME_SIZE];
		uint uLength = 3;
		sPath[0] = BOOT_DISK_LETTER;
		sPath[1] = ':';
		sPath[2] = '\\';
		for(; sNamePtr < pFile->sName + BOOT_NAME_SIZE && *sNamePtr; sNamePtr++)
		{
			if(*sNamePtr == '/')
			{
				SYSFILEINFO Info;
				sPath[uLength] = '\0';
				if(!this->GetFileInfo(sPath, &Info) && !this->CreateDirectory(sPath))
				{
                    bootStatusMsg(BMS_FAIL, "Failed to create %s on the boot disk.");
					return false;
				}
				sPath[uLength++] = '\\';
			}
			else{
				sPath[uLength++] = *sNamePtr;
			}
		}
		sPath[uLength] = '\0';

		const uint uHandle = this->OpenFile(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
		const bool bResult = uHandle && this->WriteFile(uHandle, PhysicalToPointer(pFile->uAddress), pFile->uSize) == pFile->uSize;
		if(uHandle)
		{
			this->CloseFile(uHandle);
		}
		if(!bResult)
		{
		    snprintf(sText, sizeof(sText), "Failed to copy %s to the boot disk.", sPath);
			bootStatusMsg(BMS_VERBOSE, sText);
			return false;
		}
	}

	pDisk->bReadOnly = true;

	snprintf(sText, sizeof(sText), "Boot disk %c:.", BOOT_DISK_LETTER);
	bootStatusMsg(BMS_VERBOSE, sText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Does the disk have the files that the boot loader loaded, with the same paths and the same bytes? sDisk is like "C:".
*/
bool SimpleFileSystem::SameAsBootFiles(const char *sDisk, const BOOTINFO *pBoot)
{
	for(uint uFile = 0; uFile < pBoot->uFileCount; uFile++)
	{
		const BOOTFILE *pFile = &pBoot->Files[uFile];
		char sPath[4 + BOOT_NAME_SIZE];
		snprintf(sPath, sizeof(sPath), "%s\\%s", sDisk, pFile->sName);
		for(char *sChar = sPath; *sChar; sChar++)
		{
			*sChar = (*sChar == '/') ? '\\' : *sChar;
		}

		const uint uHandle = ::Files->OpenFile(sPath, FILE_READ); //The FileManager: also from a CD.
		if(!uHandle)
		{
			return false;
		}
		bool bSame = ::Files->GetFileSize(uHandle) == pFile->uSize;
		const byte *pMemory = (const byte *)PhysicalToPointer(pFile->uAddress);
		byte Buffer[512];
		for(uint uDone = 0; bSame && uDone < pFile->uSize; uDone += sizeof(Buffer))
		{
			const uint uBytes = (pFile->uSize - uDone < sizeof(Buffer)) ? pFile->uSize - uDone : sizeof(Buffer);
			bSame = ::Files->ReadFile(uHandle, Buffer, uBytes) == uBytes && memcmp(Buffer, (void *)(pMemory + uDone), uBytes) == 0;
		}
		::Files->CloseFile(uHandle);
		if(!bSame)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Is the disc in the CD drive the one that the boot loader started from? The PC can have a second drive, or one without a driver. Sets cBootDisk.
bool SimpleFileSystem::FindBootCD(const BOOTINFO *pBoot)
{
	const char sDisk[] = { CD_DISK_LETTER, ':', '\0' };
	if(!CD->IsPresent() || !this->SameAsBootFiles(sDisk, pBoot))
	{
		return false;
	}
	this->cBootDisk = CD_DISK_LETTER;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Finds the disk that the boot loader started from: one with all its files, byte for byte. The number that the BIOS gives the drive can
		not be turned into a letter for certain, because the BIOS and the IDE controllers can order the disks differently. If several
		disks have them, like a USB stick and a disk that TediOS was installed on from it, the one that is in the place of the BIOS number
		is taken, otherwise the first. With UEFI, the loader knows the number of the disk itself. Sets cBootDisk. False if there is none.
*/
bool SimpleFileSystem::FindBootDisk(const BOOTINFO *pBoot)
{
	const BOOTEFI *pEfi = Efi::Info();
	const uint uPreferred = pBoot->uBootDrive - BOOT_DRIVE_FIRST_DISK;
	char cFirst = 0;
	for(uint uIndex = 0; uIndex < this->uDiskCount; uIndex++)
	{
		const SFSENUMDISK *pDisk = &this->Disks[uIndex];
		char sDisk[4] = { (char)pDisk->cIdentifier, ':', '\0', '\0' };
		if(!pDisk->cIdentifier || pDisk->pMemory || !this->SameAsBootFiles(sDisk, pBoot))
		{
			continue;
		}
		if(pEfi ? (pEfi->uFlags & BOOTEFI_DISK) && pDisk->SB.uUID == pEfi->uDiskUid : uIndex == uPreferred)
		{
			this->cBootDisk = (char)pDisk->cIdentifier;
			return true;
		}
		cFirst = cFirst ? cFirst : (char)pDisk->cIdentifier;
	}
	this->cBootDisk = cFirst;
	return cFirst != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Writes a boot loader to the space that a disk reserves for it, so that the BIOS can start TediOS from the disk. It is
		"boot\diskboot.bin" on the CD (Images/Source/DiskBoot.asm and Loader.asm), whole sectors, the first one with the
		boot signature. Of the first sector only the code is used, the rest of the superblock stays.
*/
bool SimpleFileSystem::WriteBootCode(const char *sPath, const byte *pCode, uint uBytes)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk = this->GetDisk(sPath);
	if(!pDisk)
	{
		return this->Fail(SFSERROR_NO_DISK);
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}

	const uint uSectors = uBytes / SECTOR_SIZE;
	const SUPERBLOCK *pCodeSector = (const SUPERBLOCK *)pCode;
	if(uSectors < 1 || uBytes % SECTOR_SIZE || uSectors > pDisk->SB.uStartingBlock * pDisk->SB.uSectorsPerBlock
		|| pCodeSector->uBootSignature != SFS_BOOT_SIGNATURE)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	SUPERBLOCK SB;
	memcpy(&SB, &pDisk->SB, sizeof(SB));
	memcpy(SB.uBootCode, pCodeSector->uBootCode, sizeof(SB.uBootCode));
	SB.uBootSignature = SFS_BOOT_SIGNATURE;
	SB.uChecksum = SuperBlockChecksum(&SB);

	//The rest of the loader first: until the first sector is written, the BIOS does not start it.
	if((uSectors > 1 && !this->WriteSectors(pDisk, 1, uSectors - 1, pCode + SECTOR_SIZE))
		|| !this->WriteSectors(pDisk, 0, 1, &SB))
	{
		return this->Fail(SFSERROR_DISK_ERROR);
	}

	memcpy(&pDisk->SB, &SB, sizeof(SB));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Head, sector and cylinder, as the partition table still has them. Past 1023 cylinders, only the sector number counts.
static void SetOldAddress(byte *pOut, uint uSector)
{
	const uint uCylinder = uSector / (255 * 63);
	pOut[0] = (uCylinder > 1023) ? 254 : uSector / 63 % 255;
	pOut[1] = (uCylinder > 1023) ? 0xFF : (uSector % 63 + 1) | (uCylinder >> 8 << 6);
	pOut[2] = (uCylinder > 1023) ? 0xFF : uCylinder & 0xFF;
}

//An entry of the partition table, like WritePartition() in Tools/ImageBuilder/UsbImage.cs.
static void SetPartition(byte *pEntry, bool bActive, byte uType, uint uStart, uint uCount)
{
	pEntry[0] = bActive ? 0x80 : 0;
	SetOldAddress(pEntry + 1, uStart);
	pEntry[4] = uType;
	SetOldAddress(pEntry + 5, uStart + uCount - 1);
	memcpy(pEntry + 8, &uStart, sizeof(uStart));
	memcpy(pEntry + 12, &uCount, sizeof(uCount));
}

/*
	Writes the partition that UEFI starts TediOS from, in the room that formatting has left for it at the end of the disk. It is "boot\efiboot.bin" on
		the CD, whole sectors, see FatImage.cs of Tools/ImageBuilder. The partition table gets it, and the file system as the other partition: UEFI
		does not accept partitions that overlap. Without bytes, it only looks whether there is room.
*/
bool SimpleFileSystem::WriteEfiPartition(const char *sPath, const byte *pPartition, uint uBytes)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk = this->GetDisk(sPath);
	if(!pDisk)
	{
		return this->Fail(SFSERROR_NO_DISK);
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}
	const uint uStart = SfsSectors(pDisk->uSectors);
	if(uStart == pDisk->uSectors || (ui64)pDisk->SB.uTotalBlocks * pDisk->SB.uSectorsPerBlock > uStart)
	{
		return this->Fail(SFSERROR_DISK_FULL);
	}
	if(!uBytes)
	{
		return true;
	}
	if(uBytes % SECTOR_SIZE || uBytes > SFS_EFI_SECTORS * SECTOR_SIZE || pPartition[510] != 0x55 || pPartition[511] != 0xAA)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	SUPERBLOCK SB;
	memcpy(&SB, &pDisk->SB, sizeof(SB));
	memset(SB.uPartitionTable, 0, sizeof(SB.uPartitionTable));
	SetPartition(SB.uPartitionTable, true, 0xDA, 1, uStart - 1);
	SetPartition(SB.uPartitionTable + 16, false, 0xEF, uStart, SFS_EFI_SECTORS);
	SB.uBootSignature = SFS_BOOT_SIGNATURE; //There is no partition table without it.
	SB.uChecksum = SuperBlockChecksum(&SB);
	if(!this->WriteSectors(pDisk, uStart, uBytes / SECTOR_SIZE, pPartition) || !this->WriteSectors(pDisk, 0, 1, &SB))
	{
		return this->Fail(SFSERROR_DISK_ERROR);
	}
	memcpy(&pDisk->SB, &SB, sizeof(SB));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The disk itself, without the write cache. For the cache too, when it writes what it has.
bool SimpleFileSystem::DeviceWrite(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn)
{
	return (pDisk->uChannel == SFS_BIOS_CHANNEL)
		? BIOSDisks->WriteSectors(pDisk->uDisk, uSector, uCount, pIn)
		: ATA->WriteSectors(pDisk->uChannel, pDisk->uDisk, uSector, uCount, pIn);
}

//From the cache when it has all of it. Otherwise from the disk, with what the cache has that the disk may not have yet.
bool SimpleFileSystem::ReadSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount, void *pOut)
{
	if(pDisk->pMemory)
	{
		memcpy(pOut, pDisk->pMemory + (uSector * SECTOR_SIZE), uCount * SECTOR_SIZE);
		return true;
	}
	if(IOCache->ReadAll(pDisk, uSector, uCount, pOut))
	{
		return true;
	}
	const bool bRead = (pDisk->uChannel == SFS_BIOS_CHANNEL)
		? BIOSDisks->ReadSectors(pDisk->uDisk, uSector, uCount, pOut)
		: ATA->ReadSectors(pDisk->uChannel, pDisk->uDisk, uSector, uCount, pOut);
	if(bRead)
	{
		IOCache->ReadOver(pDisk, uSector, uCount, pOut);
		if(IOCache->IsCached(pDisk) && uCount * SECTOR_SIZE < IOCACHE_DIRECT_BYTES)
		{
			IOCache->Keep(pDisk, uSector, uCount, pOut);
		}
	}
	return bRead;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//To the cache, see DiskCache.h. Large writes, and disks that it does not cache, go to the disk at once.
bool SimpleFileSystem::WriteSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn)
{
	pDisk->uChanges++;
	if(pDisk->pMemory)
	{
		memcpy(pDisk->pMemory + (uSector * SECTOR_SIZE), pIn, uCount * SECTOR_SIZE);
		return true;
	}
	bool bWritten;
	if(IOCache->IsCached(pDisk) && uCount * SECTOR_SIZE < IOCACHE_DIRECT_BYTES)
	{
		bWritten = IOCache->Write(pDisk, uSector, uCount, pIn);
	}
	else{
		bWritten = DeviceWrite(pDisk, uSector, uCount, pIn);
		if(bWritten)
		{
			IOCache->Written(pDisk, uSector, uCount, pIn);
		}
	}
	this->UpdateCache(pDisk, uSector, uCount, bWritten ? pIn : NULL);
	return bWritten;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::ZeroSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount)
{
	pDisk->uChanges++;
	this->UpdateCache(pDisk, uSector, uCount, NULL);
	if(pDisk->pMemory)
	{
		memset(pDisk->pMemory + (uSector * SECTOR_SIZE), 0, uCount * SECTOR_SIZE);
		return true;
	}
	const bool bZeroed = (pDisk->uChannel == SFS_BIOS_CHANNEL)
		? BIOSDisks->ZeroSectors(pDisk->uDisk, uSector, uCount)
		: ATA->ZeroSectors(pDisk->uChannel, pDisk->uDisk, uSector, uCount);
	if(bZeroed)
	{
		IOCache->Written(pDisk, uSector, uCount, NULL);
	}
	return bZeroed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Everything that changes a disk must check this first.
bool SimpleFileSystem::IsWritable(SFSENUMDISK *pDisk)
{
	return !pDisk->bReadOnly || this->Fail(SFSERROR_READ_ONLY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Disks
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Calculates the layout of a newly formatted disk.
void SimpleFileSystem::BuildSuperBlock(uint uSectors, SUPERBLOCK *pSB)
{
	if(uSectors > SFS_MAX_SECTORS)
	{
		uSectors = SFS_MAX_SECTORS;
	}

	memset(pSB, 0, sizeof(SUPERBLOCK));
	pSB->uMagicNumber = SFS_MAGICNUMBER;
	pSB->uVersion = SFS_CURRENTVERSION;
	memcpy(pSB->sSignature, SFS_SIGNATURE, sizeof(pSB->sSignature));

	//Auto-Select a block size:
	const uint uMegabytes = uSectors / (1024u*1024u / SECTOR_SIZE);
	if(uMegabytes > 3072) {
		pSB->uBlockSize = 8192;
	}
	else if(uMegabytes > 100) {
		pSB->uBlockSize = 4096;
	}
	else if(uMegabytes > 10) {
		pSB->uBlockSize = 2048;
	}
	else if(uMegabytes > 1) {
		pSB->uBlockSize = 1024;
	}
	else {
		pSB->uBlockSize = 512;
	}

	const uint uEntriesPerBlock = pSB->uBlockSize / sizeof(uint);

	pSB->uSectorsPerBlock = pSB->uBlockSize / SECTOR_SIZE;
	pSB->uTotalBlocks = uSectors / pSB->uSectorsPerBlock;
	pSB->uStartingBlock = SFS_RESERVED_SECTORS / pSB->uSectorsPerBlock;
	pSB->uMapBlocks = (pSB->uTotalBlocks + uEntriesPerBlock - 1) / uEntriesPerBlock;
	pSB->uRootBlock = pSB->uStartingBlock + pSB->uMapBlocks;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Step 0 makes the disk invalid, then one step for each block of the map, and the last step writes the root directory
		and the superblock. Formatting that is interrupted therefore never leaves a disk that only looks valid.
*/
bool SimpleFileSystem::FormatStep(ushort uChannel, ushort uDisk, uint uStep, uint *uTotalSteps)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk = this->GetDisk(uChannel, uDisk);
	if(!pDisk)
	{
		return this->Fail(SFSERROR_NO_DISK);
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}

	SUPERBLOCK SB;
	this->BuildSuperBlock(pDisk->pMemory ? pDisk->uSectors : SfsSectors(pDisk->uSectors), &SB);

	*uTotalSteps = SB.uMapBlocks + 2;
	if(uStep >= *uTotalSteps || SB.uRootBlock >= SB.uTotalBlocks)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	if(uStep == 0)
	{
		this->UnmountDisk(pDisk);
		return this->ZeroSectors(pDisk, 0, 1) || this->Fail(SFSERROR_DISK_ERROR);
	}

	if(uStep <= SB.uMapBlocks)
	{
		const uint uEntriesPerBlock = SB.uBlockSize / sizeof(uint);
		uint *pMap = (uint *)this->pData;
		uint uBlock = (uStep - 1) * uEntriesPerBlock;

		for(uint uEntry = 0; uEntry < uEntriesPerBlock; uEntry++, uBlock++)
		{
			if(uBlock == SB.uRootBlock)
			{
				pMap[uEntry] = SFSMAP_END;
			}
			else if(uBlock < SB.uRootBlock || uBlock >= SB.uTotalBlocks)
			{
				pMap[uEntry] = SFSMAP_RESERVED; //The end of the last map block can be past the end of the disk.
			}
			else{
				pMap[uEntry] = SFSMAP_FREE;
			}
		}

		return this->WriteSectors(pDisk, (SB.uStartingBlock + uStep - 1) * SB.uSectorsPerBlock,
			SB.uSectorsPerBlock, pMap) || this->Fail(SFSERROR_DISK_ERROR);
	}

	SystemDate Date;
	SystemTime Time;
	GetDate(&Date);
	GetTime(&Time);
	SB.uUID = (((((Date.Year * 12 + Date.Month) * 31 + Date.Date) * 24 + Time.Hour) * 60 + Time.Minute) * 60 + Time.Second)
		^ (GetTickCount() << 16);
	SB.uChecksum = SuperBlockChecksum(&SB);

	if(!this->ZeroSectors(pDisk, SB.uRootBlock * SB.uSectorsPerBlock, SB.uSectorsPerBlock)
		|| !this->WriteSectors(pDisk, 0, 1, &SB))
	{
		return this->Fail(SFSERROR_DISK_ERROR);
	}

	this->UnmountDisk(pDisk);
	return this->MountDisk(pDisk);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reads the superblock and assigns a drive letter, if the disk is formatted.
bool SimpleFileSystem::MountDisk(SFSENUMDISK *pDisk)
{
	SUPERBLOCK *pSB = &pDisk->SB;

	this->ForgetDisk(pDisk);
	pDisk->uMapBlock = SFS_NO_BLOCK;
	pDisk->uNextFree = 0;
	pDisk->bFreeBlocksKnown = false;

	if(!this->ReadSectors(pDisk, 0, 1, pSB))
	{
		return this->Fail(SFSERROR_DISK_ERROR);
	}

	if(pSB->uMagicNumber != SFS_MAGICNUMBER || pSB->uVersion != SFS_CURRENTVERSION
		|| strncmp(pSB->sSignature, SFS_SIGNATURE, sizeof(pSB->sSignature)) != 0
		|| pSB->uChecksum != SuperBlockChecksum(pSB))
	{
		return this->Fail(SFSERROR_NO_DISK);
	}

	//The checksum is correct, but never trust these enough to use memory or sectors that do not exist.
	if(pSB->uBlockSize < SECTOR_SIZE || pSB->uBlockSize > SFS_MAX_BLOCK_SIZE
		|| (pSB->uBlockSize & (pSB->uBlockSize - 1)) != 0
		|| pSB->uSectorsPerBlock != pSB->uBlockSize / SECTOR_SIZE
		|| pSB->uTotalBlocks > pDisk->uSectors / pSB->uSectorsPerBlock
		|| pSB->uTotalBlocks > SFS_MAX_SECTORS / pSB->uSectorsPerBlock
		|| pSB->uStartingBlock < 1 || pSB->uStartingBlock >= pSB->uTotalBlocks
		|| pSB->uMapBlocks >= pSB->uTotalBlocks
		|| pSB->uMapBlocks * (pSB->uBlockSize / sizeof(uint)) < pSB->uTotalBlocks
		|| pSB->uRootBlock != pSB->uStartingBlock + pSB->uMapBlocks
		|| pSB->uRootBlock >= pSB->uTotalBlocks)
	{
		return this->Fail(SFSERROR_DAMAGED);
	}

	if(pDisk->pMemory)
	{
		pDisk->cIdentifier = BOOT_DISK_LETTER;
		return true;
	}

	//Use the first drive letter that is not taken.
	unsigned char cIdentifier = 'C';
	uint uIndex = 0;
	while(uIndex < this->uDiskCount)
	{
		if(this->Disks[uIndex].cIdentifier == cIdentifier || (cIdentifier == CD_DISK_LETTER && CD->IsPresent()))
		{
			cIdentifier++;
			uIndex = 0; //Compare with all disks again.
		}
		else{
			uIndex++;
		}
	}

	pDisk->cIdentifier = cIdentifier;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::UnmountDisk(SFSENUMDISK *pDisk)
{
	//What the write cache has goes to the disk first. If that fails, it is lost: the disk is gone, or about to be formatted.
	if(!IOCache->Flush(pDisk))
	{
		Serial->Log("SFS: what was written to %c: could not all be written to the disk", pDisk->cIdentifier ? pDisk->cIdentifier : '?');
	}
	IOCache->Forget(pDisk);
	for(uint uFile = 0; uFile < this->uFileCount; uFile++)
	{
		if(this->Files[uFile].pDisk == pDisk)
		{
			this->FreeHandle(&this->Files[uFile]);
		}
	}

	if(this->pDirectoryDisk == pDisk)
	{
		this->pDirectoryDisk = NULL;
	}

	this->ForgetDisk(pDisk);
	pDisk->cIdentifier = 0;
	pDisk->uMapBlock = SFS_NO_BLOCK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Before a disk is changed directly: what the write cache has of it goes to the disk first.
bool SimpleFileSystem::SyncDisk(ushort uChannel, ushort uDisk)
{
	SFSENUMDISK *pDisk = this->GetDisk(uChannel, uDisk);
	return !pDisk || IOCache->Flush(pDisk);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//SYS_SFS_SYNC: one disk, or all with NULL or "".
bool SimpleFileSystem::Sync(const char *sPath)
{
	this->uLastError = SFSERROR_NONE;
	SFSENUMDISK *pDisk = NULL;
	if(sPath && *sPath)
	{
		pDisk = this->GetDisk(sPath);
		if(!pDisk)
		{
			return this->Fail(SFSERROR_NO_DISK);
		}
	}
	return IOCache->Flush(pDisk) || this->Fail(SFSERROR_DISK_ERROR);
}

//SYS_FILE_SYNC: the whole disk of the file. Keeping track of what belongs to which file would cost more than it saves.
bool SimpleFileSystem::SyncFile(uint uHandle)
{
	this->uLastError = SFSERROR_NONE;
	FILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile)
	{
		return false;
	}
	return IOCache->Flush(pFile->pDisk) || this->Fail(SFSERROR_DISK_ERROR);
}

//SYS_SFS_SETCACHE.
bool SimpleFileSystem::SetCache(const SYSIOCACHESETTINGS *pSettings)
{
	this->uLastError = SFSERROR_NONE;
	if(!IOCache->Configure(pSettings))
	{
		SYSIOCACHEINFO Info;
		IOCache->GetInfo(&Info);
		return this->Fail(Info.uChanged ? SFSERROR_DISK_ERROR : SFSERROR_NO_MEMORY);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::DiskChanged(ushort uChannel, ushort uDisk)
{
	SFSENUMDISK *pDisk = this->GetDisk(uChannel, uDisk);
	if(pDisk && pDisk->cIdentifier)
	{
		this->UnmountDisk(pDisk);
		this->MountDisk(pDisk);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SFSENUMDISK *SimpleFileSystem::GetDisk(ushort uChannel, ushort uDisk)
{
	for(uint uIndex = 0; uIndex < this->uDiskCount; uIndex++)
	{
		if(this->Disks[uIndex].uChannel == uChannel && this->Disks[uIndex].uDisk == uDisk)
		{
			return &this->Disks[uIndex];
		}
	}

	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A path without a drive letter is on the disk with the lowest letter.
SFSENUMDISK *SimpleFileSystem::GetDisk(const char *sPath)
{
	const bool bHasLetter = (sPath[0] != '\0' && sPath[1] == ':');
	SFSENUMDISK *pResult = NULL;

	for(uint uIndex = 0; uIndex < this->uDiskCount; uIndex++)
	{
		SFSENUMDISK *pDisk = &this->Disks[uIndex];
		if(!pDisk->cIdentifier)
		{
			continue;
		}

		if(bHasLetter)
		{
			if(ToUpper(sPath[0]) == pDisk->cIdentifier)
			{
				return pDisk;
			}
		}
		else if(!pResult || pDisk->cIdentifier < pResult->cIdentifier)
		{
			pResult = pDisk;
		}
	}

	return pResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::GetFreeSpace(const char *sPath, ui64 *uBytes)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk = this->GetDisk(sPath);
	if(!pDisk)
	{
		return this->Fail(SFSERROR_NO_DISK);
	}

	if(!pDisk->bFreeBlocksKnown)
	{
		const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(uint);

		pDisk->uFreeBlocks = 0;
		for(uint uBlock = 0; uBlock < pDisk->SB.uTotalBlocks; uBlock++)
		{
			if(!this->LoadMap(pDisk, uBlock))
			{
				return false;
			}
			if(pDisk->pMap[uBlock % uEntriesPerBlock] == SFSMAP_FREE)
			{
				pDisk->uFreeBlocks++;
			}
		}
		pDisk->bFreeBlocksKnown = true;
	}

	*uBytes = (ui64)pDisk->uFreeBlocks * pDisk->SB.uBlockSize;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::ReadBlock(SFSENUMDISK *pDisk, uint uBlock, void *pOut)
{
	return this->ReadNeighbours(pDisk, uBlock, 1, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For directories and the block map: Desktop and others look at the same few files all the time, to see if they changed. What is written
//	goes to the disk at once, see UpdateCache(), so the cache never has anything that the disk does not have.
bool SimpleFileSystem::ReadCachedBlock(SFSENUMDISK *pDisk, uint uBlock, void *pOut)
{
	if(pDisk->pMemory)
	{
		return this->ReadBlock(pDisk, uBlock, pOut); //It is in memory already.
	}

	SFSCACHEDBLOCK *pOldest = &this->Cache[0];
	for(uint uIndex = 0; uIndex < SFS_CACHE_BLOCKS; uIndex++)
	{
		SFSCACHEDBLOCK *pCached = &this->Cache[uIndex];
		if(pCached->pDisk == pDisk && pCached->uBlock == uBlock)
		{
			pCached->uLastUsed = ++this->uCacheUses;
			memcpy(pOut, pCached->pData, pDisk->SB.uBlockSize);
			return true;
		}
		if(pOldest->pDisk && (!pCached->pDisk || pCached->uLastUsed < pOldest->uLastUsed))
		{
			pOldest = pCached;
		}
	}

	if(!this->ReadBlock(pDisk, uBlock, pOut))
	{
		return false;
	}
	if(!pOldest->pData)
	{
		pOldest->pData = (byte *)malloc(SFS_MAX_BLOCK_SIZE);
	}
	if(pOldest->pData) //Without memory it works too, only slower.
	{
		memcpy(pOldest->pData, pOut, pDisk->SB.uBlockSize);
		pOldest->pDisk = pDisk;
		pOldest->uBlock = uBlock;
		pOldest->uLastUsed = ++this->uCacheUses;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts what was written to the disk in the cached blocks with these sectors. With NULL for pIn they are forgotten, because nobody knows
//	what the disk has now.
void SimpleFileSystem::UpdateCache(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn)
{
	for(uint uIndex = 0; uIndex < SFS_CACHE_BLOCKS; uIndex++)
	{
		SFSCACHEDBLOCK *pCached = &this->Cache[uIndex];
		if(pCached->pDisk != pDisk)
		{
			continue;
		}
		const uint uStart = pCached->uBlock * pDisk->SB.uSectorsPerBlock;
		const uint uFirst = (uSector > uStart) ? uSector : uStart;
		const uint uEnd = (uSector + uCount < uStart + pDisk->SB.uSectorsPerBlock) ? uSector + uCount : uStart + pDisk->SB.uSectorsPerBlock;
		if(uFirst >= uEnd)
		{
			continue;
		}
		if(pIn)
		{
			memcpy(pCached->pData + (uFirst - uStart) * SECTOR_SIZE, (const byte *)pIn + (uFirst - uSector) * SECTOR_SIZE,
				(uEnd - uFirst) * SECTOR_SIZE);
		}
		else{
			pCached->pDisk = NULL;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::ForgetDisk(SFSENUMDISK *pDisk)
{
	this->ForgetNames(pDisk);
	for(uint uIndex = 0; uIndex < SFS_CACHE_BLOCKS; uIndex++)
	{
		if(this->Cache[uIndex].pDisk == pDisk)
		{
			this->Cache[uIndex].pDisk = NULL;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads blocks that are next to each other on the disk in one go. A command to the disk takes about as long for one block as for many.
bool SimpleFileSystem::ReadNeighbours(SFSENUMDISK *pDisk, uint uBlock, uint uCount, void *pOut)
{
	return this->ReadSectors(pDisk, uBlock * pDisk->SB.uSectorsPerBlock,
		uCount * pDisk->SB.uSectorsPerBlock, pOut) || this->Fail(SFSERROR_DISK_ERROR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::ReadBlocks(SFSENUMDISK *pDisk, uint uBlock, uint uCount, void *pOut)
{
	this->uLastError = SFSERROR_NONE;
	if(uBlock >= pDisk->SB.uTotalBlocks || uCount > pDisk->SB.uTotalBlocks - uBlock)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	return this->ReadNeighbours(pDisk, uBlock, uCount, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::WriteBlock(SFSENUMDISK *pDisk, uint uBlock, const void *pIn)
{
	return this->WriteNeighbours(pDisk, uBlock, 1, pIn);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The same as ReadNeighbours(), but writes.
bool SimpleFileSystem::WriteNeighbours(SFSENUMDISK *pDisk, uint uBlock, uint uCount, const void *pIn)
{
	return this->WriteSectors(pDisk, uBlock * pDisk->SB.uSectorsPerBlock,
		uCount * pDisk->SB.uSectorsPerBlock, pIn) || this->Fail(SFSERROR_DISK_ERROR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Block map
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Can this block be part of a file or directory?
bool SimpleFileSystem::IsFileBlock(SFSENUMDISK *pDisk, uint uBlock)
{
	return uBlock >= pDisk->SB.uRootBlock && uBlock < pDisk->SB.uTotalBlocks;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes sure that pDisk->pMap holds the part of the map that contains uBlock.
bool SimpleFileSystem::LoadMap(SFSENUMDISK *pDisk, uint uBlock)
{
	const uint uMapBlock = uBlock / (pDisk->SB.uBlockSize / sizeof(uint));

	if(pDisk->uMapBlock != uMapBlock)
	{
		pDisk->uMapBlock = SFS_NO_BLOCK;
		if(!this->ReadCachedBlock(pDisk, pDisk->SB.uStartingBlock + uMapBlock, pDisk->pMap))
		{
			return false;
		}
		pDisk->uMapBlock = uMapBlock;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::GetMap(SFSENUMDISK *pDisk, uint uBlock, uint *uValue)
{
	if(!this->IsFileBlock(pDisk, uBlock))
	{
		return this->Fail(SFSERROR_DAMAGED);
	}
	if(!this->LoadMap(pDisk, uBlock))
	{
		return false;
	}

	*uValue = pDisk->pMap[uBlock % (pDisk->SB.uBlockSize / sizeof(uint))];
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writes the one sector of the map that contains uBlock. It must be loaded.
bool SimpleFileSystem::WriteMapSector(SFSENUMDISK *pDisk, uint uBlock)
{
	const uint uSector = uBlock / MAP_ENTRIES_PER_SECTOR;

	if(!this->WriteSectors(pDisk, (pDisk->SB.uStartingBlock * pDisk->SB.uSectorsPerBlock) + uSector,
		1, ((byte *)pDisk->pMap) + ((uSector % pDisk->SB.uSectorsPerBlock) * SECTOR_SIZE)))
	{
		pDisk->uMapBlock = SFS_NO_BLOCK; //It no longer matches the disk.
		pDisk->bFreeBlocksKnown = false;
		return this->Fail(SFSERROR_DISK_ERROR);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::SetMap(SFSENUMDISK *pDisk, uint uBlock, uint uValue)
{
	uint uOldValue;
	if(!this->GetMap(pDisk, uBlock, &uOldValue))
	{
		return false;
	}

	pDisk->pMap[uBlock % (pDisk->SB.uBlockSize / sizeof(uint))] = uValue;

	if(uOldValue == SFSMAP_FREE && uValue != SFSMAP_FREE)
	{
		pDisk->uFreeBlocks--;
	}
	else if(uOldValue != SFSMAP_FREE && uValue == SFSMAP_FREE)
	{
		pDisk->uFreeBlocks++;
	}

	return this->WriteMapSector(pDisk, uBlock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//*uNextBlock is SFSMAP_END after the last block.
bool SimpleFileSystem::GetNextBlock(SFSENUMDISK *pDisk, uint uBlock, uint *uNextBlock)
{
	if(!this->GetMap(pDisk, uBlock, uNextBlock))
	{
		return false;
	}
	if(*uNextBlock != SFSMAP_END && !this->IsFileBlock(pDisk, *uNextBlock))
	{
		return this->Fail(SFSERROR_DAMAGED);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The block stays free until it is changed with SetMap().
bool SimpleFileSystem::FindFreeBlock(SFSENUMDISK *pDisk, uint *uBlock)
{
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(uint);
	const uint uCount = pDisk->SB.uTotalBlocks - pDisk->SB.uRootBlock;

	if(pDisk->bFreeBlocksKnown && pDisk->uFreeBlocks == 0)
	{
		return this->Fail(SFSERROR_DISK_FULL);
	}

	uint uSearch = pDisk->uNextFree;
	for(uint uSearched = 0; uSearched < uCount; uSearched++, uSearch++)
	{
		if(!this->IsFileBlock(pDisk, uSearch))
		{
			uSearch = pDisk->SB.uRootBlock; //Continue from the start.
		}
		if(!this->LoadMap(pDisk, uSearch))
		{
			return false;
		}
		if(pDisk->pMap[uSearch % uEntriesPerBlock] == SFSMAP_FREE)
		{
			pDisk->uNextFree = uSearch;
			*uBlock = uSearch;
			return true;
		}
	}

	return this->Fail(SFSERROR_DISK_FULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//How many blocks from a free one are free too: 1 to uMaxCount. Only those in the same block of the map, which FindFreeBlock() loaded.
uint SimpleFileSystem::CountFreeNeighbours(SFSENUMDISK *pDisk, uint uBlock, uint uMaxCount)
{
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(uint);
	uint uCount = 1;
	while(uCount < uMaxCount && (uBlock + uCount) % uEntriesPerBlock != 0 && this->IsFileBlock(pDisk, uBlock + uCount)
		&& pDisk->pMap[(uBlock + uCount) % uEntriesPerBlock] == SFSMAP_FREE)
	{
		uCount++;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Makes a chain of the free blocks that CountFreeNeighbours() found, and puts it after uPrevious, the last block of a file. 0 if the
		file has no blocks yet.

	The link from uPrevious is written last. If the system stops before that, the new blocks are lost, but the file is as it was.
*/
bool SimpleFileSystem::LinkNewBlocks(SFSENUMDISK *pDisk, uint uPrevious, uint uFirst, uint uCount)
{
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(uint);
	if(!this->LoadMap(pDisk, uFirst))
	{
		return false;
	}

	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		pDisk->pMap[(uFirst + uIndex) % uEntriesPerBlock] = (uIndex + 1 < uCount) ? uFirst + uIndex + 1 : SFSMAP_END;
	}
	pDisk->uFreeBlocks -= uCount;
	pDisk->uNextFree = uFirst + uCount;

	//The last sector first. The first one is the last, because the previous block is usually in it: then they are written together.
	const uint uFirstSector = uFirst / MAP_ENTRIES_PER_SECTOR;
	for(uint uSector = (uFirst + uCount - 1) / MAP_ENTRIES_PER_SECTOR; uSector > uFirstSector; uSector--)
	{
		if(!this->WriteMapSector(pDisk, uSector * MAP_ENTRIES_PER_SECTOR))
		{
			return false;
		}
	}
	const bool bTogether = (uPrevious != 0 && uPrevious / MAP_ENTRIES_PER_SECTOR == uFirstSector);
	if(bTogether)
	{
		pDisk->pMap[uPrevious % uEntriesPerBlock] = uFirst;
	}
	return this->WriteMapSector(pDisk, uFirst) && (bTogether || uPrevious == 0 || this->SetMap(pDisk, uPrevious, uFirst));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Frees all blocks of a file or directory. Neighboring blocks are usually in the same sector of the map, so each sector
		is changed in memory first and then written once.
*/
bool SimpleFileSystem::FreeChain(SFSENUMDISK *pDisk, uint uFirstBlock)
{
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(uint);
	uint uBlock = uFirstBlock;

	//The blocks can be used for something else from now on.
	this->pDirectoryDisk = NULL;

	while(uBlock != SFSMAP_END)
	{
		if(!this->IsFileBlock(pDisk, uBlock))
		{
			return this->Fail(SFSERROR_DAMAGED);
		}
		if(!this->LoadMap(pDisk, uBlock))
		{
			return false;
		}

		const uint uSector = uBlock / MAP_ENTRIES_PER_SECTOR;
		const uint uSectorBlock = uBlock;
		bool bDamaged = false;

		while(this->IsFileBlock(pDisk, uBlock) && uBlock / MAP_ENTRIES_PER_SECTOR == uSector)
		{
			uint uNextBlock = pDisk->pMap[uBlock % uEntriesPerBlock];
			if(uNextBlock == SFSMAP_FREE)
			{
				bDamaged = true;
				break;
			}
			pDisk->pMap[uBlock % uEntriesPerBlock] = SFSMAP_FREE;
			pDisk->uFreeBlocks++;
			uBlock = uNextBlock;
		}

		if(!this->WriteMapSector(pDisk, uSectorBlock))
		{
			return false;
		}
		if(bDamaged)
		{
			return this->Fail(SFSERROR_DAMAGED);
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Directories
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes sure that this->pDirectory holds a block of a directory.
bool SimpleFileSystem::LoadDirectory(SFSENUMDISK *pDisk, uint uBlock)
{
	if(this->pDirectoryDisk == pDisk && this->uDirectoryBlock == uBlock)
	{
		return true;
	}

	this->pDirectoryDisk = NULL;
	if(!this->IsFileBlock(pDisk, uBlock))
	{
		return this->Fail(SFSERROR_DAMAGED);
	}
	if(!this->ReadCachedBlock(pDisk, uBlock, this->pDirectory))
	{
		return false;
	}

	this->pDirectoryDisk = pDisk;
	this->uDirectoryBlock = uBlock;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::ReadEntry(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, INDEXENTRY *pOut)
{
	if(!this->LoadDirectory(pDisk, pLocation->uBlock))
	{
		return false;
	}
	memcpy(pOut, &((INDEXENTRY *)this->pDirectory)[pLocation->uIndex], sizeof(INDEXENTRY));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only writes the sector that contains the entry, so that an entry is never half written.
bool SimpleFileSystem::WriteEntry(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, const INDEXENTRY *pEntry)
{
	if(!this->LoadDirectory(pDisk, pLocation->uBlock))
	{
		return false;
	}

	const uint uSector = pLocation->uIndex / DIRECTORY_ENTRIES_PER_SECTOR;
	memcpy(&((INDEXENTRY *)this->pDirectory)[pLocation->uIndex], pEntry, sizeof(INDEXENTRY));

	if(!this->WriteSectors(pDisk, (pLocation->uBlock * pDisk->SB.uSectorsPerBlock) + uSector, 1,
		this->pDirectory + (uSector * SECTOR_SIZE)))
	{
		this->pDirectoryDisk = NULL; //It no longer matches the disk.
		return this->Fail(SFSERROR_DISK_ERROR);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::BuildEntry(INDEXENTRY *pEntry, const char *sName, ushort uAttributes, uint uFirstBlock)
{
	memset(pEntry, 0, sizeof(INDEXENTRY));
	strcpy(pEntry->sName, sName);
	pEntry->uAttributes = FILEATTRIB_USED | uAttributes;
	pEntry->uFirstBlock = uFirstBlock;
	GetFileTime(&pEntry->Created);
	pEntry->Modified = pEntry->Created;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The place for a name.
SFSKNOWNNAME *SimpleFileSystem::KnownName(SFSENUMDISK *pDisk, uint uDirectory, const char *sName)
{
	uint uHash = uDirectory * 2654435761u + (uint)(pDisk - this->Disks);
	for(; *sName; sName++)
	{
		uHash = (uHash ^ (byte)ToUpper(*sName)) * 16777619u;
	}
	return this->pNames ? &this->pNames[(uHash ^ (uHash >> 16)) & (SFS_KNOWN_NAMES - 1)] : NULL;
}

bool SimpleFileSystem::IsKnown(const SFSKNOWNNAME *pKnown, SFSENUMDISK *pDisk, uint uDirectory, const char *sName)
{
	return pKnown && pKnown->pDisk == pDisk && pKnown->uDirectory == uDirectory && strnicmp(pKnown->sName, sName, FILE_MAX_NAME) == 0;
}

//When blocks of directories can be somewhere else, or belong to another one.
void SimpleFileSystem::ForgetNames(SFSENUMDISK *pDisk)
{
	for(uint uName = 0; this->pNames && uName < SFS_KNOWN_NAMES; uName++)
	{
		if(this->pNames[uName].pDisk == pDisk)
		{
			this->pNames[uName].pDisk = NULL;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//uDirectory is the first block of the directory.
bool SimpleFileSystem::FindEntry(SFSENUMDISK *pDisk, uint uDirectory, const char *sName, SFSLOCATION *pLocation, INDEXENTRY *pOut)
{
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(INDEXENTRY);

	SFSKNOWNNAME *pKnown = this->KnownName(pDisk, uDirectory, sName);
	if(this->IsKnown(pKnown, pDisk, uDirectory, sName))
	{
		if(!pKnown->Location.uBlock)
		{
			return this->Fail(SFSERROR_NOT_FOUND);
		}
		//It can have been deleted or renamed since.
		if(!this->ReadEntry(pDisk, &pKnown->Location, pOut))
		{
			return false;
		}
		if((pOut->uAttributes & FILEATTRIB_USED) && strnicmp(pOut->sName, sName, FILE_MAX_NAME) == 0)
		{
			*pLocation = pKnown->Location;
			return true;
		}
	}
	if(pKnown)
	{
		pKnown->pDisk = NULL; //Until it is known where it is.
	}

	uint uBlock = uDirectory;
	for(uint uCount = 0; uBlock != SFSMAP_END; uCount++)
	{
		if(uCount > pDisk->SB.uTotalBlocks)
		{
			return this->Fail(SFSERROR_DAMAGED); //The blocks form a circle.
		}
		if(!this->LoadDirectory(pDisk, uBlock))
		{
			return false;
		}

		INDEXENTRY *pEntries = (INDEXENTRY *)this->pDirectory;
		for(uint uIndex = 0; uIndex < uEntriesPerBlock; uIndex++)
		{
			if((pEntries[uIndex].uAttributes & FILEATTRIB_USED)
				&& strnicmp(pEntries[uIndex].sName, sName, FILE_MAX_NAME) == 0)
			{
				pLocation->uBlock = uBlock;
				pLocation->uIndex = uIndex;
				memcpy(pOut, &pEntries[uIndex], sizeof(INDEXENTRY));
				if(pKnown)
				{
					pKnown->pDisk = pDisk;
					pKnown->uDirectory = uDirectory;
					pKnown->Location = *pLocation;
					strcpy(pKnown->sName, sName);
				}
				return true;
			}
		}

		if(!this->GetNextBlock(pDisk, uBlock, &uBlock))
		{
			return false;
		}
	}

	if(pKnown)
	{
		pKnown->pDisk = pDisk;
		pKnown->uDirectory = uDirectory;
		pKnown->Location.uBlock = 0;
		strcpy(pKnown->sName, sName);
	}
	return this->Fail(SFSERROR_NOT_FOUND);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Adds an entry to a directory. Uses a free entry if there is one, otherwise the directory gets another block.
bool SimpleFileSystem::AddEntry(SFSENUMDISK *pDisk, uint uDirectory, const INDEXENTRY *pEntry, SFSLOCATION *pLocation)
{
	SFSKNOWNNAME *pKnown = this->KnownName(pDisk, uDirectory, pEntry->sName);
	if(pKnown)
	{
		pKnown->pDisk = NULL; //It was known as not there.
	}
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(INDEXENTRY);

	uint uLastBlock = uDirectory;
	uint uBlock = uDirectory;
	for(uint uCount = 0; uBlock != SFSMAP_END; uCount++)
	{
		if(uCount > pDisk->SB.uTotalBlocks)
		{
			return this->Fail(SFSERROR_DAMAGED); //The blocks form a circle.
		}
		if(!this->LoadDirectory(pDisk, uBlock))
		{
			return false;
		}

		for(uint uIndex = 0; uIndex < uEntriesPerBlock; uIndex++)
		{
			if(!(((INDEXENTRY *)this->pDirectory)[uIndex].uAttributes & FILEATTRIB_USED))
			{
				pLocation->uBlock = uBlock;
				pLocation->uIndex = uIndex;
				return this->WriteEntry(pDisk, pLocation, pEntry);
			}
		}

		uLastBlock = uBlock;
		if(!this->GetNextBlock(pDisk, uBlock, &uBlock))
		{
			return false;
		}
	}

	uint uNewBlock;
	if(!this->FindFreeBlock(pDisk, &uNewBlock))
	{
		return false;
	}

	this->pDirectoryDisk = NULL;
	memset(this->pDirectory, 0, pDisk->SB.uBlockSize);
	memcpy(this->pDirectory, pEntry, sizeof(INDEXENTRY));

	if(!this->WriteBlock(pDisk, uNewBlock, this->pDirectory)
		|| !this->SetMap(pDisk, uNewBlock, SFSMAP_END)
		|| !this->SetMap(pDisk, uLastBlock, uNewBlock))
	{
		return false;
	}

	pLocation->uBlock = uNewBlock;
	pLocation->uIndex = 0;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Finds the directory that contains the last part of the path, and copies that last part to sName (FILE_MAX_NAME
		characters). The last part does not need to exist. sName is empty for the root directory.
*/
//uAvoidDirectory is the first block of a directory that the path must not go through.
bool SimpleFileSystem::FindParent(const char *sPath, SFSENUMDISK **pDisk, uint *uDirectory, char *sName, uint uAvoidDirectory)
{
	if(!(*pDisk = this->GetDisk(sPath)))
	{
		return this->Fail(SFSERROR_NO_DISK);
	}

	if(sPath[0] != '\0' && sPath[1] == ':')
	{
		sPath += 2;
	}

	*uDirectory = (*pDisk)->SB.uRootBlock;
	sName[0] = '\0';

	while(true)
	{
		while(*sPath == '\\' || *sPath == '/')
		{
			sPath++;
		}
		if(*sPath == '\0')
		{
			return true;
		}

		//There is another part, so the previous one must be a directory.
		if(sName[0] != '\0')
		{
			SFSLOCATION Location;
			INDEXENTRY Entry;
			if(!this->FindEntry(*pDisk, *uDirectory, sName, &Location, &Entry))
			{
				return this->Fail(this->uLastError == SFSERROR_NOT_FOUND ? SFSERROR_PATH_NOT_FOUND : this->uLastError);
			}
			if(!(Entry.uAttributes & FILEATTRIB_DIRECTORY))
			{
				return this->Fail(SFSERROR_PATH_NOT_FOUND);
			}
			*uDirectory = Entry.uFirstBlock;
			if(*uDirectory == uAvoidDirectory)
			{
				return this->Fail(SFSERROR_INTO_ITSELF);
			}
		}

		uint uLength = 0;
		while(*sPath != '\0' && *sPath != '\\' && *sPath != '/')
		{
			if(uLength >= FILE_MAX_NAME - 1 || *sPath == ':' || (unsigned char)*sPath < ' ')
			{
				return this->Fail(SFSERROR_INVALID_NAME);
			}
			sName[uLength++] = *sPath++;
		}
		sName[uLength] = '\0';

		//Processes have to resolve these themselves, the kernel does not know their current directory.
		if(strcmp(sName, ".") == 0 || strcmp(sName, "..") == 0)
		{
			return this->Fail(SFSERROR_INVALID_NAME);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Finds an existing file or directory. The root directory has no entry, so one is made up with pLocation->uBlock = 0.
bool SimpleFileSystem::FindPath(const char *sPath, SFSENUMDISK **pDisk, SFSLOCATION *pLocation, INDEXENTRY *pOut)
{
	uint uDirectory;
	char sName[FILE_MAX_NAME];

	if(!this->FindParent(sPath, pDisk, &uDirectory, sName))
	{
		return false;
	}

	if(sName[0] == '\0')
	{
		memset(pLocation, 0, sizeof(SFSLOCATION));
		memset(pOut, 0, sizeof(INDEXENTRY));
		pOut->uAttributes = FILEATTRIB_USED | FILEATTRIB_DIRECTORY;
		pOut->uFirstBlock = uDirectory;
		return true;
	}

	return this->FindEntry(*pDisk, uDirectory, sName, pLocation, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::CreateDirectory(const char *sPath)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;
	uint uDirectory;
	char sName[FILE_MAX_NAME];

	if(!this->FindParent(sPath, &pDisk, &uDirectory, sName))
	{
		return false;
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}
	if(sName[0] == '\0' || this->FindEntry(pDisk, uDirectory, sName, &Location, &Entry))
	{
		return this->Fail(SFSERROR_EXISTS);
	}
	if(this->uLastError != SFSERROR_NOT_FOUND)
	{
		return false;
	}
	this->uLastError = SFSERROR_NONE;

	uint uNewBlock;
	if(!this->FindFreeBlock(pDisk, &uNewBlock))
	{
		return false;
	}

	memset(this->pData, 0, pDisk->SB.uBlockSize);
	if(!this->WriteBlock(pDisk, uNewBlock, this->pData) || !this->SetMap(pDisk, uNewBlock, SFSMAP_END))
	{
		return false;
	}

	this->BuildEntry(&Entry, sName, FILEATTRIB_DIRECTORY, uNewBlock);
	if(!this->AddEntry(pDisk, uDirectory, &Entry, &Location))
	{
		uint uError = this->uLastError;
		this->SetMap(pDisk, uNewBlock, SFSMAP_FREE);
		return this->Fail(uError);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only changes the directory entries, so it is just as fast for any size. Open files can not be moved, their handles
//	remember where their entry is.
bool SimpleFileSystem::Rename(const char *sFrom, const char *sTo)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;

	if(!this->FindPath(sFrom, &pDisk, &Location, &Entry))
	{
		return false;
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}
	if(Location.uBlock == 0)
	{
		return this->Fail(SFSERROR_IN_USE); //The root directory.
	}
	if(Entry.uAttributes & FILEATTRIB_READONLY)
	{
		return this->Fail(SFSERROR_READ_ONLY);
	}
	if(this->IsOpen(pDisk, &Location, FILE_WRITE))
	{
		return this->Fail(SFSERROR_IN_USE);
	}

	SFSENUMDISK *pToDisk;
	uint uDirectory;
	char sName[FILE_MAX_NAME];
	const uint uAvoidDirectory = (Entry.uAttributes & FILEATTRIB_DIRECTORY) ? Entry.uFirstBlock : SFS_NO_BLOCK;

	if(!this->FindParent(sTo, &pToDisk, &uDirectory, sName, uAvoidDirectory))
	{
		return false;
	}
	if(pToDisk != pDisk)
	{
		return this->Fail(SFSERROR_NOT_SAME_DISK);
	}
	if(sName[0] == '\0')
	{
		return this->Fail(SFSERROR_INVALID_NAME);
	}

	SFSLOCATION Existing;
	INDEXENTRY Other;
	if(this->FindEntry(pDisk, uDirectory, sName, &Existing, &Other))
	{
		if(Existing.uBlock != Location.uBlock || Existing.uIndex != Location.uIndex)
		{
			return this->Fail(SFSERROR_EXISTS);
		}

		//The same entry, only the upper and lower case change.
		memset(Entry.sName, 0, sizeof(Entry.sName));
		strcpy(Entry.sName, sName);
		return this->WriteEntry(pDisk, &Location, &Entry);
	}
	if(this->uLastError != SFSERROR_NOT_FOUND)
	{
		return false;
	}
	this->uLastError = SFSERROR_NONE;

	//Add the new entry first: if the power goes in between, the file is in both directories instead of in neither.
	INDEXENTRY Moved;
	memcpy(&Moved, &Entry, sizeof(Moved));
	memset(Moved.sName, 0, sizeof(Moved.sName));
	strcpy(Moved.sName, sName);

	SFSLOCATION NewLocation;
	if(!this->AddEntry(pDisk, uDirectory, &Moved, &NewLocation))
	{
		return false;
	}

	memset(&Entry, 0, sizeof(Entry));
	return this->WriteEntry(pDisk, &Location, &Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only when it was changed. When it was created stays as it is.
bool SimpleFileSystem::SetFileTime(const char *sPath, const SYSFILETIME *pModified)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;

	if(pModified->uMonth < 1 || pModified->uMonth > 12 || pModified->uDay < 1 || pModified->uDay > 31
		|| pModified->uHour > 23 || pModified->uMinute > 59 || pModified->uSecond > 59)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	if(!this->FindPath(sPath, &pDisk, &Location, &Entry) || !this->IsWritable(pDisk))
	{
		return false;
	}
	if(Location.uBlock == 0)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER); //The root directory has no entry.
	}
	if(Entry.uAttributes & FILEATTRIB_READONLY)
	{
		return this->Fail(SFSERROR_READ_ONLY);
	}
	if(this->IsOpen(pDisk, &Location, FILE_WRITE))
	{
		return this->Fail(SFSERROR_IN_USE); //Writing to it would change the time again.
	}

	Entry.Modified = *pModified;
	Entry.Modified.uReserved = 0;
	return this->WriteEntry(pDisk, &Location, &Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The formatted disks, with their sizes. Counting the free space of a large disk is slow the first time.
uint SimpleFileSystem::ListDisks(SYSDISKINFO *pOut, uint uMaxCount)
{
	uint uCount = 0;

	for(uint uIndex = 0; uIndex < this->uDiskCount && uCount < uMaxCount; uIndex++)
	{
		SFSENUMDISK *pDisk = &this->Disks[uIndex];
		if(!pDisk->cIdentifier)
		{
			continue;
		}

		SYSDISKINFO *pInfo = &pOut[uCount++];
		memset(pInfo, 0, sizeof(SYSDISKINFO));
		pInfo->cLetter = pDisk->cIdentifier;
		pInfo->uType = pDisk->pMemory ? DISKTYPE_BOOT : DISKTYPE_HARD;
		pInfo->bReadOnly = pDisk->bReadOnly;

		const uint uBlocks = pDisk->SB.uTotalBlocks;
		pInfo->uCapacity = (uBlocks > 0xFFFFFFFFu / pDisk->SB.uBlockSize) ? 0xFFFFFFFFu : uBlocks * pDisk->SB.uBlockSize;

		char sPath[4] = "C:\\";
		sPath[0] = pDisk->cIdentifier;
		if(!this->GetFreeSpace(sPath, &pInfo->uFree))
		{
			pInfo->uFree = 0;
		}
	}

	this->uLastError = SFSERROR_NONE;
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::DeleteDirectory(const char *sPath)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;

	if(!this->FindPath(sPath, &pDisk, &Location, &Entry))
	{
		return false;
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}
	if(!(Entry.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return this->Fail(SFSERROR_NOT_DIRECTORY);
	}
	if(Location.uBlock == 0)
	{
		return this->Fail(SFSERROR_IN_USE); //The root directory.
	}
	if(Entry.uAttributes & FILEATTRIB_READONLY)
	{
		return this->Fail(SFSERROR_READ_ONLY);
	}

	uint uPosition = 0;
	SYSFILEINFO Info;
	uint uCount = this->ReadDirectoryBlocks(pDisk, Entry.uFirstBlock, &uPosition, &Info, 1);
	if(uCount != 0)
	{
		return (uCount == FILE_ERROR) ? false : this->Fail(SFSERROR_NOT_EMPTY);
	}

	const uint uFirstBlock = Entry.uFirstBlock;
	this->ForgetNames(pDisk); //Another directory can get its blocks.
	memset(&Entry, 0, sizeof(Entry));
	return this->WriteEntry(pDisk, &Location, &Entry) && this->FreeChain(pDisk, uFirstBlock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SimpleFileSystem::ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;

	if(!this->FindPath(sPath, &pDisk, &Location, &Entry))
	{
		return FILE_ERROR;
	}
	if(!(Entry.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->Fail(SFSERROR_NOT_DIRECTORY);
		return FILE_ERROR;
	}

	return this->ReadDirectoryBlocks(pDisk, Entry.uFirstBlock, uPosition, pOut, uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//*uPosition counts all entries of the directory, including the free ones.
uint SimpleFileSystem::ReadDirectoryBlocks(SFSENUMDISK *pDisk, uint uDirectory, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	const uint uEntriesPerBlock = pDisk->SB.uBlockSize / sizeof(INDEXENTRY);
	uint uCount = 0;

	uint uBlock = uDirectory;
	for(uint uFirst = 0; uBlock != SFSMAP_END && uCount < uMaxCount; uFirst += uEntriesPerBlock)
	{
		if(uFirst / uEntriesPerBlock > pDisk->SB.uTotalBlocks)
		{
			this->Fail(SFSERROR_DAMAGED); //The blocks form a circle.
			return FILE_ERROR;
		}

		if(*uPosition < uFirst + uEntriesPerBlock)
		{
			if(!this->LoadDirectory(pDisk, uBlock))
			{
				return FILE_ERROR;
			}

			while(*uPosition < uFirst + uEntriesPerBlock && uCount < uMaxCount)
			{
				INDEXENTRY *pEntry = &((INDEXENTRY *)this->pDirectory)[*uPosition - uFirst];
				if(pEntry->uAttributes & FILEATTRIB_USED)
				{
					EntryToInfo(pEntry, &pOut[uCount++]);
				}
				(*uPosition)++;
			}
		}

		if(!this->GetNextBlock(pDisk, uBlock, &uBlock))
		{
			return FILE_ERROR;
		}
	}

	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Files
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FILEHANDLE *SimpleFileSystem::GetHandle(uint uHandle)
{
	if(uHandle < 1 || uHandle > this->uFileCount || !this->Files[uHandle - 1].pDisk
		|| this->Files[uHandle - 1].uProcess != CurrentProcessId())
	{
		this->Fail(SFSERROR_INVALID_PARAMETER);
		return NULL;
	}
	return &this->Files[uHandle - 1];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Is the file open in a way that does not allow it to be opened with uMode? FILE_WRITE without FILE_SHARED: is it open at all?
bool SimpleFileSystem::IsOpen(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, uint uMode)
{
	for(uint uFile = 0; uFile < this->uFileCount; uFile++)
	{
		FILEHANDLE *pFile = &this->Files[uFile];
		if(pFile->pDisk == pDisk
			&& pFile->Location.uBlock == pLocation->uBlock
			&& pFile->Location.uIndex == pLocation->uIndex
			&& !((uMode & FILE_SHARED) && (pFile->uMode & FILE_SHARED))
			&& ((uMode & FILE_WRITE) || (pFile->uMode & FILE_WRITE)))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::IsSameFile(const FILEHANDLE *pFile, const FILEHANDLE *pOther)
{
	return pOther != pFile && pOther->pDisk == pFile->pDisk
		&& pOther->Location.uBlock == pFile->Location.uBlock && pOther->Location.uIndex == pFile->Location.uIndex;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Gives the other handles of a shared file its size and first block, after pFile changed them. When blocks were freed, the block that
//	another handle remembers may be one of them, so it forgets it.
void SimpleFileSystem::ShareChanges(FILEHANDLE *pFile, bool bChainChanged)
{
	for(uint uFile = 0; uFile < this->uFileCount; uFile++)
	{
		FILEHANDLE *pOther = &this->Files[uFile];
		if(this->IsSameFile(pFile, pOther))
		{
			pOther->uSize = pFile->uSize;
			pOther->uFirstBlock = pFile->uFirstBlock;
			if(bChainChanged || !pOther->uFirstBlock)
			{
				pOther->uCurrentIndex = SFS_NO_BLOCK;
				this->ForgetChain(pOther, 0);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns a handle, or 0 if it failed.
uint SimpleFileSystem::OpenFile(const char *sPath, uint uMode)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;
	uint uDirectory;
	char sName[FILE_MAX_NAME];

	if(!(uMode & (FILE_READ | FILE_WRITE))
		|| ((uMode & (FILE_CREATE | FILE_TRUNCATE | FILE_APPEND)) && !(uMode & FILE_WRITE)))
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	uint uFile = 0;
	while(uFile < this->uFileCount && this->Files[uFile].pDisk)
	{
		uFile++;
	}
	if(uFile == this->uFileCount && !GrowFileTable((void **)&this->Files, &this->uFileCount, sizeof(FILEHANDLE)))
	{
		return this->Fail(SFSERROR_TOO_MANY_FILES);
	}

	if(!this->FindParent(sPath, &pDisk, &uDirectory, sName))
	{
		return 0;
	}
	if(sName[0] == '\0')
	{
		return this->Fail(SFSERROR_IS_DIRECTORY);
	}
	if((uMode & FILE_WRITE) && !this->IsWritable(pDisk))
	{
		return 0;
	}

	if(this->FindEntry(pDisk, uDirectory, sName, &Location, &Entry))
	{
		if(Entry.uAttributes & FILEATTRIB_DIRECTORY)
		{
			return this->Fail(SFSERROR_IS_DIRECTORY);
		}
		if((uMode & FILE_WRITE) && (Entry.uAttributes & FILEATTRIB_READONLY))
		{
			return this->Fail(SFSERROR_READ_ONLY);
		}
		if(this->IsOpen(pDisk, &Location, uMode))
		{
			return this->Fail(SFSERROR_IN_USE);
		}

		if((uMode & FILE_TRUNCATE) && Entry.uSize > 0)
		{
			const uint uFirstBlock = Entry.uFirstBlock;
			Entry.uFirstBlock = 0;
			Entry.uSize = 0;
			GetFileTime(&Entry.Modified);
			if(!this->WriteEntry(pDisk, &Location, &Entry) || !this->FreeChain(pDisk, uFirstBlock))
			{
				return 0;
			}
		}
	}
	else{
		if(this->uLastError != SFSERROR_NOT_FOUND || !(uMode & FILE_CREATE))
		{
			return 0;
		}
		this->uLastError = SFSERROR_NONE;

		this->BuildEntry(&Entry, sName, 0, 0);
		if(!this->AddEntry(pDisk, uDirectory, &Entry, &Location))
		{
			return 0;
		}
	}

	FILEHANDLE *pFile = &this->Files[uFile];
	this->FreeHandle(pFile); //What the one before had.
	memset(pFile, 0, sizeof(FILEHANDLE));
	pFile->pDisk = pDisk;
	pFile->uProcess = CurrentProcessId();
	pFile->uMode = uMode;
	pFile->Location = Location;
	pFile->uFirstBlock = Entry.uFirstBlock;
	pFile->uSize = Entry.uSize;
	pFile->uPosition = (uMode & FILE_APPEND) ? Entry.uSize : 0;
	pFile->uCurrentIndex = SFS_NO_BLOCK;
	if(uMode & FILE_TRUNCATE)
	{
		this->ShareChanges(pFile, true); //Other handles of a shared file.
	}

	return uFile + 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Everything is already on the disk, see WriteFile(). This keeps the last error, to be able to close a file after one.
bool SimpleFileSystem::CloseFile(uint uHandle)
{
	FILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile)
	{
		return false;
	}
	this->FreeHandle(pFile);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::CloseAllFiles(uint uProcess)
{
	for(uint uFile = 0; uFile < this->uFileCount; uFile++)
	{
		if(this->Files[uFile].uProcess == uProcess)
		{
			this->FreeHandle(&this->Files[uFile]);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::SeekFile(uint uHandle, ui64 uPosition)
{
	this->uLastError = SFSERROR_NONE;

	FILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile)
	{
		return false;
	}
	if(uPosition > pFile->uSize)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	pFile->uPosition = uPosition;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ui64 SimpleFileSystem::GetFileSize(uint uHandle)
{
	this->uLastError = SFSERROR_NONE;

	FILEHANDLE *pFile = this->GetHandle(uHandle);
	return pFile ? pFile->uSize : FILE_NO_SIZE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//First checks the locks of the other handles of the file. Then the locks of this handle in the range are cut out, and the new one is
//	added: a lock can become shared or exclusive, and a part of a lock can be unlocked.
bool SimpleFileSystem::LockFile(uint uHandle, ui64 uStart, ui64 uLength, uint uMode)
{
	this->uLastError = SFSERROR_NONE;

	FILEHANDLE *pFile = this->GetHandle(uHandle);
	const ui64 uEnd = uStart + uLength;
	if(!pFile || uLength == 0 || uEnd < uStart || uMode > FILE_LOCK_EXCLUSIVE)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	if(uMode != FILE_LOCK_NONE)
	{
		for(uint uFile = 0; uFile < this->uFileCount; uFile++)
		{
			const FILEHANDLE *pOther = &this->Files[uFile];
			if(!this->IsSameFile(pFile, pOther))
			{
				continue;
			}
			for(uint uLock = 0; uLock < FILE_MAX_LOCKS; uLock++)
			{
				const FILELOCK *pLock = &pOther->Locks[uLock];
				if(pLock->uLength && pLock->uStart < uEnd && pLock->uStart + pLock->uLength > uStart
					&& (pLock->uMode == FILE_LOCK_EXCLUSIVE || uMode == FILE_LOCK_EXCLUSIVE))
				{
					return this->Fail(SFSERROR_LOCKED);
				}
			}
		}
	}

	//Each old lock can become two parts, around the range.
	FILELOCK New[(2 * FILE_MAX_LOCKS) + 1];
	uint uCount = 0;
	for(uint uLock = 0; uLock < FILE_MAX_LOCKS; uLock++)
	{
		const FILELOCK *pLock = &pFile->Locks[uLock];
		const ui64 uLockEnd = pLock->uStart + pLock->uLength;
		if(!pLock->uLength)
		{
			continue;
		}
		if(uLockEnd <= uStart || pLock->uStart >= uEnd)
		{
			New[uCount++] = *pLock;
			continue;
		}
		if(pLock->uStart < uStart)
		{
			New[uCount].uStart = pLock->uStart;
			New[uCount].uLength = uStart - pLock->uStart;
			New[uCount++].uMode = pLock->uMode;
		}
		if(uLockEnd > uEnd)
		{
			New[uCount].uStart = uEnd;
			New[uCount].uLength = uLockEnd - uEnd;
			New[uCount++].uMode = pLock->uMode;
		}
	}
	if(uMode != FILE_LOCK_NONE)
	{
		New[uCount].uStart = uStart;
		New[uCount].uLength = uLength;
		New[uCount++].uMode = uMode;
	}
	if(uCount > FILE_MAX_LOCKS)
	{
		return this->Fail(SFSERROR_TOO_MANY_LOCKS);
	}

	memset(pFile->Locks, 0, sizeof(pFile->Locks));
	memcpy(pFile->Locks, New, uCount * sizeof(FILELOCK));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only smaller. The entry changes first: when that is all that gets on the disk, the file has blocks that it does not need, and
//	not a size without blocks.
bool SimpleFileSystem::SetFileSize(uint uHandle, ui64 uSize)
{
	this->uLastError = SFSERROR_NONE;

	FILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile || !(pFile->uMode & FILE_WRITE) || uSize > pFile->uSize)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	if(uSize == pFile->uSize)
	{
		return true;
	}

	SFSENUMDISK *pDisk = pFile->pDisk;
	const uint uBlockSize = pDisk->SB.uBlockSize;
	const uint uKeep = (uint)((uSize / uBlockSize) + ((uSize % uBlockSize) ? 1 : 0)); //Blocks.
	uint uFree = pFile->uFirstBlock;	//The first one that the file does not need any more.
	if(uKeep > 0 && (!this->FindFileBlock(pFile, uKeep - 1) || !this->GetNextBlock(pDisk, pFile->uCurrentBlock, &uFree)))
	{
		return false;
	}

	pFile->uSize = uSize;
	pFile->uPosition = (pFile->uPosition < uSize) ? pFile->uPosition : uSize;
	this->ForgetChain(pFile, uKeep);
	if(uKeep == 0)
	{
		pFile->uFirstBlock = 0;
		pFile->uCurrentIndex = SFS_NO_BLOCK;
	}
	this->ShareChanges(pFile, true);
	if(!this->UpdateFileEntry(pFile))
	{
		return false;
	}
	if(uFree == SFSMAP_END)
	{
		return true; //All of its blocks are still used.
	}
	return (uKeep == 0 || this->SetMap(pDisk, pFile->uCurrentBlock, SFSMAP_END)) && this->FreeChain(pDisk, uFree);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sets pFile->uCurrentBlock to the block at position uIndex of the file, which must exist. It starts at the nearest block before it that
//	it knows: the current one, or one in pChain. So it follows the map for at most SFS_CHAIN_STEP blocks, after the first time.
bool SimpleFileSystem::FindFileBlock(FILEHANDLE *pFile, uint uIndex)
{
	const uint uKnown = (uIndex / SFS_CHAIN_STEP < pFile->uChainCount) ? uIndex / SFS_CHAIN_STEP : pFile->uChainCount - 1;
	if(pFile->uChainCount && (pFile->uCurrentIndex == SFS_NO_BLOCK || pFile->uCurrentIndex > uIndex
		|| pFile->uCurrentIndex < uKnown * SFS_CHAIN_STEP))
	{
		pFile->uCurrentBlock = pFile->pChain[uKnown];
		pFile->uCurrentIndex = uKnown * SFS_CHAIN_STEP;
	}
	else if(pFile->uCurrentIndex == SFS_NO_BLOCK || pFile->uCurrentIndex > uIndex)
	{
		if(!this->IsFileBlock(pFile->pDisk, pFile->uFirstBlock))
		{
			return this->Fail(SFSERROR_DAMAGED);
		}
		pFile->uCurrentBlock = pFile->uFirstBlock;
		pFile->uCurrentIndex = 0;
		this->RememberBlock(pFile);
	}

	while(pFile->uCurrentIndex < uIndex)
	{
		uint uNextBlock;
		if(!this->GetNextBlock(pFile->pDisk, pFile->uCurrentBlock, &uNextBlock))
		{
			return false;
		}
		if(uNextBlock == SFSMAP_END)
		{
			return this->Fail(SFSERROR_DAMAGED); //There are fewer blocks than the size of the file requires.
		}
		pFile->uCurrentBlock = uNextBlock;
		pFile->uCurrentIndex++;
		this->RememberBlock(pFile);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Puts the current block in pChain if it is the next one that it needs. Without memory for it, the map is followed for longer.
void SimpleFileSystem::RememberBlock(FILEHANDLE *pFile)
{
	if(pFile->uCurrentIndex != pFile->uChainCount * SFS_CHAIN_STEP)
	{
		return;
	}
	if(pFile->uChainCount == pFile->uChainSize)
	{
		const uint uSize = pFile->uChainSize ? pFile->uChainSize * 2 : 64;
		uint *pChain = (uint *)realloc(pFile->pChain, uSize * sizeof(uint));
		if(!pChain)
		{
			return;
		}
		pFile->pChain = pChain;
		pFile->uChainSize = uSize;
	}
	pFile->pChain[pFile->uChainCount++] = pFile->uCurrentBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only the blocks before uBlocks are still the same.
void SimpleFileSystem::ForgetChain(FILEHANDLE *pFile, uint uBlocks)
{
	const uint uKeep = (uBlocks + SFS_CHAIN_STEP - 1) / SFS_CHAIN_STEP;
	if(pFile->uChainCount > uKeep)
	{
		pFile->uChainCount = uKeep;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SimpleFileSystem::FreeHandle(FILEHANDLE *pFile)
{
	pFile->pDisk = NULL;
	if(pFile->pChain)
	{
		free(pFile->pChain);
		pFile->pChain = NULL;
	}
	pFile->uChainCount = 0;
	pFile->uChainSize = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//How many blocks of the file, from the current one, are next to each other on the disk: 1 to uMaxCount.
uint SimpleFileSystem::CountNeighbours(FILEHANDLE *pFile, uint uMaxCount)
{
	uint uCount = 1;
	uint uNextBlock;
	while(uCount < uMaxCount && this->GetNextBlock(pFile->pDisk, pFile->uCurrentBlock + uCount - 1, &uNextBlock)
		&& uNextBlock == pFile->uCurrentBlock + uCount)
	{
		uCount++;
	}
	return uCount; //If the map is damaged, FindFileBlock() finds that too when it gets there.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns the number of bytes read, 0 at the end of the file, or FILE_ERROR.
uint SimpleFileSystem::ReadFile(uint uHandle, void *pOut, uint uBytes)
{
	this->uLastError = SFSERROR_NONE;

	FILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile || !(pFile->uMode & FILE_READ))
	{
		this->Fail(SFSERROR_INVALID_PARAMETER);
		return FILE_ERROR;
	}

	if(pFile->uPosition >= pFile->uSize)
	{
		return 0; //Also when another handle made a shared file smaller.
	}
	if(uBytes > pFile->uSize - pFile->uPosition)
	{
		uBytes = (uint)(pFile->uSize - pFile->uPosition);
	}

	const uint uBlockSize = pFile->pDisk->SB.uBlockSize;
	uint uDone = 0;

	while(uDone < uBytes)
	{
		const uint uOffset = (uint)(pFile->uPosition % uBlockSize);
		uint uPart = uBlockSize - uOffset;
		if(uPart > uBytes - uDone)
		{
			uPart = uBytes - uDone;
		}

		if(!this->FindFileBlock(pFile, (uint)(pFile->uPosition / uBlockSize)))
		{
			return FILE_ERROR;
		}

		if(uPart == uBlockSize)
		{
			const uint uCount = this->CountNeighbours(pFile, (uBytes - uDone) / uBlockSize);
			if(!this->ReadNeighbours(pFile->pDisk, pFile->uCurrentBlock, uCount, ((byte *)pOut) + uDone))
			{
				return FILE_ERROR;
			}
			uPart = uCount * uBlockSize;
			pFile->uCurrentBlock += uCount - 1;
			pFile->uCurrentIndex += uCount - 1;
		}
		else{
			if(!this->ReadBlock(pFile->pDisk, pFile->uCurrentBlock, this->pData))
			{
				return FILE_ERROR;
			}
			memcpy(((byte *)pOut) + uDone, this->pData + uOffset, uPart);
		}

		pFile->uPosition += uPart;
		uDone += uPart;
	}

	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Returns the number of bytes written, which is less than uBytes if it failed.

	The order is important: first the data, then the block map, and finally the directory entry. If the system stops
		halfway, the new blocks are lost but the file is still valid.
*/
uint SimpleFileSystem::WriteFile(uint uHandle, const void *pIn, uint uBytes)
{
	this->uLastError = SFSERROR_NONE;

	FILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile || !(pFile->uMode & FILE_WRITE) || pFile->uPosition > pFile->uSize) //Another handle can make a shared file smaller.
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	SFSENUMDISK *pDisk = pFile->pDisk;
	const uint uBlockSize = pDisk->SB.uBlockSize;
	uint uDone = 0;

	while(uDone < uBytes)
	{
		const uint uIndex = (uint)(pFile->uPosition / uBlockSize);
		const uint uOffset = (uint)(pFile->uPosition % uBlockSize);
		const uint uBlocks = (uint)((pFile->uSize / uBlockSize) + ((pFile->uSize % uBlockSize) ? 1 : 0));
		const void *pSource = ((const byte *)pIn) + uDone;
		uint uPart = uBlockSize - uOffset;
		if(uPart > uBytes - uDone)
		{
			uPart = uBytes - uDone;
		}
		const uint uWholeBlocks = (uPart == uBlockSize) ? (uBytes - uDone) / uBlockSize : 1; //That can be written in one go.
		uint uCount;

		if(uIndex < uBlocks)
		{
			//Change existing blocks.
			if(!this->FindFileBlock(pFile, uIndex))
			{
				break;
			}
			uCount = this->CountNeighbours(pFile, (uWholeBlocks < uBlocks - uIndex) ? uWholeBlocks : uBlocks - uIndex);
			if(uPart < uBlockSize)
			{
				if(!this->ReadBlock(pDisk, pFile->uCurrentBlock, this->pData))
				{
					break;
				}
				memcpy(this->pData + uOffset, pSource, uPart);
				pSource = this->pData;
			}
			if(!this->WriteNeighbours(pDisk, pFile->uCurrentBlock, uCount, pSource))
			{
				break;
			}
			pFile->uCurrentBlock += uCount - 1;
		}
		else{
			//Add blocks. The position is never past the end of the file, so uOffset is 0 here.
			uint uNewBlock;
			if((uIndex > 0 && !this->FindFileBlock(pFile, uIndex - 1)) || !this->FindFreeBlock(pDisk, &uNewBlock))
			{
				break;
			}
			uCount = this->CountFreeNeighbours(pDisk, uNewBlock, uWholeBlocks);
			if(uPart < uBlockSize)
			{
				memset(this->pData, 0, uBlockSize);
				memcpy(this->pData, pSource, uPart);
				pSource = this->pData;
			}
			if(!this->WriteNeighbours(pDisk, uNewBlock, uCount, pSource)
				|| !this->LinkNewBlocks(pDisk, (uIndex > 0) ? pFile->uCurrentBlock : 0, uNewBlock, uCount))
			{
				break;
			}
			if(uIndex == 0)
			{
				pFile->uFirstBlock = uNewBlock;
			}
			pFile->uCurrentBlock = uNewBlock + uCount - 1;
		}
		pFile->uCurrentIndex = uIndex + uCount - 1;
		uPart = (uPart == uBlockSize) ? uCount * uBlockSize : uPart;

		pFile->uPosition += uPart;
		uDone += uPart;
		if(pFile->uPosition > pFile->uSize)
		{
			pFile->uSize = pFile->uPosition;
		}
	}

	if(uDone > 0)
	{
		this->ShareChanges(pFile, false);
		const uint uError = this->uLastError;
		if(!this->UpdateFileEntry(pFile))
		{
			return 0;
		}
		this->uLastError = uError;
	}

	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::UpdateFileEntry(FILEHANDLE *pFile)
{
	INDEXENTRY Entry;
	if(!this->ReadEntry(pFile->pDisk, &pFile->Location, &Entry))
	{
		return false;
	}

	Entry.uFirstBlock = pFile->uFirstBlock;
	Entry.uSize = pFile->uSize;
	GetFileTime(&Entry.Modified);
	return this->WriteEntry(pFile->pDisk, &pFile->Location, &Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::GetFileInfo(const char *sPath, SYSFILEINFO *pOut)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;

	if(!this->FindPath(sPath, &pDisk, &Location, &Entry))
	{
		return false;
	}

	EntryToInfo(&Entry, pOut);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::DeleteFile(const char *sPath)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk;
	SFSLOCATION Location;
	INDEXENTRY Entry;

	if(!this->FindPath(sPath, &pDisk, &Location, &Entry))
	{
		return false;
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}
	if(Entry.uAttributes & FILEATTRIB_DIRECTORY)
	{
		return this->Fail(SFSERROR_IS_DIRECTORY);
	}
	if(Entry.uAttributes & FILEATTRIB_READONLY)
	{
		return this->Fail(SFSERROR_READ_ONLY);
	}
	if(this->IsOpen(pDisk, &Location, FILE_WRITE))
	{
		return this->Fail(SFSERROR_IN_USE);
	}

	const uint uFirstBlock = (Entry.uSize > 0) ? Entry.uFirstBlock : SFSMAP_END;
	memset(&Entry, 0, sizeof(Entry));
	return this->WriteEntry(pDisk, &Location, &Entry) && this->FreeChain(pDisk, uFirstBlock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

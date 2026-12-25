////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FATIMAGE_CPP_
#define _FATIMAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See FatImage.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/SFSFormat.H"

#include "../../ApplicationBuilder/Source/Files.h"
#include "FatImage.h"

#define SECTOR_SIZE			512u
#define ENTRY_SIZE			32
#define RESERVED_SECTORS	1
#define FAT_COUNT			2
#define ROOT_ENTRIES		512
#define ROOT_SECTORS		(ROOT_ENTRIES * ENTRY_SIZE / SECTOR_SIZE)
#define MIN_CLUSTERS		4085	//With less it would be FAT12.
#define MAX_CLUSTERS		65524
#define LAST_CLUSTER		0xFFFF
#define FAT_DIRECTORY		0x10	//Attributes.
#define FAT_ARCHIVE			0x20
#define FAT_DATE			(((2000 - 1980) << 9) | (1 << 5) | 1)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

byte *FatImage::CreateForDisk(const byte *pLoader, uint uLoaderBytes, uint *pBytes)
{
	FatImage Fat(SFS_EFI_SECTORS);
	Fat.WriteLoader(pLoader, uLoaderBytes);
	*pBytes = Fat.ClusterOffset(Fat.uNextCluster);
	return Fat.pImage;
}

byte *FatImage::CreateForCd(const ImageItem *pLoader, const List<ImageItem *> &Loaded, uint *pBytes)
{
	uint uNeeded = DivideUp(pLoader->uSize, SECTOR_SIZE);
	for(uint uFile = 0; uFile < Loaded.Count(); uFile++)
	{
		uNeeded += DivideUp(Loaded[uFile]->uSize, SECTOR_SIZE);
	}
	uNeeded += uNeeded / 64 + 256; //With room for the tables.
	FatImage Fat(uNeeded > SFS_EFI_SECTORS ? uNeeded : SFS_EFI_SECTORS);
	byte *pData = pLoader->Load();
	Fat.WriteLoader(pData, pLoader->uSize);
	free(pData);

	//A second directory in the root, after EFI. Its files fit in one sector of entries.
	const uint uDirectory = Fat.AddDirectory(Fat.pImage + Fat.RootOffset() + ENTRY_SIZE, "TEDIOS", 0);
	byte *pEntry = Fat.pImage + Fat.ClusterOffset(uDirectory) + 2 * ENTRY_SIZE;
	for(uint uFile = 0; uFile < Loaded.Count(); uFile++, pEntry += ENTRY_SIZE)
	{
		pData = Loaded[uFile]->Load();
		Fat.WriteFile(pEntry, Loaded[uFile]->Name.Text(), pData, Loaded[uFile]->uSize);
		free(pData);
	}
	*pBytes = Fat.uBytes;
	return Fat.pImage;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One sector per cluster.
FatImage::FatImage(uint uSectors)
{
	this->uNextCluster = 2; //The first two numbers mean something else.
	this->uFatSectors = DivideUp((uSectors + 2) * sizeof(ushort), SECTOR_SIZE);
	const uint uClusters = uSectors - RESERVED_SECTORS - FAT_COUNT * this->uFatSectors - ROOT_SECTORS;
	if(uClusters < MIN_CLUSTERS || uClusters > MAX_CLUSTERS)
	{
		FailBuild("The files do not fit on the partition for UEFI.");
	}
	this->uBytes = uSectors * SECTOR_SIZE;
	this->pImage = (byte *)calloc(this->uBytes, 1);
	if(!this->pImage)
	{
		FailBuild("There is not enough memory.");
	}

	byte *pBoot = this->pImage;
	memcpy(pBoot, "\xEB\x3C\x90TEDIOS  ", 11);
	Put16(pBoot + 11, SECTOR_SIZE);
	pBoot[13] = 1; //Sectors per cluster.
	Put16(pBoot + 14, RESERVED_SECTORS);
	pBoot[16] = FAT_COUNT;
	Put16(pBoot + 17, ROOT_ENTRIES);
	if(uSectors <= 0xFFFF)
	{
		Put16(pBoot + 19, uSectors);
	}
	else{
		Put32(pBoot + 32, uSectors);
	}
	pBoot[21] = 0xF8; //A hard disk.
	Put16(pBoot + 22, this->uFatSectors);
	Put16(pBoot + 24, 63);
	Put16(pBoot + 26, 255);
	pBoot[36] = 0x80;
	pBoot[38] = 0x29; //There are a number, a label and the type.
	Put32(pBoot + 39, 0x54454449);
	memcpy(pBoot + 43, "TEDIOS EFI FAT16   ", 19);
	Put16(pBoot + 62, 0xFEEB); //A BIOS does not start this. If one did, it would stop here.
	Put16(pBoot + 510, SFS_BOOT_SIGNATURE);

	this->SetNext(0, 0xFFF8);
	this->SetNext(1, LAST_CLUSTER);
}

void FatImage::WriteLoader(const byte *pLoader, uint uBytes)
{
	const uint uParent = this->AddDirectory(this->pImage + this->RootOffset(), "EFI", 0);
	const uint uDirectory = this->AddDirectory(this->pImage + this->ClusterOffset(uParent) + 2 * ENTRY_SIZE, "BOOT", uParent);
	this->WriteFile(this->pImage + this->ClusterOffset(uDirectory) + 2 * ENTRY_SIZE, "BOOTX64.EFI", pLoader, uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WriteEntry(byte *pEntry, const char *sName, byte uAttributes, uint uCluster, uint uSize)
{
	//8 characters, and 3 after the dot.
	memset(pEntry, ' ', 11);
	uint uAt = 0;
	uint uEnd = 8;
	for(const char *sChar = sName; *sChar; sChar++)
	{
		if(*sChar == '.' && sName[0] != '.')
		{
			uAt = 8;
			uEnd = 11;
			continue;
		}
		if(uAt == uEnd)
		{
			FailBuild("The name is too long for the partition for UEFI: %s", sName);
		}
		pEntry[uAt++] = (byte)ToUpper(*sChar);
	}
	pEntry[11] = uAttributes;
	Put16(pEntry + 16, FAT_DATE); //Created, read and changed.
	Put16(pEntry + 18, FAT_DATE);
	Put16(pEntry + 24, FAT_DATE);
	Put16(pEntry + 26, uCluster);
	Put32(pEntry + 28, uSize);
}

//Makes an empty directory. Returns its cluster.
uint FatImage::AddDirectory(byte *pEntry, const char *sName, uint uParent)
{
	const uint uCluster = this->UseClusters(1);
	WriteEntry(pEntry, sName, FAT_DIRECTORY, uCluster, 0);
	byte *pItems = this->pImage + this->ClusterOffset(uCluster);
	WriteEntry(pItems, ".", FAT_DIRECTORY, uCluster, 0);
	WriteEntry(pItems + ENTRY_SIZE, "..", FAT_DIRECTORY, uParent, 0);
	return uCluster;
}

void FatImage::WriteFile(byte *pEntry, const char *sName, const byte *pData, uint uBytes)
{
	const uint uCluster = this->UseClusters(DivideUp(uBytes, SECTOR_SIZE));
	WriteEntry(pEntry, sName, FAT_ARCHIVE, uCluster, uBytes);
	memcpy(this->pImage + this->ClusterOffset(uCluster), pData, uBytes);
}

//Chains the next free clusters together. Returns the first one.
uint FatImage::UseClusters(uint uCount)
{
	const uint uFirst = this->uNextCluster;
	if(uCount < 1 || (ui64)this->ClusterOffset(uFirst) + (ui64)uCount * SECTOR_SIZE > this->uBytes)
	{
		FailBuild("The files do not fit on the partition for UEFI.");
	}
	for(uint uCluster = uFirst; uCluster < uFirst + uCount - 1; uCluster++)
	{
		this->SetNext(uCluster, uCluster + 1);
	}
	this->SetNext(uFirst + uCount - 1, LAST_CLUSTER);
	this->uNextCluster = uFirst + uCount;
	return uFirst;
}

void FatImage::SetNext(uint uCluster, uint uNext)
{
	for(uint uFat = 0; uFat < FAT_COUNT; uFat++)
	{
		Put16(this->pImage + (RESERVED_SECTORS + uFat * this->uFatSectors) * SECTOR_SIZE + uCluster * sizeof(ushort), uNext);
	}
}

uint FatImage::RootOffset(void) const
{
	return (RESERVED_SECTORS + FAT_COUNT * this->uFatSectors) * SECTOR_SIZE;
}

uint FatImage::ClusterOffset(uint uCluster) const
{
	return this->RootOffset() + (ROOT_SECTORS + uCluster - 2) * SECTOR_SIZE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

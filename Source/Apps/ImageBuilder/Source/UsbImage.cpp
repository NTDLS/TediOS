////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _USBIMAGE_CPP_
#define _USBIMAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See UsbImage.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/SHA1/SHA1.h"

#include "UsbImage.h"

#define SECTOR_SIZE			512u
#define SECTORS_PER_MB		2048
#define MAX_SECTORS			8388607		//Just below 4 GB, the largest image.
#define LOADER_FILE			"boot\\diskboot.bin"
#define SFS_PARTITION_TYPE	0xDA		//"Not a file system": keeps Windows from offering to format it.
#define EFI_PARTITION_TYPE	0xEF

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void UsbImage::Create(const String &Path, uint uMegabytes, const List<String> &Sources)
{
	if(uMegabytes < 2)
	{
		FailBuild("The disk must be at least 2 MB.");
	}
	ImageFiles *pFiles = new ImageFiles(Sources, false);
	(void)pFiles->GetFile(KERNEL_FILE);
	for(uint uFile = 0; uFile < BOOT_FILES; uFile++)
	{
		(void)pFiles->GetFile(BootFiles[uFile]);
	}
	const ImageItem *pLoaderFile = pFiles->GetFile(LOADER_FILE);
	byte *pLoader = pLoaderFile->Load();
	if(pLoaderFile->uSize < SECTOR_SIZE || pLoaderFile->uSize > SFS_RESERVED_SECTORS * SECTOR_SIZE || pLoaderFile->uSize % SECTOR_SIZE != 0
		|| ((SUPERBLOCK *)pLoader)->uBootSignature != SFS_BOOT_SIGNATURE)
	{
		FailBuild("The boot loader is not valid.");
	}
	const ImageItem *pEfiFile = pFiles->GetFile(EFI_FILE);
	if(pEfiFile->uSize > SFS_EFI_SECTORS * SECTOR_SIZE)
	{
		FailBuild("The partition for UEFI is too large.");
	}
	byte *pEfi = pEfiFile->Load();

	UsbImage Usb(pFiles, uMegabytes);
	Usb.PlaceFiles();
	ImageWriter Writer(Path);
	Usb.Write(&Writer, pLoader, pLoaderFile->uSize, pEfi, pEfiFile->uSize);
	Writer.Finish((ui64)Usb.uDiskSectors * SECTOR_SIZE);
	printf("  %u MB, blocks of %u bytes, %llu KB used.\n", Usb.uDiskSectors / SECTORS_PER_MB, Usb.uBlockSize,
		(ui64)(Usb.uNextBlock - Usb.uRootBlock) * Usb.uBlockSize / 1024);
}

//Chooses the layout, like BuildSuperBlock() in SimpleFileSystem.cpp.
UsbImage::UsbImage(ImageFiles *pFiles, uint uMegabytes)
{
	this->pFiles = pFiles;
	const ui64 uWanted = (ui64)uMegabytes * SECTORS_PER_MB;
	this->uDiskSectors = (uWanted < MAX_SECTORS) ? (uint)uWanted : MAX_SECTORS;
	this->uSectors = (this->uDiskSectors >= SFS_EFI_MIN_DISK) ? this->uDiskSectors - SFS_EFI_SECTORS : this->uDiskSectors;
	const uint uSize = this->uSectors / SECTORS_PER_MB;
	this->uBlockSize = (uSize > 3072) ? 8192 : (uSize > 100) ? 4096 : (uSize > 10) ? 2048 : 1024;
	const uint uSectorsPerBlock = this->uBlockSize / SECTOR_SIZE;
	this->uTotalBlocks = this->uSectors / uSectorsPerBlock;
	this->uMapStart = SFS_RESERVED_SECTORS / uSectorsPerBlock;
	this->uMapBlocks = DivideUp(this->uTotalBlocks * sizeof(uint), this->uBlockSize);
	this->uRootBlock = this->uMapStart + this->uMapBlocks;
	this->uNextBlock = this->uRootBlock;

	//As the formatter writes it. The end of the last map block can be past the end of the disk.
	const uint uEntries = this->uMapBlocks * this->uBlockSize / sizeof(uint);
	this->pMap = (uint *)calloc(uEntries, sizeof(uint));
	if(!this->pMap)
	{
		FailBuild("There is not enough memory.");
	}
	for(uint uBlock = 0; uBlock < uEntries; uBlock++)
	{
		this->pMap[uBlock] = (uBlock < this->uRootBlock || uBlock >= this->uTotalBlocks) ? SFSMAP_RESERVED : SFSMAP_FREE;
	}
}

//Gives everything its blocks, one after the other: each directory, then its files. The root comes first, so it gets the block that the superblock says.
//	Empty files have no blocks.
void UsbImage::PlaceFiles(void)
{
	for(uint uDirectory = 0; uDirectory < this->pFiles->Directories.Count(); uDirectory++)
	{
		ImageItem *pDirectory = this->pFiles->Directories[uDirectory];
		uint uBlocks = DivideUp(pDirectory->Items.Count() * sizeof(INDEXENTRY), this->uBlockSize);
		uBlocks = uBlocks ? uBlocks : 1;
		pDirectory->uSize = uBlocks * this->uBlockSize;
		pDirectory->uStart = this->UseBlocks(uBlocks);
		for(uint uItem = 0; uItem < pDirectory->Items.Count(); uItem++)
		{
			ImageItem *pItem = pDirectory->Items[uItem];
			if(!pItem->bDirectory)
			{
				pItem->uStart = this->UseBlocks(DivideUp(pItem->uSize, this->uBlockSize));
			}
		}
	}
}

//Chains the next free blocks together in the map. Returns the first one.
uint UsbImage::UseBlocks(uint uCount)
{
	if(!uCount)
	{
		return 0;
	}
	if(uCount > this->uTotalBlocks - this->uNextBlock)
	{
		FailBuild("The files do not fit on %u MB, make the image larger.", this->uDiskSectors / SECTORS_PER_MB);
	}
	const uint uFirst = this->uNextBlock;
	for(uint uBlock = uFirst; uBlock < uFirst + uCount - 1; uBlock++)
	{
		this->pMap[uBlock] = uBlock + 1;
	}
	this->pMap[uFirst + uCount - 1] = SFSMAP_END;
	this->uNextBlock = uFirst + uCount;
	return uFirst;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void BuildEntry(const ImageItem *pItem, INDEXENTRY *pOut)
{
	if(pItem->DisplayName.Length() >= FILE_MAX_NAME)
	{
		FailBuild("The name is too long: %s", pItem->Path.Text());
	}
	strcpy(pOut->sName, pItem->DisplayName.Text());
	pOut->uAttributes = FILEATTRIB_USED | (pItem->bDirectory ? FILEATTRIB_DIRECTORY : 0);
	pOut->uFirstBlock = pItem->uStart;
	pOut->uSize = pItem->bDirectory ? 0 : pItem->uSize;
	pOut->Created.uYear = 2000;
	pOut->Created.uMonth = 1;
	pOut->Created.uDay = 1;
	pOut->Modified = pOut->Created;
}

void UsbImage::WriteBlocks(ImageWriter *pWriter, uint uBlock, const void *pData, uint uBytes)
{
	if(uBytes)
	{
		pWriter->WriteAt((ui64)uBlock * this->uBlockSize, pData, uBytes);
	}
}

void UsbImage::Write(ImageWriter *pWriter, const byte *pLoader, uint uLoaderBytes, const byte *pEfi, uint uEfiBytes)
{
	SUPERBLOCK SuperBlock;
	this->BuildSuperBlock(pLoader, &SuperBlock);
	pWriter->WriteAt(0, &SuperBlock, sizeof(SuperBlock));
	pWriter->WriteAt(SECTOR_SIZE, pLoader + SECTOR_SIZE, uLoaderBytes - SECTOR_SIZE); //The first sector of it is in the superblock.
	this->WriteBlocks(pWriter, this->uMapStart, this->pMap, this->uMapBlocks * this->uBlockSize);

	//In the order of PlaceFiles().
	for(uint uDirectory = 0; uDirectory < this->pFiles->Directories.Count(); uDirectory++)
	{
		const ImageItem *pDirectory = this->pFiles->Directories[uDirectory];
		INDEXENTRY *pEntries = (INDEXENTRY *)calloc(pDirectory->uSize, 1);
		if(!pEntries)
		{
			FailBuild("There is not enough memory.");
		}
		for(uint uItem = 0; uItem < pDirectory->Items.Count(); uItem++)
		{
			BuildEntry(pDirectory->Items[uItem], &pEntries[uItem]);
		}
		this->WriteBlocks(pWriter, pDirectory->uStart, pEntries, pDirectory->uSize);
		free(pEntries);
		for(uint uItem = 0; uItem < pDirectory->Items.Count(); uItem++)
		{
			const ImageItem *pItem = pDirectory->Items[uItem];
			if(!pItem->bDirectory && pItem->uSize)
			{
				byte *pData = pItem->Load();
				this->WriteBlocks(pWriter, pItem->uStart, pData, pItem->uSize);
				free(pData);
			}
		}
	}
	if(this->uSectors < this->uDiskSectors)
	{
		pWriter->WriteAt((ui64)this->uSectors * SECTOR_SIZE, pEfi, uEfiBytes);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Head, sector and cylinder, as the partition table needs them. BIOSes pretend that disks have 255 heads and 63 sectors. Past 1023 cylinders, the sector
//	numbers in the entry are what counts.
static void WriteOldAddress(byte *pOut, uint uSector)
{
	const uint uCylinder = uSector / (255 * 63);
	if(uCylinder > 1023)
	{
		pOut[0] = 254;
		pOut[1] = 0xFF;
		pOut[2] = 0xFF;
		return;
	}
	pOut[0] = (byte)(uSector / 63 % 255);
	pOut[1] = (byte)((uSector % 63 + 1) | (uCylinder >> 8 << 6));
	pOut[2] = (byte)uCylinder;
}

static void WritePartition(byte *pOut, bool bActive, byte uType, uint uStart, uint uCount)
{
	pOut[0] = bActive ? 0x80 : 0;
	WriteOldAddress(pOut + 1, uStart);
	pOut[4] = uType;
	WriteOldAddress(pOut + 5, uStart + uCount - 1);
	Put32(pOut + 8, uStart);
	Put32(pOut + 12, uCount);
}

//With the code of the first sector of the loader.
void UsbImage::BuildSuperBlock(const byte *pLoader, SUPERBLOCK *pOut)
{
	SHA1_CTX Hash;
	SHA1Init(&Hash);
	for(uint uFile = 0; uFile < this->pFiles->AllFiles.Count(); uFile++)
	{
		const ImageItem *pFile = this->pFiles->AllFiles[uFile];
		byte *pData = pFile->Load();
		SHA1Update(&Hash, (const byte *)pFile->Path.Text(), pFile->Path.Length());
		SHA1Update(&Hash, pData, pFile->uSize);
		free(pData);
	}
	byte Result[20];
	SHA1Final(Result, &Hash);

	memset(pOut, 0, sizeof(SUPERBLOCK));
	memcpy(pOut->uBootCode, pLoader, sizeof(pOut->uBootCode));
	pOut->uMapBlocks = this->uMapBlocks;
	pOut->uRootBlock = this->uRootBlock;
	pOut->uMagicNumber = SFS_MAGICNUMBER;
	pOut->uVersion = SFS_CURRENTVERSION;
	pOut->uTotalBlocks = this->uTotalBlocks;
	pOut->uStartingBlock = this->uMapStart;
	pOut->uBlockSize = (ushort)this->uBlockSize;
	pOut->uSectorsPerBlock = (ushort)(this->uBlockSize / SECTOR_SIZE);
	pOut->uUID = Get32(Result);
	memcpy(pOut->sSignature, SFS_SIGNATURE, strlen(SFS_SIGNATURE));

	//One active partition over the Simple File System makes BIOSes start a USB stick as a hard disk. UEFI looks for the other one.
	WritePartition(pOut->uPartitionTable, true, SFS_PARTITION_TYPE, 1, this->uSectors - 1);
	if(this->uSectors < this->uDiskSectors)
	{
		WritePartition(pOut->uPartitionTable + 16, false, EFI_PARTITION_TYPE, this->uSectors, this->uDiskSectors - this->uSectors);
	}
	pOut->uBootSignature = SFS_BOOT_SIGNATURE;

	//The sum of all 256 words, with the checksum itself as 0.
	ushort uChecksum = 0;
	for(uint uWord = 0; uWord < SECTOR_SIZE / sizeof(ushort); uWord++)
	{
		uChecksum = (ushort)(uChecksum + ((const ushort *)pOut)[uWord]);
	}
	pOut->uChecksum = uChecksum;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

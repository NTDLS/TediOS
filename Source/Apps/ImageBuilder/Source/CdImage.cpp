////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CDIMAGE_CPP_
#define _CDIMAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See CdImage.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "CdImage.h"
#include "FatImage.h"

#define CD_SECTOR			2048
#define VOLUME_NAME			"TEDIOS"
#define BOOT_FILE			"boot\\cdboot.bin"
#define EFI_LOADER_FILE		"boot\\bootx64.efi"

//Sectors 0 - 15 are not used.
#define VOLUME_SECTOR		16
#define BOOTRECORD_SECTOR	17
#define END_SECTOR			18
#define CATALOG_SECTOR		19
#define LITTLETABLE_SECTOR	20		//The other table comes after it, and then the directories.

//The list of files in the header of the boot loader, see Loader.asm.
#define KERNEL_START		0x100000
#define MEMORY_LIMIT		0x400000	//BASE_MEMORY_ADDRESS in MemoryManager.h, the kernel uses the memory from there up.
#define PAGE_SIZE			4096
#define LOADER_HEADER		8
#define LOADER_ENTRY		64
#define LOADER_NAME			56

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CdImage::Create(const String &Path, const List<String> &Sources)
{
	CdImage Cd(new ImageFiles(Sources, true));
	List<ImageItem *> Loaded;
	Loaded.Add(Cd.pFiles->GetFile(KERNEL_FILE));
	for(uint uFile = 0; uFile < BOOT_FILES; uFile++)
	{
		Loaded.Add(Cd.pFiles->GetFile(BootFiles[uFile]));
	}
	Cd.pEfi = FatImage::CreateForCd(Cd.pFiles->GetFile(EFI_LOADER_FILE), Loaded, &Cd.uEfiBytes);
	Cd.uTableSectors = DivideUp(Cd.WritePathTable(NULL, false), CD_SECTOR);
	Cd.uEfiSector = Cd.PlaceFiles();
	Cd.uSectorCount = Cd.uEfiSector + DivideUp(Cd.uEfiBytes, CD_SECTOR);
	byte *pBoot = Cd.GetBootFile(Loaded);

	byte *pTable = (byte *)calloc(2 * Cd.uTableSectors, CD_SECTOR);
	if(!pTable)
	{
		FailBuild("There is not enough memory.");
	}
	const uint uTableBytes = Cd.WritePathTable(pTable, false);
	(void)Cd.WritePathTable(pTable + Cd.uTableSectors * CD_SECTOR, true);

	ImageWriter Writer(Path);
	Cd.WriteVolume(&Writer, uTableBytes);
	Cd.WriteBootRecord(&Writer);
	Writer.WriteAt(LITTLETABLE_SECTOR * CD_SECTOR, pTable, 2 * Cd.uTableSectors * CD_SECTOR);
	free(pTable);
	for(uint uDirectory = 0; uDirectory < Cd.pFiles->Directories.Count(); uDirectory++)
	{
		const ImageItem *pDirectory = Cd.pFiles->Directories[uDirectory];
		uint uBytes;
		byte *pData = Cd.GetDirectoryData(pDirectory, &uBytes);
		Writer.WriteAt((ui64)pDirectory->uStart * CD_SECTOR, pData, uBytes);
		free(pData);
	}
	for(uint uFile = 0; uFile < Cd.pFiles->AllFiles.Count(); uFile++)
	{
		const ImageItem *pFile = Cd.pFiles->AllFiles[uFile];
		byte *pData = (pFile == Cd.pBootFile) ? pBoot : pFile->Load();
		Writer.WriteAt((ui64)pFile->uStart * CD_SECTOR, pData, pFile->uSize);
		free(pData);
	}
	Writer.WriteAt((ui64)Cd.uEfiSector * CD_SECTOR, Cd.pEfi, Cd.uEfiBytes);
	Writer.Finish((ui64)Cd.uSectorCount * CD_SECTOR);
}

CdImage::CdImage(ImageFiles *pFiles)
{
	this->pFiles = pFiles;
	this->pBootFile = pFiles->GetFile(BOOT_FILE);
	this->pEfi = NULL;
	this->uEfiBytes = 0;
	this->uEfiSector = 0;
	this->uSectorCount = 0;
}

//Gives every directory and then every file its sectors. Returns the next free one.
uint CdImage::PlaceFiles(void)
{
	uint uNext = LITTLETABLE_SECTOR + 2 * this->uTableSectors;
	for(uint uDirectory = 0; uDirectory < this->pFiles->Directories.Count(); uDirectory++)
	{
		//What is in it does not matter yet, only how large it is.
		ImageItem *pDirectory = this->pFiles->Directories[uDirectory];
		free(this->GetDirectoryData(pDirectory, &pDirectory->uSize));
		pDirectory->uStart = uNext;
		uNext += DivideUp(pDirectory->uSize, CD_SECTOR);
	}
	for(uint uFile = 0; uFile < this->pFiles->AllFiles.Count(); uFile++)
	{
		this->pFiles->AllFiles[uFile]->uStart = uNext;
		uNext += DivideUp(this->pFiles->AllFiles[uFile]->uSize, CD_SECTOR);
	}
	return uNext;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//ISO 9660 stores most numbers twice, once in each byte order.

static void PutBig16(byte *pOut, uint uValue)
{
	pOut[0] = (byte)(uValue >> 8);
	pOut[1] = (byte)uValue;
}

static void PutBig32(byte *pOut, uint uValue)
{
	PutBig16(pOut, uValue >> 16);
	PutBig16(pOut + 2, uValue & 0xFFFF);
}

static void PutBoth16(byte *pOut, uint uValue)
{
	Put16(pOut, uValue);
	PutBig16(pOut + 2, uValue);
}

static void PutBoth32(byte *pOut, uint uValue)
{
	Put32(pOut, uValue);
	PutBig32(pOut + 4, uValue);
}

//Text with spaces up to a fixed length.
static void PutText(byte *pOut, const char *sText, uint uLength)
{
	memset(pOut, ' ', uLength);
	memcpy(pOut, sText, strlen(sText));
}

static void WriteDescriptor(byte *pSector, byte uType)
{
	pSector[0] = uType;
	PutText(pSector + 1, "CD001", 5);
	pSector[6] = 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An entry in a directory. Returns its length.
static uint WriteRecord(byte *pOut, const char *pName, uint uNameLength, uint uSector, uint uSize, bool bDirectory)
{
	const uint uLength = (33 + uNameLength + 1) / 2 * 2;
	memset(pOut, 0, uLength);
	pOut[0] = (byte)uLength;
	PutBoth32(pOut + 2, uSector);
	PutBoth32(pOut + 10, uSize);
	pOut[18] = 100; //The date: 2000-01-01.
	pOut[19] = 1;
	pOut[20] = 1;
	pOut[25] = bDirectory ? 2 : 0;
	PutBoth16(pOut + 28, 1);
	pOut[32] = (byte)uNameLength;
	memcpy(pOut + 33, pName, uNameLength);
	return uLength;
}

//The entries of a directory, in whole sectors. An entry must not cross the end of a sector.
byte *CdImage::GetDirectoryData(const ImageItem *pDirectory, uint *pBytes)
{
	//The longest entry has less than 256 bytes, and at most one less than that is lost at the end of a sector.
	byte *pData = (byte *)calloc((pDirectory->Items.Count() / 7 + 2), CD_SECTOR);
	if(!pData)
	{
		FailBuild("There is not enough memory.");
	}
	//A name of 0 is the directory itself, and 1 the directory that contains it.
	const ImageItem *pParent = pDirectory->pParent ? pDirectory->pParent : pDirectory;
	uint uUsed = WriteRecord(pData, "\0", 1, pDirectory->uStart, pDirectory->uSize, true);
	uUsed += WriteRecord(pData + uUsed, "\1", 1, pParent->uStart, pParent->uSize, true);
	for(uint uItem = 0; uItem < pDirectory->Items.Count(); uItem++)
	{
		const ImageItem *pItem = pDirectory->Items[uItem];
		String Name = pItem->DisplayName;
		if(!pItem->bDirectory) //The standard wants a dot and a version in every file name.
		{
			Name += (IndexOf(Name.Text(), '.') >= 0) ? ";1" : ".;1";
		}
		byte Record[256];
		const uint uLength = WriteRecord(Record, Name.Text(), Name.Length(), pItem->uStart, pItem->uSize, pItem->bDirectory);
		const uint uLeft = CD_SECTOR - uUsed % CD_SECTOR;
		uUsed += (uLength > uLeft) ? uLeft : 0;
		memcpy(pData + uUsed, Record, uLength);
		uUsed += uLength;
	}
	*pBytes = DivideUp(uUsed, CD_SECTOR) * CD_SECTOR;
	return pData;
}

//The list of all directories, in one of the byte orders. Returns its size.
uint CdImage::WritePathTable(byte *pOut, bool bBig)
{
	uint uUsed = 0;
	for(uint uDirectory = 0; uDirectory < this->pFiles->Directories.Count(); uDirectory++)
	{
		const ImageItem *pDirectory = this->pFiles->Directories[uDirectory];
		const uint uParent = pDirectory->pParent ? pDirectory->pParent->uNumber : pDirectory->uNumber;
		const uint uLength = pDirectory->pParent ? pDirectory->DisplayName.Length() : 1; //The root has a 0.
		const uint uBytes = 8 + (uLength + 1) / 2 * 2;
		if(!pOut)
		{
			uUsed += uBytes;
			continue;
		}
		byte *pEntry = pOut + uUsed;
		pEntry[0] = (byte)uLength;
		if(bBig)
		{
			PutBig32(pEntry + 2, pDirectory->uStart);
			PutBig16(pEntry + 6, uParent);
		}
		else{
			Put32(pEntry + 2, pDirectory->uStart);
			Put16(pEntry + 6, uParent);
		}
		memcpy(pEntry + 8, pDirectory->DisplayName.Text(), uLength);
		uUsed += uBytes;
	}
	return uUsed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The primary volume descriptor.
void CdImage::WriteVolume(ImageWriter *pWriter, uint uTableBytes)
{
	const ImageItem *pRoot = this->pFiles->Directories[0];
	byte Volume[CD_SECTOR];
	memset(Volume, 0, sizeof(Volume));
	WriteDescriptor(Volume, 1);
	PutText(Volume + 8, "", 32);
	PutText(Volume + 40, VOLUME_NAME, 32);
	PutBoth32(Volume + 80, this->uSectorCount);
	PutBoth16(Volume + 120, 1);
	PutBoth16(Volume + 124, 1);
	PutBoth16(Volume + 128, CD_SECTOR);
	PutBoth32(Volume + 132, uTableBytes);
	Put32(Volume + 140, LITTLETABLE_SECTOR);
	PutBig32(Volume + 148, LITTLETABLE_SECTOR + this->uTableSectors);
	(void)WriteRecord(Volume + 156, "\0", 1, pRoot->uStart, pRoot->uSize, true);
	PutText(Volume + 190, "", 623); //Publisher, copyright and so on.
	for(uint uDate = 0; uDate < 4; uDate++)
	{
		memset(Volume + 813 + uDate * 17, '0', 16); //Not set.
	}
	Volume[881] = 1;
	pWriter->WriteAt(VOLUME_SECTOR * CD_SECTOR, Volume, CD_SECTOR);
}

//The boot record, which points to the boot catalog, which points to the boot file and the partition for UEFI. The end of the descriptors is between them.
void CdImage::WriteBootRecord(ImageWriter *pWriter)
{
	byte Sector[CD_SECTOR];
	memset(Sector, 0, sizeof(Sector));
	WriteDescriptor(Sector, 0);
	PutText(Sector + 7, "EL TORITO SPECIFICATION", 23);
	Put32(Sector + 71, CATALOG_SECTOR);
	pWriter->WriteAt(BOOTRECORD_SECTOR * CD_SECTOR, Sector, CD_SECTOR);

	memset(Sector, 0, sizeof(Sector));
	WriteDescriptor(Sector, 255);
	pWriter->WriteAt(END_SECTOR * CD_SECTOR, Sector, CD_SECTOR);

	//The words of the first entry must add up to 0.
	memset(Sector, 0, sizeof(Sector));
	Sector[0] = 1;
	Put32(Sector + 28, 0xAA5555AA);
	Sector[32] = 0x88;			//Bootable, without pretending to be another disk.
	Put16(Sector + 38, 4);		//Load 4 * 512 bytes.
	Put32(Sector + 40, this->pBootFile->uStart);

	//The last section, with one entry, for UEFI.
	Sector[64] = 0x91;
	Sector[65] = 0xEF;
	Put16(Sector + 66, 1);
	Sector[96] = 0x88;
	Put16(Sector + 102, this->uEfiBytes / 512);
	Put32(Sector + 104, this->uEfiSector);
	pWriter->WriteAt(CATALOG_SECTOR * CD_SECTOR, Sector, CD_SECTOR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds 4 letters that are at a multiple of 4, with at least 4 bytes after them.
static uint FindText(const byte *pData, uint uBytes, const char *sText, const char *sError)
{
	for(uint uOffset = 0; uOffset + 8 <= uBytes; uOffset += 4)
	{
		if(memcmp((void *)(pData + uOffset), (void *)sText, 4) == 0)
		{
			return uOffset;
		}
	}
	FailBuild("%s", sError);
}

static ui64 RoundUp(ui64 uAddress)
{
	return (uAddress + PAGE_SIZE - 1) / PAGE_SIZE * PAGE_SIZE;
}

//The loader puts the files after the memory of the kernel, each at the start of a page. Like it, this checks that they end below MEMORY_LIMIT.
static void CheckMemory(const List<ImageItem *> &Loaded)
{
	//The header of the kernel (see Start.asm) says where its memory ends.
	const char *sNotValid = "The header of the kernel is not valid.";
	byte *pKernel = Loaded[0]->Load();
	ui64 uEnd = Get32(pKernel + FindText(pKernel, (Loaded[0]->uSize < 68) ? Loaded[0]->uSize : 68, "KRNL", sNotValid) + 4);
	free(pKernel);
	if(uEnd < KERNEL_START || uEnd > MEMORY_LIMIT)
	{
		FailBuild("%s", sNotValid);
	}
	uEnd = RoundUp(uEnd);
	for(uint uFile = 1; uFile < Loaded.Count(); uFile++)
	{
		uEnd = RoundUp(uEnd + Loaded[uFile]->uSize);
	}
	if(uEnd > MEMORY_LIMIT)
	{
		FailBuild("The files that the loader loads are %llu bytes too large for the memory below 4 MB.", uEnd - MEMORY_LIMIT);
	}
}

//The boot file, with the list of files that it loads: it reads them by sector, it does not know ISO 9660. And with the boot information table, see
//	CDBoot.asm.
byte *CdImage::GetBootFile(const List<ImageItem *> &Loaded)
{
	CheckMemory(Loaded);
	const uint uSize = this->pBootFile->uSize;
	byte *pData = this->pBootFile->Load();
	byte *pHeader = pData + FindText(pData, uSize, "TLDR", "The loader was not found in the boot file.");
	Put16(pHeader + 4, CD_SECTOR);
	Put16(pHeader + 6, Loaded.Count());
	for(uint uFile = 0; uFile < Loaded.Count(); uFile++)
	{
		byte *pEntry = pHeader + LOADER_HEADER + uFile * LOADER_ENTRY;
		const String &Path = Loaded[uFile]->Path;
		if(Path.Length() >= LOADER_NAME)
		{
			FailBuild("The name is too long for the loader: %s", Path.Text());
		}
		Put32(pEntry, Loaded[uFile]->uStart);
		Put32(pEntry + 4, Loaded[uFile]->uSize);
		for(uint uChar = 0; uChar < Path.Length(); uChar++)
		{
			pEntry[8 + uChar] = (Path.Text()[uChar] == '\\') ? '/' : Path.Text()[uChar];
		}
	}

	uint uChecksum = 0;
	for(uint uOffset = 64; uOffset < uSize; uOffset += 4)
	{
		uint uWord = 0;
		memcpy(&uWord, pData + uOffset, (uSize - uOffset < 4) ? uSize - uOffset : 4);
		uChecksum += uWord;
	}
	Put32(pData + 8, VOLUME_SECTOR);
	Put32(pData + 12, this->pBootFile->uStart);
	Put32(pData + 16, uSize);
	Put32(pData + 20, uChecksum);
	return pData;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

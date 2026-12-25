////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The boot loader for PCs with UEFI, \EFI\BOOT\BOOTX64.EFI on the partition that the firmware reads. For a BIOS there is Loader.asm, which
        does the same. It:
        1. Finds the kernel and the files for disk X:, see LoadFiles().
        2. Chooses the size of the screen, and asks for all that the kernel can not ask anymore, see BOOTEFI in BootInfo.h.
        3. Ends the firmware (ExitBootServices), and starts the kernel at 1 MB, see Handover in EfiStart.asm.

    The code works at any address, but data does not: a table with pointers in it, like an array of texts, would have wrong ones. The linker
        only notices some of that, see EfiLoader.ld. So all texts are used right where they are written.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Efi.h"

#include "../../Source/Apps/Kernel/Source/Core/BootInfo.h"
#include "../../Source/Common/SFSFormat.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PAGE_SIZE			4096u
#define SECTOR_BYTES		512u
#define KERNEL_ADDRESS		0x100000u
#define KERNEL_MAGIC		0x4C4E524Bu		//"KRNL", in the header of the kernel, see Start.asm.
#define MEMORY_LIMIT		0x400000u		//BASE_MEMORY_ADDRESS in MemoryManager.h, the kernel uses the memory from there up.
#define INFO_ADDRESS		0x1000u			//Where Loader.asm puts it too.
#define LOW_END				0xA000u			//The start code of the other CPUs is below it, see Smp.cpp.
#define ALLOCATE_LIMIT		0xFFFFFFFFull
#define EXIT_TRIES			8

#define MIN_WIDTH			1024u			//The desktop is made for this size.
#define MIN_HEIGHT			768u
#define MAX_SCREEN_BYTES	(64u * 1024u * 1024u)	//DEVICE_MAX_BYTES in Paging.H.

#define MAP_BYTES			65536u			//For the memory map of UEFI.
#define READ_BYTES			65536u			//As much of a disk as is read at once.
#define STACK_BYTES			2048u
#define MAX_HANDLES			256u

typedef struct _tag_Efi_Handover {	//The same as in EfiStart.asm. All addresses are below 4 GB, and sizes are in units of 4 bytes.
	uint uInfo;
	uint uInfoTo;
	uint uInfoSize;
	uint uKernel;
	uint uKernelTo;
	uint uKernelSize;
} EFIHANDOVER;

typedef struct _tag_Info_Pages {	//What goes to INFO_ADDRESS.
	BOOTINFO Info;
	BOOTEFI Efi;
} INFOPAGES;

//In EfiStart.asm. Without "hidden", the compiler takes their addresses from a table (GOT), where they would be wrong.
extern "C" __attribute__((visibility("hidden"))) void Handover(void);
extern "C" __attribute__((visibility("hidden"))) void HandoverEnd(void);

static EFISYSTEMTABLE *gSystem;
static EFIBOOTSERVICES *gBoot;
static byte *gImage;				//What goes to KERNEL_ADDRESS and after it, up to MEMORY_LIMIT.
static uint gImageBytes;
static INFOPAGES *gInfo;
static byte *gReadBuffer;
static EFIHANDLE gHandles[MAX_HANDLES];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Print(const char *sText)
{
	ushort sWide[128];
	uint uLength = 0;
	while(sText[uLength] && uLength < 127)
	{
		sWide[uLength] = (byte)sText[uLength];
		uLength++;
	}
	sWide[uLength] = 0;
	if(gSystem->pOutput)
	{
		(void)gSystem->pOutput->OutputString(gSystem->pOutput, sWide);
	}
}

//Always returns false.
static bool Fail(const char *sText)
{
	Print("\r\n");
	Print(sText);
	Print("\r\n");
	return false;
}

//The compiler also calls these on its own.
extern "C" void *memcpy(void *pOut, const void *pIn, size_t uBytes)
{
	for(size_t uByte = 0; uByte < uBytes; uByte++)
	{
		((byte *)pOut)[uByte] = ((const byte *)pIn)[uByte];
	}
	return pOut;
}

extern "C" void *memset(void *pOut, int iValue, size_t uBytes)
{
	for(size_t uByte = 0; uByte < uBytes; uByte++)
	{
		((byte *)pOut)[uByte] = (byte)iValue;
	}
	return pOut;
}

static bool SameBytes(const void *pFirst, const void *pSecond, uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		if(((const byte *)pFirst)[uByte] != ((const byte *)pSecond)[uByte])
		{
			return false;
		}
	}
	return true;
}

//Zeroed memory below 4 GB, where Handover copies nothing to. NULL if there is none.
static byte *Allocate(uint uBytes, uint uType)
{
	const uint uPages = (uBytes + PAGE_SIZE - 1) / PAGE_SIZE;
	ui64 uAddress = ALLOCATE_LIMIT;
	if(gBoot->AllocatePages(EFI_ALLOCATE_BELOW, uType, uPages, &uAddress) || uAddress < MEMORY_LIMIT)
	{
		(void)Fail("There is not enough memory below 4 GB.");
		return NULL;
	}
	memset((void *)uAddress, 0, uPages * PAGE_SIZE);
	return (byte *)uAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The end of a path is zero or a "/".
static bool IsEnd(char cChar)
{
	return !cChar || cChar == '/';
}

//Makes room for a file at the start of a page, and adds it to BOOTINFO. The kernel is not in there: it is the first one, and the others go
//	after its memory. Returns where to read it to, or NULL.
static byte *AddFile(const char *sPath, ui64 uBytes)
{
	const bool bKernel = (gImageBytes == 0);
	if(uBytes > MEMORY_LIMIT - KERNEL_ADDRESS - gImageBytes)
	{
		(void)Fail("The files do not fit in the memory below 4 MB.");
		return NULL;
	}
	byte *pTarget = gImage + gImageBytes;
	if(!bKernel)
	{
		BOOTFILE *pFile = &gInfo->Info.Files[gInfo->Info.uFileCount++];
		pFile->uAddress = KERNEL_ADDRESS + gImageBytes;
		pFile->uSize = uBytes;
		for(uint uChar = 0; sPath[uChar] && uChar < BOOT_NAME_SIZE - 1; uChar++)
		{
			pFile->sName[uChar] = sPath[uChar];
		}
	}
	gImageBytes += (uBytes + PAGE_SIZE - 1) / PAGE_SIZE * PAGE_SIZE;
	return pTarget;
}

//After the kernel was read: its header says where its memory ends, which is after its file.
static bool CheckKernel(void)
{
	for(uint uOffset = 0; uOffset < 64; uOffset += 4)
	{
		const uint *pHeader = (const uint *)(gImage + uOffset);
		if(pHeader[0] == KERNEL_MAGIC && pHeader[1] >= KERNEL_ADDRESS + gImageBytes && pHeader[1] <= MEMORY_LIMIT)
		{
			gImageBytes = (pHeader[1] - KERNEL_ADDRESS + PAGE_SIZE - 1) / PAGE_SIZE * PAGE_SIZE;
			return true;
		}
	}
	return Fail("KERNEL.BIN is not a TediOS kernel.");
}

//The files that TediOS starts with, one after the other: the kernel and those for disk X:, the same as in Loader.asm. NULL after the last one.
static const char *FilePath(uint uFile)
{
	switch(uFile)
	{
		case 0: return "kernel.bin";
		case 1: return "apps/shell.bxe";
		case 2: return "system/libraries/tedios.bxl";
		default: return NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//From the partition that this loader is on, in the directory TEDIOS: like that on the CD. The firmware reads it.

//Opens the file with the name at the end of the path. NULL if it is not there.
static EFIFILE *OpenOnVolume(EFIFILE *pRoot, const char *sPath)
{
	ushort sWide[64];
	const char *sName = sPath;
	for(const char *sChar = sPath; *sChar; sChar++)
	{
		sName = (*sChar == '/') ? sChar + 1 : sName;
	}
	uint uLength = 0;
	for(const char *sChar = "\\TEDIOS\\"; *sChar; sChar++)
	{
		sWide[uLength++] = *sChar;
	}
	for(; *sName; sName++)
	{
		sWide[uLength++] = *sName;
	}
	sWide[uLength] = 0;

	EFIFILE *pFile = NULL;
	return pRoot->Open(pRoot, &pFile, sWide, EFI_FILE_READ, 0) ? NULL : pFile;
}

//False if they are not there. *pFailed is true if they are, but can not be read.
static bool LoadFromVolume(EFIHANDLE Device, bool *pFailed)
{
	const EFIGUID Guid = EFI_GUID_FILE_SYSTEM;
	EFIFILESYSTEM *pFileSystem = NULL;
	EFIFILE *pRoot = NULL;
	if(gBoot->HandleProtocol(Device, &Guid, (void **)&pFileSystem) || pFileSystem->OpenVolume(pFileSystem, &pRoot))
	{
		return false;
	}
	for(uint uFile = 0; FilePath(uFile); uFile++)
	{
		EFIFILE *pFile = OpenOnVolume(pRoot, FilePath(uFile));
		if(!pFile)
		{
			*pFailed = uFile > 0;
			return uFile > 0 ? Fail("A file is missing next to the boot loader.") : false;
		}

		//To the buffer first, until there is nothing more: that tells the size.
		byte *pTarget = NULL;
		const uint uStart = gImageBytes;
		uint uSize = 0;
		uintptr_t uRead;
		do
		{
			uRead = MEMORY_LIMIT - KERNEL_ADDRESS - uStart - uSize;
			uRead = (uRead < READ_BYTES) ? uRead : READ_BYTES;
			if(!uRead || pFile->Read(pFile, &uRead, gReadBuffer))
			{
				*pFailed = true;
				return Fail("A file could not be read, or is too large.");
			}
			memcpy(gImage + uStart + uSize, gReadBuffer, uRead);
			uSize += uRead;
		}
		while(uRead);
		(void)pFile->Close(pFile);

		pTarget = AddFile(FilePath(uFile), uSize);
		if(!pTarget || (uFile == 0 && !CheckKernel()))
		{
			*pFailed = true;
			return false;
		}
		Print(".");
	}
	gInfo->Info.uBootDrive = BOOT_DRIVE_FIRST_CD; //Only a CD is like that.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//From a disk with the Simple File System. The loader is on a small partition at its end.

typedef struct _tag_Sfs_Disk {
	EFIBLOCKIO *pBlockIo;
	SUPERBLOCK SB;
	uint uMapSector;				//The one that is in uMap.
	uint uMap[SECTOR_BYTES / sizeof(uint)];
	byte Directory[SFS_MAX_BLOCK_SIZE];
} SFSDISK;

static SFSDISK gDisk;

//At most READ_BYTES, through the buffer: the firmware can want a certain alignment.
static bool ReadSectors(uint uSector, uint uBytes, void *pOut)
{
	EFIBLOCKIO *pBlockIo = gDisk.pBlockIo;
	const uint uWhole = (uBytes + SECTOR_BYTES - 1) / SECTOR_BYTES * SECTOR_BYTES;
	for(uint uTry = 0; uTry < 3; uTry++)
	{
		if(!pBlockIo->ReadBlocks(pBlockIo, pBlockIo->pMedia->uMediaId, uSector, uWhole, gReadBuffer))
		{
			memcpy(pOut, gReadBuffer, uBytes);
			return true;
		}
	}
	return Fail("The boot disk could not be read.");
}

//Does the disk have the Simple File System? Fills in gDisk.
static bool OpenDisk(EFIBLOCKIO *pBlockIo)
{
	gDisk.pBlockIo = pBlockIo;
	gDisk.uMapSector = 0;
	if(!pBlockIo->pMedia->bPresent || pBlockIo->pMedia->bPartition || pBlockIo->pMedia->uBlockSize != SECTOR_BYTES
		|| pBlockIo->ReadBlocks(pBlockIo, pBlockIo->pMedia->uMediaId, 0, SECTOR_BYTES, gReadBuffer))
	{
		return false;
	}
	memcpy(&gDisk.SB, gReadBuffer, sizeof(gDisk.SB));
	const SUPERBLOCK *pSB = &gDisk.SB;
	return pSB->uMagicNumber == SFS_MAGICNUMBER && pSB->uVersion == SFS_CURRENTVERSION
		&& SameBytes(pSB->sSignature, SFS_SIGNATURE, sizeof(pSB->sSignature))
		&& pSB->uSectorsPerBlock >= 1 && pSB->uBlockSize == pSB->uSectorsPerBlock * SECTOR_BYTES && pSB->uBlockSize <= SFS_MAX_BLOCK_SIZE;
}

//The next block of a file, from the block map. SFSMAP_END after the last one, and also if the map is damaged.
static uint NextBlock(uint uBlock)
{
	const uint uSector = gDisk.SB.uStartingBlock * gDisk.SB.uSectorsPerBlock + uBlock / (SECTOR_BYTES / sizeof(uint));
	if(uSector != gDisk.uMapSector)
	{
		if(!ReadSectors(uSector, SECTOR_BYTES, gDisk.uMap))
		{
			return SFSMAP_END;
		}
		gDisk.uMapSector = uSector;
	}
	const uint uNext = gDisk.uMap[uBlock % (SECTOR_BYTES / sizeof(uint))];
	return (uNext && uNext < gDisk.SB.uTotalBlocks) ? uNext : SFSMAP_END;
}

//The case does not matter, and sPath is in lower case.
static bool IsName(const char *sName, const char *sPath)
{
	uint uChar = 0;
	for(; uChar < FILE_MAX_NAME && sName[uChar]; uChar++)
	{
		const char cChar = (sName[uChar] >= 'A' && sName[uChar] <= 'Z') ? sName[uChar] + ('a' - 'A') : sName[uChar];
		if(IsEnd(sPath[uChar]) || cChar != sPath[uChar])
		{
			return false;
		}
	}
	return IsEnd(sPath[uChar]);
}

//Finds a file by its path from the root. False if it is not there.
static bool FindFile(const char *sPath, INDEXENTRY *pOut)
{
	uint uDirectory = gDisk.SB.uRootBlock;
	for(;;)
	{
		bool bFound = false;
		uint uTries = 0; //A damaged directory can be a circle.
		for(uint uBlock = uDirectory; !bFound && uBlock < gDisk.SB.uTotalBlocks && uTries < 65536; uBlock = NextBlock(uBlock), uTries++)
		{
			if(!ReadSectors(uBlock * gDisk.SB.uSectorsPerBlock, gDisk.SB.uBlockSize, gDisk.Directory))
			{
				return false;
			}
			for(uint uEntry = 0; !bFound && uEntry < gDisk.SB.uBlockSize / sizeof(INDEXENTRY); uEntry++)
			{
				const INDEXENTRY *pEntry = (const INDEXENTRY *)gDisk.Directory + uEntry;
				if((pEntry->uAttributes & FILEATTRIB_USED) && IsName(pEntry->sName, sPath))
				{
					memcpy(pOut, pEntry, sizeof(INDEXENTRY));
					bFound = true;
				}
			}
		}
		if(!bFound)
		{
			return false;
		}
		while(!IsEnd(*sPath))
		{
			sPath++;
		}
		if(!*sPath)
		{
			return !(pOut->uAttributes & FILEATTRIB_DIRECTORY);
		}
		sPath++;
		uDirectory = pOut->uFirstBlock;
	}
}

static bool ReadFile(const INDEXENTRY *pEntry, byte *pOut)
{
	const uint uBlockSize = gDisk.SB.uBlockSize;
	uint uLeft = pEntry->uSize;
	uint uBlock = pEntry->uFirstBlock;
	while(uLeft)
	{
		if(uBlock >= gDisk.SB.uTotalBlocks)
		{
			return Fail("A file on this disk is damaged.");
		}
		//Blocks that are next to each other together.
		const uint uFirst = uBlock;
		uint uBytes = 0;
		do
		{
			uBytes += uBlockSize;
			uBlock = NextBlock(uBlock);
		}
		while(uBytes < uLeft && uBytes < READ_BYTES && uBlock == uFirst + uBytes / uBlockSize);
		uBytes = (uBytes < uLeft) ? uBytes : uLeft;
		if(!ReadSectors(uFirst * gDisk.SB.uSectorsPerBlock, uBytes, pOut))
		{
			return false;
		}
		pOut += uBytes;
		uLeft -= uBytes;
	}
	return true;
}

//False if it is not such a disk, or has no kernel. *pFailed is true if it has, but can not be read.
static bool LoadFromDisk(EFIBLOCKIO *pBlockIo, bool *pFailed)
{
	INDEXENTRY Entry;
	if(!OpenDisk(pBlockIo) || !FindFile(FilePath(0), &Entry))
	{
		return false;
	}
	*pFailed = true;
	for(uint uFile = 0; FilePath(uFile); uFile++)
	{
		if(!FindFile(FilePath(uFile), &Entry))
		{
			(void)Fail("This file is not on the disk:");
			return Fail(FilePath(uFile));
		}
		byte *pTarget = AddFile(FilePath(uFile), Entry.uSize);
		if(!pTarget || !ReadFile(&Entry, pTarget) || (uFile == 0 && !CheckKernel()))
		{
			return false;
		}
		Print(".");
	}
	*pFailed = false;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint PathLength(const EFIDEVICEPATH *pNode)
{
	return pNode->uLength[0] | (pNode->uLength[1] << 8);
}

//Is one device behind the other, like a partition on its disk? So the path of the disk is the start of the other one.
static bool IsBehind(const EFIDEVICEPATH *pDisk, const EFIDEVICEPATH *pDevice)
{
	while(pDisk->uType != EFI_PATH_END)
	{
		const uint uLength = PathLength(pDisk);
		if(uLength < sizeof(EFIDEVICEPATH) || uLength != PathLength(pDevice) || !SameBytes(pDisk, pDevice, uLength))
		{
			return false;
		}
		pDisk = (const EFIDEVICEPATH *)((const byte *)pDisk + uLength);
		pDevice = (const EFIDEVICEPATH *)((const byte *)pDevice + uLength);
	}
	return true;
}

static bool IsOnUsb(const EFIDEVICEPATH *pDevice)
{
	while(pDevice && pDevice->uType != EFI_PATH_END && PathLength(pDevice) >= sizeof(EFIDEVICEPATH))
	{
		if(pDevice->uType == EFI_PATH_MESSAGING && pDevice->uSubType == EFI_PATH_USB)
		{
			return true;
		}
		pDevice = (const EFIDEVICEPATH *)((const byte *)pDevice + PathLength(pDevice));
	}
	return false;
}

/*
	Finds the kernel and the files for disk X:. They are next to this loader (on a CD), or on the disk that has the partition of the loader. If that
		one does not have them either, someone has copied the loader to another disk: any disk with TediOS will do then.
*/
static bool LoadFiles(EFIHANDLE Device)
{
	const EFIGUID PathGuid = EFI_GUID_DEVICE_PATH;
	const EFIGUID BlockGuid = EFI_GUID_BLOCK_IO;
	EFIDEVICEPATH *pLoaderPath = NULL;
	(void)gBoot->HandleProtocol(Device, &PathGuid, (void **)&pLoaderPath);

	bool bFailed = false;
	if(LoadFromVolume(Device, &bFailed) || bFailed)
	{
		return !bFailed;
	}

	uintptr_t uBytes = sizeof(gHandles);
	if(gBoot->LocateHandle(2, &BlockGuid, NULL, &uBytes, gHandles)) //2: all that have it.
	{
		uBytes = 0;
	}
	for(uint uPass = 0; uPass < 2; uPass++)
	{
		for(uint uHandle = 0; uHandle < uBytes / sizeof(EFIHANDLE); uHandle++)
		{
			EFIBLOCKIO *pBlockIo = NULL;
			EFIDEVICEPATH *pPath = NULL;
			if(gBoot->HandleProtocol(gHandles[uHandle], &BlockGuid, (void **)&pBlockIo)
				|| gBoot->HandleProtocol(gHandles[uHandle], &PathGuid, (void **)&pPath)
				|| (uPass == 0) != (pLoaderPath && IsBehind(pPath, pLoaderPath)))
			{
				continue;
			}
			if(LoadFromDisk(pBlockIo, &bFailed))
			{
				gInfo->Efi.uFlags = BOOTEFI_DISK | (IsOnUsb(pPath) ? BOOTEFI_USB : 0);
				gInfo->Efi.uDiskUid = gDisk.SB.uUID;
				return true;
			}
			if(bFailed)
			{
				return false;
			}
		}
	}
	return Fail("There is no disk with TediOS.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static EFIGRAPHICSMODEINFO *ModeInfo(EFIGRAPHICS *pGraphics, uint uMode)
{
	uintptr_t uBytes = 0;
	EFIGRAPHICSMODEINFO *pInfo = NULL;
	if(pGraphics->QueryMode(pGraphics, uMode, &uBytes, &pInfo) || !pInfo || pInfo->uPixelFormat > EFI_PIXEL_MASKS
		|| (ui64)pInfo->uPixelsPerLine * 4 * pInfo->uHeight > MAX_SCREEN_BYTES)
	{
		return NULL;
	}
	return pInfo;
}

//The best size for the screen: that of the monitor itself, then the one it has now if it is large enough, then the smallest one that is.
static uint ChooseMode(EFIGRAPHICS *pGraphics, EFIHANDLE Handle)
{
	uint uWidth = 0;
	uint uHeight = 0;
	const EFIGUID Guid = EFI_GUID_EDID_ACTIVE;
	EFIEDID *pEdid = NULL;
	if(!gBoot->HandleProtocol(Handle, &Guid, (void **)&pEdid) && pEdid && pEdid->uBytes >= 128 && pEdid->pData)
	{
		const byte *pTiming = pEdid->pData + 54; //The first one is the best one.
		uWidth = pTiming[2] | ((pTiming[4] & 0xF0) << 4);
		uHeight = pTiming[5] | ((pTiming[7] & 0xF0) << 4);
	}

	const uint uCurrent = pGraphics->pMode->uCurrent;
	const EFIGRAPHICSMODEINFO *pCurrent = ModeInfo(pGraphics, uCurrent);
	const bool bCurrentGood = pCurrent && pCurrent->uWidth >= MIN_WIDTH && pCurrent->uHeight >= MIN_HEIGHT;
	uint uBest = uCurrent;
	uint uBestPixels = 0;
	for(uint uMode = 0; uMode < pGraphics->pMode->uCount; uMode++)
	{
		const EFIGRAPHICSMODEINFO *pInfo = ModeInfo(pGraphics, uMode);
		if(!pInfo)
		{
			continue;
		}
		const bool bGood = pInfo->uWidth >= MIN_WIDTH && pInfo->uHeight >= MIN_HEIGHT;
		if(bGood && pInfo->uWidth == uWidth && pInfo->uHeight == uHeight)
		{
			return uMode;
		}
		const uint uPixels = pInfo->uWidth * pInfo->uHeight;
		if(!bCurrentGood && bGood && (!uBestPixels || uPixels < uBestPixels))
		{
			uBest = uMode;
			uBestPixels = uPixels;
		}
	}
	return uBest;
}

static void SetColor(uint uMask, BOOTCOLOR *pOut)
{
	while(uMask && !(uMask & 1))
	{
		uMask >>= 1;
		pOut->uPosition++;
	}
	while(uMask & 1)
	{
		uMask >>= 1;
		pOut->uBits++;
	}
}

//Without a screen, TediOS still works over the serial port.
static void PrepareScreen(BOOTEFI *pEfi)
{
	const EFIGUID Guid = EFI_GUID_GRAPHICS;
	EFIHANDLE Handle = gSystem->OutputHandle;
	EFIGRAPHICS *pGraphics = NULL;
	if(!Handle || gBoot->HandleProtocol(Handle, &Guid, (void **)&pGraphics))
	{
		uintptr_t uBytes = sizeof(gHandles);
		if(gBoot->LocateHandle(2, &Guid, NULL, &uBytes, gHandles) || uBytes < sizeof(EFIHANDLE)
			|| gBoot->HandleProtocol(gHandles[0], &Guid, (void **)&pGraphics))
		{
			return;
		}
		Handle = gHandles[0];
	}

	const uint uMode = ChooseMode(pGraphics, Handle);
	if(uMode != pGraphics->pMode->uCurrent)
	{
		(void)pGraphics->SetMode(pGraphics, uMode);
	}

	const EFIGRAPHICSMODE *pMode = pGraphics->pMode;
	const EFIGRAPHICSMODEINFO *pInfo = pMode->pInfo;
	if(pInfo->uPixelFormat > EFI_PIXEL_MASKS || !pMode->uAddress)
	{
		return; //Only the firmware can draw on this one.
	}
	pEfi->uScreen = pMode->uAddress;
	pEfi->uScreenWidth = pInfo->uWidth;
	pEfi->uScreenHeight = pInfo->uHeight;
	pEfi->uScreenLine = pInfo->uPixelsPerLine * 4;
	const bool bMasks = (pInfo->uPixelFormat == EFI_PIXEL_MASKS);
	const bool bRgb = (pInfo->uPixelFormat == EFI_PIXEL_RGB);
	SetColor(bMasks ? pInfo->uMasks[0] : bRgb ? 0x0000FF : 0xFF0000, &pEfi->Red);
	SetColor(bMasks ? pInfo->uMasks[1] : 0x00FF00, &pEfi->Green);
	SetColor(bMasks ? pInfo->uMasks[2] : bRgb ? 0xFF0000 : 0x0000FF, &pEfi->Blue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ui64 ReadCounter(void)
{
	uint uLow, uHigh;
	__asm__ __volatile__ ("lfence; rdtsc" : "=a" (uLow), "=d" (uHigh));
	return ((ui64)uHigh << 32) | uLow;
}

//The newer version of ACPI if both are there.
static ui64 FindAcpi(void)
{
	const EFIGUID New = EFI_GUID_ACPI_20;
	const EFIGUID Old = EFI_GUID_ACPI_10;
	ui64 uOld = 0;
	for(uint uTable = 0; uTable < gSystem->uTables; uTable++)
	{
		const EFICONFIGURATION *pTable = &gSystem->pTables[uTable];
		if(SameBytes(&pTable->Guid, &New, sizeof(New)))
		{
			return (uintptr_t)pTable->pTable;
		}
		if(SameBytes(&pTable->Guid, &Old, sizeof(Old)))
		{
			uOld = (uintptr_t)pTable->pTable;
		}
	}
	return uOld;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ui64 RangeStart(const BOOTMEMORY *pRange)
{
	return ((ui64)pRange->uBaseHigh << 32) | pRange->uBaseLow;
}

static ui64 RangeLength(const BOOTMEMORY *pRange)
{
	return ((ui64)pRange->uLengthHigh << 32) | pRange->uLengthLow;
}

static void SetRange(BOOTMEMORY *pRange, ui64 uStart, ui64 uLength)
{
	pRange->uBaseLow = (uint)uStart;
	pRange->uBaseHigh = (uint)(uStart >> 32);
	pRange->uLengthLow = (uint)uLength;
	pRange->uLengthHigh = (uint)(uLength >> 32);
	pRange->uType = BOOT_MEMORY_USABLE;
	pRange->uAttributes = 1;
}

/*
	Adds free memory to BOOTINFO. The map of UEFI has often more than a hundred parts, and most of them are free memory that is next to each other:
		those become one. If there are still too many, the smallest one is not used. All that is not in there is something else for the kernel.
*/
static void AddMemory(ui64 uStart, ui64 uLength)
{
	BOOTINFO *pInfo = &gInfo->Info;
	for(uint uRange = 0; uRange < pInfo->uMemoryCount; )
	{
		const BOOTMEMORY *pRange = &pInfo->Memory[uRange];
		const ui64 uRangeStart = RangeStart(pRange);
		const ui64 uRangeLength = RangeLength(pRange);
		if(uRangeStart + uRangeLength != uStart && uStart + uLength != uRangeStart)
		{
			uRange++;
			continue;
		}
		uStart = (uRangeStart < uStart) ? uRangeStart : uStart;
		uLength += uRangeLength;
		pInfo->Memory[uRange] = pInfo->Memory[--pInfo->uMemoryCount]; //It is a part of the new one now, which can touch another one too.
		uRange = 0;
	}

	uint uPlace = pInfo->uMemoryCount;
	if(uPlace == BOOT_MAX_MEMORY)
	{
		uPlace = 0;
		for(uint uRange = 1; uRange < BOOT_MAX_MEMORY; uRange++)
		{
			uPlace = (RangeLength(&pInfo->Memory[uRange]) < RangeLength(&pInfo->Memory[uPlace])) ? uRange : uPlace;
		}
		if(RangeLength(&pInfo->Memory[uPlace]) >= uLength)
		{
			return;
		}
	}
	else{
		pInfo->uMemoryCount++;
	}
	SetRange(&pInfo->Memory[uPlace], uStart, uLength);
}

//Is all of it free?
static bool IsFree(ui64 uStart, ui64 uEnd)
{
	for(uint uRange = 0; uRange < gInfo->Info.uMemoryCount; uRange++)
	{
		const BOOTMEMORY *pRange = &gInfo->Info.Memory[uRange];
		if(RangeStart(pRange) <= uStart && RangeStart(pRange) + RangeLength(pRange) >= uEnd)
		{
			return true;
		}
	}
	return false;
}

//Reads the memory map to BOOTINFO. It changes with everything that the firmware does, and the key says which one this is.
static bool ReadMemoryMap(EFIMEMORY *pMap, uintptr_t *pKey)
{
	uintptr_t uBytes = MAP_BYTES;
	uintptr_t uEntryBytes = 0;
	uint uVersion = 0;
	if(gBoot->GetMemoryMap(&uBytes, pMap, pKey, &uEntryBytes, &uVersion) || uEntryBytes < sizeof(EFIMEMORY))
	{
		return false;
	}
	gInfo->Info.uMemoryCount = 0;
	for(uintptr_t uOffset = 0; uOffset + uEntryBytes <= uBytes; uOffset += uEntryBytes)
	{
		const EFIMEMORY *pEntry = (const EFIMEMORY *)((const byte *)pMap + uOffset);
		if((pEntry->uType >= EFI_MEMORY_LOADER_CODE && pEntry->uType <= EFI_MEMORY_BOOT_DATA) || pEntry->uType == EFI_MEMORY_FREE)
		{
			AddMemory(pEntry->uAddress, pEntry->uPages * PAGE_SIZE);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Ends the firmware and starts the kernel. Only returns if that is not possible.
static bool StartKernel(EFIHANDLE Image)
{
	//The code of Handover, its stack and what it has to do, in one piece of memory.
	const uint uCodeBytes = (uintptr_t)HandoverEnd - (uintptr_t)Handover;
	byte *pCode = Allocate(PAGE_SIZE + STACK_BYTES + sizeof(EFIHANDOVER), EFI_MEMORY_LOADER_CODE);
	EFIMEMORY *pMap = (EFIMEMORY *)Allocate(MAP_BYTES, EFI_MEMORY_LOADER_DATA);
	if(!pCode || !pMap)
	{
		return false;
	}
	memcpy(pCode, (const void *)Handover, uCodeBytes);
	EFIHANDOVER *pHandover = (EFIHANDOVER *)(pCode + PAGE_SIZE + STACK_BYTES);
	pHandover->uInfo = (uintptr_t)gInfo;
	pHandover->uInfoTo = INFO_ADDRESS;
	pHandover->uInfoSize = sizeof(INFOPAGES) / sizeof(uint);
	pHandover->uKernel = (uintptr_t)gImage;
	pHandover->uKernelTo = KERNEL_ADDRESS;
	pHandover->uKernelSize = gImageBytes / sizeof(uint);
	gInfo->Info.uEfi = INFO_ADDRESS + ((uintptr_t)&gInfo->Efi - (uintptr_t)gInfo);

	uintptr_t uKey;
	if(!ReadMemoryMap(pMap, &uKey))
	{
		return Fail("The firmware does not say where the memory is.");
	}
	if(!IsFree(INFO_ADDRESS, LOW_END) || !IsFree(KERNEL_ADDRESS, MEMORY_LIMIT))
	{
		return Fail("The firmware needs the memory where the kernel has to be.");
	}
	Print("\r\n");

	//No texts from here on: they change the map.
	for(uint uTry = 0; uTry < EXIT_TRIES; uTry++)
	{
		if(ReadMemoryMap(pMap, &uKey) && !gBoot->ExitBootServices(Image, uKey))
		{
			((void (*)(EFIHANDOVER *, byte *))pCode)(pHandover, pCode + PAGE_SIZE + STACK_BYTES);
		}
	}
	return Fail("The firmware does not let go of the PC.");
}

//Called by EfiStart.
extern "C" EFISTATUS LoaderMain(EFIHANDLE Image, EFISYSTEMTABLE *pSystem)
{
	gSystem = pSystem;
	gBoot = pSystem->pBootServices;
	(void)gBoot->SetWatchdogTimer(0, 0, 0, NULL);
	Print("Starting TediOS");

	const EFIGUID ImageGuid = EFI_GUID_LOADED_IMAGE;
	EFILOADEDIMAGE *pLoaded = NULL;
	bool bGood = !gBoot->HandleProtocol(Image, &ImageGuid, (void **)&pLoaded)
		&& (gImage = Allocate(MEMORY_LIMIT - KERNEL_ADDRESS, EFI_MEMORY_LOADER_DATA)) != NULL
		&& (gInfo = (INFOPAGES *)Allocate(sizeof(INFOPAGES), EFI_MEMORY_LOADER_DATA)) != NULL
		&& (gReadBuffer = Allocate(READ_BYTES, EFI_MEMORY_LOADER_DATA)) != NULL;
	if(bGood)
	{
		gInfo->Info.uMagic = BOOTINFO_MAGIC;
		gInfo->Info.uBootDrive = BOOT_DRIVE_UNKNOWN;
		gInfo->Info.uLowMemory = 640 * 1024;
		bGood = LoadFiles(pLoaded->DeviceHandle);
	}
	if(bGood)
	{
		//How fast the time stamp counter is: the timer chip that the kernel measures it with can be missing. A wait can take longer than it should, in a
		//	virtual machine on a busy PC, but never shorter. So the smallest result is the right one.
		uint uCountsPerMs = 0xFFFFFFFF;
		for(uint uTurn = 0; uTurn < 10; uTurn++)
		{
			const ui64 uStart = ReadCounter();
			(void)gBoot->Stall(5000);
			const uint uCounts = (uint)((ReadCounter() - uStart) / 5);
			uCountsPerMs = (uCounts < uCountsPerMs) ? uCounts : uCountsPerMs;
		}
		gInfo->Efi.uCountsPerMs = uCountsPerMs;
		gInfo->Efi.uAcpi = FindAcpi();
		gInfo->Efi.uRuntime = (uintptr_t)pSystem->pRuntimeServices;
		PrepareScreen(&gInfo->Efi);
		(void)StartKernel(Image);
	}

	//Time to read the message. Then the firmware tries the next disk.
	(void)gBoot->Stall(10000000);
	return EFI_LOAD_ERROR;
}

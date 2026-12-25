////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DRIVERLOADER_CPP_
#define _DRIVERLOADER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See DriverLoader.h.

    A driver is read in the same way as a library (ElfImage.h), but it stays in the memory of the kernel. What it uses of the kernel is found by name:
        ApplicationBuilder links a table with the names and addresses of all functions and variables into the kernel, gKernelSymbols.

    A driver knows the structures of the kernel from its headers, so both must come from the same ones. ApplicationBuilder gives them a number that is
        another one after each change in a header, and a driver with another number than the kernel is not loaded.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "DriverLoader.h"
#include "ElfImage.h"
#include "LoadFiles.h"
#include "Loader.H"

#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PCI_DEVICES		128

//From Obj\KERNEL\Symbols.asm, which ApplicationBuilder makes. Sorted by name.
typedef struct _tag_Kernel_Symbol {
	const char *sName;
	uintptr_t uAddress;
} KERNELSYMBOL;

extern "C" const KERNELSYMBOL gKernelSymbols[];
extern "C" const uint gKernelSymbolCount;
extern "C" const char gKernelInterface[];		//Like "KERNEL_0123456789ABCDEF".

typedef struct _tag_Driver {
	DRIVERLISTITEM Item;						//Its state, and what SYS_DRIVER_LIST returns.
	char sPath[APPLICATION_MAX_PATH];
	DRIVERDEVICE Devices[DRIVER_MAX_DEVICES];
	ELFIMAGE Image;								//Has memory once it is loaded.
	bool (*StartDriver)(DRIVERSTART *pStart);
	struct _tag_Driver *pNext;
} DRIVER;

static DRIVER *gpDrivers;						//By name. Only changes while the kernel starts.
static PCIDEVICE gPciDevices[MAX_PCI_DEVICES];
static uint gPciCount;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Something of the kernel that a driver uses.
static bool FindKernelSymbol(const char *sName, uintptr_t *pAddress)
{
	uint uFirst = 0;
	uint uEnd = gKernelSymbolCount;
	while(uFirst < uEnd)
	{
		const uint uMiddle = (uFirst + uEnd) / 2;
		const int iOrder = strcmp(sName, gKernelSymbols[uMiddle].sName);
		if(iOrder == 0)
		{
			*pAddress = gKernelSymbols[uMiddle].uAddress;
			return true;
		}
		if(iOrder < 0)
		{
			uEnd = uMiddle;
		}
		else{
			uFirst = uMiddle + 1;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the note of a driver. With gStorageLock.
static bool ReadNote(DRIVER *pDriver)
{
	ELFFILE File;
	DRIVERNOTE Note;
	const uint uBytes = sizeof(Note) - sizeof(Note.Note) - sizeof(Note.sOwner);
	if(OpenElf(pDriver->sPath, ELFTYPE_LIBRARY, &File, true) != PROCESS_EXITED)
	{
		return false;
	}
	const bool bRead = File.uDriverBytes == uBytes && LoadFiles::ReadAt(File.uHandle, File.uDriverOffset, Note.sTitle, uBytes);
	CloseElf(&File);
	if(bRead)
	{
		Note.sTitle[sizeof(Note.sTitle) - 1] = '\0';
		strcpy(pDriver->Item.sTitle, Note.sTitle);
		pDriver->Item.uKind = Note.uKind;
		memcpy(pDriver->Devices, Note.Devices, sizeof(pDriver->Devices));
	}
	return bRead;
}

//Adds a file to the list, at its place. With gStorageLock.
static void AddDriver(const char *sDirectory, const char *sName)
{
	DRIVER *pDriver = (DRIVER *)calloc(1, sizeof(DRIVER));
	if(!pDriver)
	{
		return;
	}
	snprintf(pDriver->sPath, sizeof(pDriver->sPath), "%s\\%s", sDirectory, sName);
	strcpy(pDriver->Item.sName, sName);
	pDriver->Item.uState = ReadNote(pDriver) ? DRIVERSTATE_UNUSED : DRIVERSTATE_INVALID;
	if(pDriver->Item.uState == DRIVERSTATE_INVALID)
	{
		Serial->Log("Driver %s: this is not a driver", pDriver->sPath);
	}
	DRIVER **ppLink = &gpDrivers;
	while(*ppLink && strcmpi((*ppLink)->Item.sName, sName) < 0)
	{
		ppLink = &(*ppLink)->pNext;
	}
	pDriver->pNext = *ppLink;
	*ppLink = pDriver;
}

static bool IsDriverName(const char *sName)
{
	const uint uLength = strlen(sName);
	const uint uExtension = strlen(DRIVER_EXTENSION);
	return uLength > uExtension && uLength < DRIVER_NAME_SIZE && strcmpi(sName + uLength - uExtension, DRIVER_EXTENSION) == 0;
}

void DriverLoader::Find(BootStatusMsg bootStatusMsg)
{
	char sDirectory[] = "X:\\" DRIVER_DIRECTORY;
	char sText[64];
	SYSFILEINFO Found[8];
	uint uPosition = 0;
	uint uCount;
	uint uDrivers = 0;
	if(SFS->BootDisk())
	{
		sDirectory[0] = SFS->BootDisk();
	}
	{
		MutexGuard Guard(&gStorageLock);
		while((uCount = Files->ReadDirectory(sDirectory, &uPosition, Found, sizeof(Found) / sizeof(Found[0]))) != 0 && uCount != FILE_ERROR)
		{
			for(uint uFile = 0; uFile < uCount; uFile++)
			{
				if(!(Found[uFile].uAttributes & FILEATTRIB_DIRECTORY) && IsDriverName(Found[uFile].sName))
				{
					AddDriver(sDirectory, Found[uFile].sName);
					uDrivers++;
				}
			}
		}
	}
	gPciCount = PCI::List(gPciDevices, MAX_PCI_DEVICES);
	snprintf(sText, sizeof(sText), "%u drivers in %s.", uDrivers, sDirectory);
	bootStatusMsg(BMS_VERBOSE, sText);
	Serial->Log("%s", sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the file and connects it with the kernel. With gStorageLock.
static const char *LoadFile(DRIVER *pDriver)
{
	ELFFILE File;
	ELFIMAGE *pImage = &pDriver->Image;
	uint uFailed;
	uint uStart;
	if(OpenElf(pDriver->sPath, ELFTYPE_LIBRARY, &File, true) != PROCESS_EXITED)
	{
		return "it can not be read";
	}
	const uint uResult = ReadElfImage(&File, pImage, true);
	CloseElf(&File);
	if(uResult != PROCESS_EXITED)
	{
		return (uResult == PROCESS_NO_MEMORY) ? "there is not enough memory" : "it is damaged";
	}
	if(!pImage->sVersion || strcmp(pImage->sVersion, gKernelInterface) != 0)
	{
		return "it was built for another version of the kernel";
	}
	if(pImage->uLibraries || !BindElfImage(pImage, (uintptr_t)pImage->pMemory, NULL, NULL, &uFailed, FindKernelSymbol))
	{
		return "it uses something that the kernel does not have";
	}
	if(!FindElfSymbol(pImage, "StartDriver", &uStart))
	{
		return "it has no StartDriver()";
	}
	pDriver->StartDriver = (bool (*)(DRIVERSTART *))(pImage->pMemory + uStart);
	return NULL;
}

//Loads a driver, unless it is already. False if that is not possible.
static bool Load(DRIVER *pDriver)
{
	if(pDriver->StartDriver)
	{
		return true;
	}
	const char *sWrong;
	{
		MutexGuard Guard(&gStorageLock);
		sWrong = LoadFile(pDriver);
		if(sWrong)
		{
			FreeElfImage(&pDriver->Image);
		}
	}
	if(sWrong)
	{
		pDriver->Item.uState = DRIVERSTATE_INVALID;
		Serial->Log("Driver %s: %s", pDriver->sPath, sWrong);
		return false;
	}
	pDriver->Item.uAddress = (uintptr_t)pDriver->Image.pMemory;
	pDriver->Item.uBytes = pDriver->Image.uMemoryBytes;
	pDriver->Item.uState = DRIVERSTATE_FAILED; //Until it says something else.
	Serial->Log("Driver %s at 0x%p, %u KB", pDriver->Item.sName, (void *)pDriver->Item.uAddress, pDriver->Item.uBytes / 1024);
	return true;
}

static bool StartFor(DRIVER *pDriver, const PCIDEVICE *pPci, DRIVERSTART *pStart)
{
	if(pDriver->Item.uState == DRIVERSTATE_INVALID || !Load(pDriver))
	{
		return false;
	}
	pStart->pPci = pPci;
	if(!pDriver->StartDriver(pStart))
	{
		Serial->Log("Driver %s: the device does not work with it", pDriver->Item.sName);
		return false;
	}
	pDriver->Item.uState = DRIVERSTATE_STARTED;
	return true;
}

//Is this PCI device one of those that the driver is for?
static bool IsFor(const DRIVER *pDriver, const PCIDEVICE *pPci)
{
	for(uint uDevice = 0; uDevice < DRIVER_MAX_DEVICES; uDevice++)
	{
		const DRIVERDEVICE *pDevice = &pDriver->Devices[uDevice];
		if((pDevice->uBus == DRIVERBUS_PCI && pDevice->uId[0] == pPci->uVendor && pDevice->uId[1] == pPci->uDeviceId)
			|| (pDevice->uBus == DRIVERBUS_PCI_CLASS && pDevice->uId[0] == pPci->uClass && pDevice->uId[1] == pPci->uSubClass))
		{
			return true;
		}
	}
	return false;
}

//Does the driver have a device on this bus that is not PCI? There, nobody can say whether an ISA device exists.
static bool IsOnBus(const DRIVER *pDriver, uint uBus)
{
	for(uint uDevice = 0; uDevice < DRIVER_MAX_DEVICES; uDevice++)
	{
		const DRIVERDEVICE *pDevice = &pDriver->Devices[uDevice];
		if(pDevice->uBus == uBus && (uBus != DRIVERBUS_VMBUS || VMBus::IsOffered((const byte *)pDevice->uId)))
		{
			return true;
		}
	}
	return false;
}

//The drivers for something else than PCI.
static bool StartOnBus(uint uBus, uint uKind, DRIVERSTART *pStart)
{
	for(DRIVER *pDriver = gpDrivers; pDriver; pDriver = pDriver->pNext)
	{
		if(pDriver->Item.uKind == uKind && IsOnBus(pDriver, uBus) && StartFor(pDriver, NULL, pStart))
		{
			return true;
		}
	}
	return false;
}

bool DriverLoader::Start(uint uKind, DRIVERSTART *pStart)
{
	if(StartOnBus(DRIVERBUS_VMBUS, uKind, pStart))
	{
		return true;
	}
	for(uint uDevice = 0; uDevice < gPciCount; uDevice++)
	{
		for(DRIVER *pDriver = gpDrivers; pDriver; pDriver = pDriver->pNext)
		{
			if(pDriver->Item.uKind == uKind && IsFor(pDriver, &gPciDevices[uDevice]) && StartFor(pDriver, &gPciDevices[uDevice], pStart))
			{
				return true;
			}
		}
	}
	return StartOnBus(DRIVERBUS_ISA, uKind, pStart);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DriverLoader::List(DRIVERLISTITEM *pOut, uint uMaxCount)
{
	uint uCount = 0;
	for(const DRIVER *pDriver = gpDrivers; pDriver; pDriver = pDriver->pNext, uCount++)
	{
		if(uCount < uMaxCount)
		{
			memcpy(&pOut[uCount], &pDriver->Item, sizeof(DRIVERLISTITEM));
		}
	}
	return uCount;
}

const char *DriverLoader::FindAddress(uintptr_t uAddress, uint *pOffset)
{
	for(const DRIVER *pDriver = gpDrivers; pDriver; pDriver = pDriver->pNext)
	{
		if(uAddress >= pDriver->Item.uAddress && uAddress - pDriver->Item.uAddress < pDriver->Item.uBytes)
		{
			*pOffset = (uint)(uAddress - pDriver->Item.uAddress);
			return pDriver->Item.sName;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

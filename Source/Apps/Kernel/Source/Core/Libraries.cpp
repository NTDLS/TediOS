////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARIES_CPP_
#define _LIBRARIES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files of applications and libraries, and the libraries that processes share. See Libraries.h.

    Nothing in a file is trusted: every number is checked before it is used, so that a damaged file can only harm the process
        that uses it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"

#include "Paging.H"
#include "Libraries.h"
#include "MemoryManager.h"

#include "../Drivers/SerialPort.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BINARY_MAX_MEMORY	(64u * ONEMEGABYTE)
#define BINARY_MAX_TABLES	(8u * ONEMEGABYTE)
#define LIBRARY_MAX_DEPTH	16		//Libraries that use each other, one after the other.

struct _tag_Library {
	LIBRARY *pNext;					//All of them, sorted by address.
	char sName[LIBRARY_NAME_SIZE];
	BINARYHEADER Header;
	uintptr_t uAddress;				//In every process.
	byte *pMemory;					//uDataBytes as they start, in whole pages. Processes use the pages of uSharedBytes, and get a copy of the rest.
	BINARYEXPORT *pExports;
	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];	//The libraries that it uses, Header.uLibraries of them.
	uint uProcesses;				//That use it. These also have those of pUsed in their set.
};

static LIBRARY *gLibraries;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint WholePages(uint uBytes)
{
	return (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint OpenBinary(const char *sPath, uint uLibraryFlag, uint *pHandle, BINARYHEADER *pHeader)
{
	SYSFILEINFO Info;
	if(!Files->GetFileInfo(sPath, &Info) || !(*pHandle = Files->OpenFile(sPath, FILE_READ)))
	{
		return PROCESS_FILE_ERROR;
	}

	uint uResult = PROCESS_EXITED;
	memset(pHeader, 0, sizeof(BINARYHEADER));
	const uint uBytes = Files->ReadFile(*pHandle, pHeader, sizeof(BINARYHEADER));
	if(uBytes == FILE_ERROR)
	{
		uResult = PROCESS_FILE_ERROR;
	}
	else if(uBytes < 2 * sizeof(uint) || pHeader->uMagic != BINARY_MAGIC)
	{
		uResult = PROCESS_INVALID;
	}
	else if(pHeader->uVersion != SYSCALL_VERSION) //The rest of the header can be different then.
	{
		uResult = PROCESS_WRONG_VERSION;
	}
	else if(uBytes < sizeof(BINARYHEADER)
		|| (pHeader->uFlags & BINARYFLAG_LIBRARY) != uLibraryFlag
		|| pHeader->uMemoryBytes > BINARY_MAX_MEMORY
		|| pHeader->uDataBytes > pHeader->uMemoryBytes || pHeader->uDataBytes == 0
		|| pHeader->uSharedBytes > pHeader->uDataBytes || pHeader->uSharedBytes % MEMORY_PAGE_SIZE != 0
		|| (uLibraryFlag ? pHeader->uSharedBytes == 0 : pHeader->uSharedBytes != 0 || pHeader->uEntry >= pHeader->uDataBytes)
		|| pHeader->uFileOffset < sizeof(BINARYHEADER) || pHeader->uFileOffset > Info.uSize
		|| pHeader->uDataBytes > Info.uSize - pHeader->uFileOffset
		|| pHeader->uLibraries > BINARY_MAX_LIBRARIES)
	{
		uResult = PROCESS_INVALID;
	}

	if(uResult != PROCESS_EXITED)
	{
		Files->CloseFile(*pHandle);
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is a place of uBytes in the part of the memory that comes from the file?
static bool IsInside(const BINARYHEADER *pHeader, uint uPlace, uint uBytes)
{
	return uPlace <= pHeader->uDataBytes && uBytes <= pHeader->uDataBytes - uPlace;
}

static bool CheckTables(const BINARYTABLES *pTables)
{
	const BINARYHEADER *pHeader = &pTables->Header;
	for(uint uLibrary = 0; uLibrary < pHeader->uLibraries; uLibrary++)
	{
		const char *sName = pTables->pLibraries[uLibrary].sName;
		if(sName[0] == '\0' || sName[LIBRARY_NAME_SIZE - 1] != '\0')
		{
			return false;
		}
	}

	uint uSites = 0;
	for(uint uImport = 0; uImport < pHeader->uImports; uImport++)
	{
		const BINARYIMPORT *pImport = &pTables->pImports[uImport];
		if(pImport->uLibrary >= pHeader->uLibraries || pImport->uSites > pHeader->uSites - uSites)
		{
			return false;
		}
		uSites += pImport->uSites;
	}
	if(uSites != pHeader->uSites)
	{
		return false;
	}

	for(uint uSite = 0; uSite < pHeader->uSites; uSite++)
	{
		const uint uValue = pTables->pSites[uSite];
		const bool bAbsolute = (uValue & BINARYSITE_ABSOLUTE) != 0;
		if(!IsInside(pHeader, uValue & ~BINARYSITE_ABSOLUTE, bAbsolute ? sizeof(ui64) : sizeof(uint)))
		{
			return false;
		}
	}
	for(uint uRebase = 0; uRebase < pHeader->uRebases; uRebase++)
	{
		if(!IsInside(pHeader, pTables->pRebases[uRebase], sizeof(ui64)))
		{
			return false;
		}
	}
	for(uint uExport = 0; uExport < pHeader->uExports; uExport++)
	{
		if(pTables->pExports[uExport].uAddress > pHeader->uMemoryBytes)
		{
			return false;
		}
	}
	return true;
}

uint ReadBinaryTables(uint uHandle, const BINARYHEADER *pHeader, BINARYTABLES *pTables)
{
	memset(pTables, 0, sizeof(BINARYTABLES));
	memcpy(&pTables->Header, pHeader, sizeof(BINARYHEADER));

	const ui64 uLibraries = (ui64)pHeader->uLibraries * sizeof(BINARYLIBRARY);
	const ui64 uImports = (ui64)pHeader->uImports * sizeof(BINARYIMPORT);
	const ui64 uExports = (ui64)pHeader->uExports * sizeof(BINARYEXPORT);
	const ui64 uSites = (ui64)pHeader->uSites * sizeof(uint);
	const ui64 uRebases = (ui64)pHeader->uRebases * sizeof(uint);
	const ui64 uBytes = uLibraries + uImports + uExports + uSites + uRebases;
	if(uBytes != pHeader->uFileOffset - sizeof(BINARYHEADER) || uBytes > BINARY_MAX_TABLES)
	{
		return PROCESS_INVALID;
	}
	if(uBytes == 0)
	{
		return PROCESS_EXITED;
	}
	if(!(pTables->pMemory = (byte *)malloc(uBytes)))
	{
		return PROCESS_NO_MEMORY;
	}
	pTables->pLibraries = (const BINARYLIBRARY *)pTables->pMemory;
	pTables->pImports = (const BINARYIMPORT *)(pTables->pMemory + uLibraries);
	pTables->pExports = (const BINARYEXPORT *)(pTables->pMemory + uLibraries + uImports);
	pTables->pSites = (const uint *)(pTables->pMemory + uLibraries + uImports + uExports);
	pTables->pRebases = pTables->pSites + pHeader->uSites;

	const bool bRead = Files->SeekFile(uHandle, sizeof(BINARYHEADER)) && Files->ReadFile(uHandle, pTables->pMemory, (uint)uBytes) == uBytes;
	if(!bRead || !CheckTables(pTables))
	{
		FreeBinaryTables(pTables);
		return bRead ? PROCESS_INVALID : PROCESS_FILE_ERROR;
	}
	return PROCESS_EXITED;
}

void FreeBinaryTables(BINARYTABLES *pTables)
{
	if(pTables->pMemory)
	{
		free(pTables->pMemory);
		pTables->pMemory = NULL;
	}
}

bool ReadBinaryMemory(uint uHandle, const BINARYHEADER *pHeader, void *pOut)
{
	return Files->SeekFile(uHandle, pHeader->uFileOffset) && Files->ReadFile(uHandle, pOut, pHeader->uDataBytes) == pHeader->uDataBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The address of something in a library, 0 if it does not have it.
static uintptr_t FindExport(const LIBRARY *pLibrary, ui64 uName)
{
	uint uLow = 0;
	uint uHigh = pLibrary->Header.uExports;
	while(uLow < uHigh)
	{
		const uint uMiddle = (uLow + uHigh) / 2;
		const BINARYEXPORT *pExport = &pLibrary->pExports[uMiddle];
		if(pExport->uName == uName)
		{
			return pLibrary->uAddress + pExport->uAddress;
		}
		if(pExport->uName < uName)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return 0;
}

//Returns the first library that does not have what the binary uses from it, or NULL. pUsed has the libraries in the order of the table.
static const LIBRARY *FindIncomplete(const BINARYTABLES *pTables, LIBRARY *const *pUsed)
{
	for(uint uImport = 0; uImport < pTables->Header.uImports; uImport++)
	{
		const BINARYIMPORT *pImport = &pTables->pImports[uImport];
		if(!FindExport(pUsed[pImport->uLibrary], pImport->uName))
		{
			return pUsed[pImport->uLibrary];
		}
	}
	return NULL;
}

//FindIncomplete() was used first, so everything is there.
static void Bind(const BINARYTABLES *pTables, byte *pMemory, uintptr_t uAddress, LIBRARY *const *pUsed)
{
	const uint *pSite = pTables->pSites;
	for(uint uImport = 0; uImport < pTables->Header.uImports; uImport++)
	{
		const BINARYIMPORT *pImport = &pTables->pImports[uImport];
		const uintptr_t uTarget = FindExport(pUsed[pImport->uLibrary], pImport->uName);
		for(uint uSite = 0; uSite < pImport->uSites; uSite++, pSite++)
		{
			const uint uPlace = *pSite & ~BINARYSITE_ABSOLUTE;
			if(*pSite & BINARYSITE_ABSOLUTE)
			{
				*(ui64 *)(pMemory + uPlace) += uTarget;
			}
			else{
				//All images are near enough for 32 bits, see PROCESS_LIBRARY_LIMIT.
				*(uint *)(pMemory + uPlace) += (uint)(uTarget - (uAddress + uPlace));
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static LIBRARY *FindInSet(const LIBRARYSET *pSet, const char *sName)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		if(strcmpi(pSet->pLibraries[uLibrary]->sName, sName) == 0)
		{
			return pSet->pLibraries[uLibrary];
		}
	}
	return NULL;
}

//The libraries in the order of the table. They are all in the set.
static void GetUsed(const BINARYTABLES *pTables, const LIBRARYSET *pSet, LIBRARY **ppOut)
{
	for(uint uLibrary = 0; uLibrary < pTables->Header.uLibraries; uLibrary++)
	{
		ppOut[uLibrary] = FindInSet(pSet, pTables->pLibraries[uLibrary].sName);
	}
}

void BindBinary(const BINARYTABLES *pTables, byte *pMemory, uintptr_t uAddress, const LIBRARYSET *pSet)
{
	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];
	GetUsed(pTables, pSet, pUsed);
	Bind(pTables, pMemory, uAddress, pUsed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FreeLibrary(LIBRARY *pLibrary)
{
	for(LIBRARY **ppLink = &gLibraries; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pLibrary)
		{
			*ppLink = pLibrary->pNext;
			break;
		}
	}
	if(pLibrary->pMemory)
	{
		for(uint uPage = 0; uPage < WholePages(pLibrary->Header.uDataBytes); uPage++)
		{
			Mem->Free(pLibrary->pMemory + (uPage * MEMORY_PAGE_SIZE));
		}
	}
	if(pLibrary->pExports)
	{
		free(pLibrary->pExports);
	}
	free(pLibrary);
}

//Gives a library the first addresses that are free, and puts it in the list. One page stays free between two.
static bool Place(LIBRARY *pLibrary)
{
	const uintptr_t uBytes = (uintptr_t)(WholePages(pLibrary->Header.uMemoryBytes) + 1) * MEMORY_PAGE_SIZE;
	uintptr_t uAddress = PROCESS_LIBRARY_ADDRESS;
	LIBRARY **ppLink = &gLibraries;
	while(*ppLink && (*ppLink)->uAddress - uAddress < uBytes)
	{
		uAddress = (*ppLink)->uAddress + (uintptr_t)(WholePages((*ppLink)->Header.uMemoryBytes) + 1) * MEMORY_PAGE_SIZE;
		ppLink = &(*ppLink)->pNext;
	}
	if(uBytes > PROCESS_LIBRARY_LIMIT - uAddress)
	{
		return false;
	}
	pLibrary->uAddress = uAddress;
	pLibrary->pNext = *ppLink;
	*ppLink = pLibrary;
	return true;
}

//Reads a library from its open file. The libraries that it uses are in the set.
static uint Load(uint uHandle, const char *sName, const BINARYTABLES *pTables, const LIBRARYSET *pSet, LIBRARY **ppOut)
{
	const BINARYHEADER *pHeader = &pTables->Header;
	LIBRARY *pLibrary = (LIBRARY *)calloc(1, sizeof(LIBRARY));
	if(!pLibrary)
	{
		return PROCESS_NO_MEMORY;
	}
	strcpy(pLibrary->sName, sName);
	memcpy(&pLibrary->Header, pHeader, sizeof(BINARYHEADER));
	GetUsed(pTables, pSet, pLibrary->pUsed);

	const uint uExportBytes = pHeader->uExports * sizeof(BINARYEXPORT);
	pLibrary->pMemory = (byte *)Mem->AllocPages(WholePages(pHeader->uDataBytes), 0);
	pLibrary->pExports = (BINARYEXPORT *)malloc(uExportBytes + 1); //Not 0 bytes.
	if(!pLibrary->pMemory || !pLibrary->pExports || !Place(pLibrary))
	{
		FreeLibrary(pLibrary);
		return PROCESS_NO_MEMORY;
	}
	memcpy(pLibrary->pExports, pTables->pExports, uExportBytes);

	if(!ReadBinaryMemory(uHandle, pHeader, pLibrary->pMemory))
	{
		FreeLibrary(pLibrary);
		return PROCESS_FILE_ERROR;
	}
	for(uint uRebase = 0; uRebase < pHeader->uRebases; uRebase++)
	{
		*(ui64 *)(pLibrary->pMemory + pTables->pRebases[uRebase]) += pLibrary->uAddress;
	}
	Bind(pTables, pLibrary->pMemory, pLibrary->uAddress, pLibrary->pUsed);

	Serial->Log("Library %s at 0x%p, %u KB", sName, (void *)pLibrary->uAddress, pHeader->uMemoryBytes / 1024);
	*ppOut = pLibrary;
	return PROCESS_EXITED;
}

//The same library, that uses the same libraries: a process can not have two versions of one.
static LIBRARY *FindLoaded(const char *sName, const BINARYTABLES *pTables, const LIBRARYSET *pSet)
{
	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];
	GetUsed(pTables, pSet, pUsed);
	for(LIBRARY *pLibrary = gLibraries; pLibrary; pLibrary = pLibrary->pNext)
	{
		if(strcmpi(pLibrary->sName, sName) == 0 && memcmp((void *)&pLibrary->Header, (void *)&pTables->Header, sizeof(BINARYHEADER)) == 0
			&& memcmp((void *)pLibrary->pUsed, pUsed, pTables->Header.uLibraries * sizeof(LIBRARY *)) == 0)
		{
			return pLibrary;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool FileExists(const char *sPath)
{
	SYSFILEINFO Info;
	return Files->GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY);
}

//Looks next to the application, then in System\Libraries next to its directory ("C:\Apps\CALC.BXE" gives "C:\System\Libraries"), and then
//	in that of the disks that can have TediOS. All libraries of a process are looked for in the same way.
static bool FindFile(const char *sApplication, const char *sName, char *sOut)
{
	int iLength = (int)strlen(sApplication);
	for(uint uTry = 0; uTry < 2; uTry++)
	{
		while(iLength > 0 && sApplication[iLength - 1] != '\\')
		{
			iLength--;
		}
		if(iLength == 0)
		{
			break;
		}
		memcpy(sOut, sApplication, iLength);
		snprintf(sOut + iLength, APPLICATION_MAX_PATH - iLength, "%s%s" LIBRARY_EXTENSION, uTry ? LIBRARY_DIRECTORY "\\" : "", sName);
		if(FileExists(sOut))
		{
			return true;
		}
		iLength--;
	}

	const char cDisks[] = { 'C', CD_DISK_LETTER, BOOT_DISK_LETTER };
	for(uint uDisk = 0; uDisk < sizeof(cDisks); uDisk++)
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\" LIBRARY_DIRECTORY "\\%s" LIBRARY_EXTENSION, cDisks[uDisk], sName);
		if(FileExists(sOut))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint AttachAll(const char *sApplication, const BINARYTABLES *pTables, LIBRARYSET *pSet, uint uDepth);

//Adds one library to the set, after those that it uses.
static uint AttachOne(const char *sApplication, const BINARYLIBRARY *pNeeded, LIBRARYSET *pSet, uint uDepth)
{
	LIBRARY *pLibrary = FindInSet(pSet, pNeeded->sName);
	if(pLibrary)
	{
		return (pLibrary->Header.uInterface == pNeeded->uInterface) ? PROCESS_EXITED : PROCESS_WRONG_LIBRARY;
	}

	char *sPath = (char *)malloc(APPLICATION_MAX_PATH);
	if(!sPath)
	{
		return PROCESS_NO_MEMORY;
	}
	uint uHandle;
	BINARYHEADER Header;
	uint uResult = PROCESS_NO_LIBRARY;
	if(FindFile(sApplication, pNeeded->sName, sPath))
	{
		uResult = OpenBinary(sPath, BINARYFLAG_LIBRARY, &uHandle, &Header);
		uResult = (uResult == PROCESS_WRONG_VERSION) ? (uint)PROCESS_WRONG_LIBRARY : uResult;
	}
	free(sPath);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}

	BINARYTABLES Tables;
	memset(&Tables, 0, sizeof(Tables));
	uResult = (Header.uInterface == pNeeded->uInterface) ? ReadBinaryTables(uHandle, &Header, &Tables) : (uint)PROCESS_WRONG_LIBRARY;
	if(uResult == PROCESS_EXITED)
	{
		uResult = AttachAll(sApplication, &Tables, pSet, uDepth + 1);
	}
	if(uResult == PROCESS_EXITED && pSet->uCount >= BINARY_MAX_LIBRARIES)
	{
		uResult = PROCESS_INVALID;
	}
	if(uResult == PROCESS_EXITED && !(pLibrary = FindLoaded(pNeeded->sName, &Tables, pSet)))
	{
		uResult = Load(uHandle, pNeeded->sName, &Tables, pSet, &pLibrary);
	}
	if(uResult == PROCESS_EXITED)
	{
		pLibrary->uProcesses++;
		pSet->pLibraries[pSet->uCount++] = pLibrary;
	}
	FreeBinaryTables(&Tables);
	Files->CloseFile(uHandle);
	return uResult;
}

static uint AttachAll(const char *sApplication, const BINARYTABLES *pTables, LIBRARYSET *pSet, uint uDepth)
{
	if(uDepth > LIBRARY_MAX_DEPTH)
	{
		return PROCESS_INVALID; //They use each other in a circle. ApplicationBuilder does not make that.
	}
	for(uint uLibrary = 0; uLibrary < pTables->Header.uLibraries; uLibrary++)
	{
		const BINARYLIBRARY *pNeeded = &pTables->pLibraries[uLibrary];
		const uint uResult = AttachOne(sApplication, pNeeded, pSet, uDepth);
		if(uResult != PROCESS_EXITED)
		{
			if(!pSet->sFailed[0])
			{
				strcpy(pSet->sFailed, pNeeded->sName);
			}
			return uResult;
		}
	}

	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];
	GetUsed(pTables, pSet, pUsed);
	const LIBRARY *pIncomplete = FindIncomplete(pTables, pUsed);
	if(pIncomplete)
	{
		strcpy(pSet->sFailed, pIncomplete->sName);
		return PROCESS_WRONG_LIBRARY;
	}
	return PROCESS_EXITED;
}

uint Libraries::Attach(const char *sApplication, const BINARYTABLES *pTables, LIBRARYSET *pSet)
{
	return AttachAll(sApplication, pTables, pSet, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Libraries::Map(PAGEENTRY *pSpace, const LIBRARYSET *pSet)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		const LIBRARY *pLibrary = pSet->pLibraries[uLibrary];
		if(!Paging_MapLibrary(pSpace, pLibrary->uAddress, pLibrary->pMemory, pLibrary->Header.uSharedBytes, pLibrary->Header.uDataBytes,
			pLibrary->Header.uMemoryBytes))
		{
			return false;
		}
	}
	return true;
}

//In the order of the set backwards: a library goes before those that it uses.
void Libraries::Release(LIBRARYSET *pSet)
{
	while(pSet->uCount > 0)
	{
		LIBRARY *pLibrary = pSet->pLibraries[--pSet->uCount];
		if(--pLibrary->uProcesses == 0)
		{
			Serial->Log("Library %s is not used anymore", pLibrary->sName);
			FreeLibrary(pLibrary);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint PrivateBytesOf(const LIBRARY *pLibrary)
{
	return WholePages(pLibrary->Header.uMemoryBytes - pLibrary->Header.uSharedBytes) * MEMORY_PAGE_SIZE;
}

uint Libraries::PrivateBytes(const LIBRARYSET *pSet)
{
	uint uBytes = 0;
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		uBytes += PrivateBytesOf(pSet->pLibraries[uLibrary]);
	}
	return uBytes;
}

uint Libraries::List(LIBRARYINFO *pOut, uint uMaxCount)
{
	uint uCount = 0;
	for(const LIBRARY *pLibrary = gLibraries; pLibrary; pLibrary = pLibrary->pNext, uCount++)
	{
		if(uCount < uMaxCount)
		{
			LIBRARYINFO *pInfo = &pOut[uCount];
			strcpy(pInfo->sName, pLibrary->sName);
			pInfo->uAddress = pLibrary->uAddress;
			pInfo->uSharedBytes = pLibrary->Header.uSharedBytes;
			pInfo->uPrivateBytes = PrivateBytesOf(pLibrary);
			pInfo->uProcesses = pLibrary->uProcesses;
		}
	}
	return uCount;
}

const char *Libraries::Find(const LIBRARYSET *pSet, uintptr_t uAddress, uint *pOffset)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		const LIBRARY *pLibrary = pSet->pLibraries[uLibrary];
		if(uAddress >= pLibrary->uAddress && uAddress - pLibrary->uAddress < pLibrary->Header.uMemoryBytes)
		{
			*pOffset = (uint)(uAddress - pLibrary->uAddress);
			return pLibrary->sName;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

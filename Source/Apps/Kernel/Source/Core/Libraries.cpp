////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARIES_CPP_
#define _LIBRARIES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The libraries that processes share. See Libraries.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"

#include "Paging.H"
#include "Libraries.h"
#include "LoadFiles.h"
#include "MemoryManager.h"

#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIBRARY_MAX_DEPTH	16		//Libraries that use each other, one after the other.

struct _tag_Library {
	LIBRARY *pNext;					//All of them, sorted by address.
	char sName[LIBRARY_NAME_SIZE];
	byte BuildId[BUILD_ID_SIZE];
	uintptr_t uAddress;				//In every process.
	ELFIMAGE Image;					//Processes use the pages of uSharedBytes, and get a copy of the rest.
	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];	//The libraries that it uses, in the order of Image.Libraries.
	uint uUsers;					//The applications in memory that use it. These also have those of pUsed in their set.
	uint uProcesses;				//That run those.
};

static LIBRARY *gLibraries;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint WholePages(uint uBytes)
{
	return (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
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

//Puts the addresses in an image. Sets the failed library if something is missing.
static bool Bind(ELFIMAGE *pImage, uintptr_t uAddress, LIBRARY *const *pUsed, LIBRARYSET *pSet)
{
	const ELFIMAGE *pImages[BINARY_MAX_LIBRARIES];
	uintptr_t uAddresses[BINARY_MAX_LIBRARIES];
	for(uint uLibrary = 0; uLibrary < pImage->uLibraries; uLibrary++)
	{
		pImages[uLibrary] = &pUsed[uLibrary]->Image;
		uAddresses[uLibrary] = pUsed[uLibrary]->uAddress;
	}
	uint uFailed;
	if(!BindElfImage(pImage, uAddress, pImages, uAddresses, &uFailed))
	{
		if(uFailed < pImage->uLibraries && !pSet->sFailed[0])
		{
			strcpy(pSet->sFailed, pUsed[uFailed]->sName);
		}
		return false;
	}
	return true;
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
	FreeElfImage(&pLibrary->Image);
	free(pLibrary);
}

//Gives a library the first addresses that are free, and puts it in the list. One page stays free between two.
static bool Place(LIBRARY *pLibrary)
{
	const uintptr_t uBytes = (uintptr_t)(WholePages(pLibrary->Image.uMemoryBytes) + 1) * MEMORY_PAGE_SIZE;
	uintptr_t uAddress = PROCESS_LIBRARY_ADDRESS;
	LIBRARY **ppLink = &gLibraries;
	while(*ppLink && (*ppLink)->uAddress - uAddress < uBytes)
	{
		uAddress = (*ppLink)->uAddress + (uintptr_t)(WholePages((*ppLink)->Image.uMemoryBytes) + 1) * MEMORY_PAGE_SIZE;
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

//Adds a library that has been read. Its image belongs to the list then, also when this fails. pUsed is what it uses.
static uint Add(const char *sName, const byte *pBuildId, ELFIMAGE *pImage, LIBRARY *const *pUsed, LIBRARYSET *pSet, LIBRARY **ppOut)
{
	LIBRARY *pLibrary = (LIBRARY *)calloc(1, sizeof(LIBRARY));
	if(!pLibrary)
	{
		FreeElfImage(pImage);
		return PROCESS_NO_MEMORY;
	}
	strcpy(pLibrary->sName, sName);
	memcpy(pLibrary->BuildId, pBuildId, BUILD_ID_SIZE);
	memcpy(&pLibrary->Image, pImage, sizeof(ELFIMAGE));
	memcpy(pLibrary->pUsed, pUsed, sizeof(pLibrary->pUsed));
	pImage->pMemory = NULL;

	const bool bPlaced = Place(pLibrary);
	if(!bPlaced || !Bind(&pLibrary->Image, pLibrary->uAddress, pUsed, pSet))
	{
		FreeLibrary(pLibrary);
		return bPlaced ? PROCESS_WRONG_LIBRARY : PROCESS_NO_MEMORY;
	}
	Serial->Log("Library %s at 0x%p, %u KB", sName, (void *)pLibrary->uAddress, pLibrary->Image.uMemoryBytes / 1024);
	*ppOut = pLibrary;
	return PROCESS_EXITED;
}

//The same library in memory. With pUsed, only one that uses the same libraries: a process can not have two versions of one.
static LIBRARY *FindLoaded(const char *sName, const byte *pBuildId, LIBRARY *const *pUsed)
{
	LIBRARY *pLibrary = gLibraries;
	while(pLibrary && (strcmpi(pLibrary->sName, sName) != 0 || memcmp(pLibrary->BuildId, (void *)pBuildId, BUILD_ID_SIZE) != 0
		|| (pUsed && memcmp(pLibrary->pUsed, (void *)pUsed, sizeof(pLibrary->pUsed)) != 0)))
	{
		pLibrary = pLibrary->pNext;
	}
	return pLibrary;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool FileExists(const char *sPath)
{
	SYSFILEINFO Info;
	return LoadFiles::GetInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY);
}

//Looks next to the application, then in System\Libraries next to its directory ("C:\Apps\Calc.bxe" gives "C:\System\Libraries"), and then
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
		snprintf(sOut + iLength, APPLICATION_MAX_PATH - iLength, "%s%s", uTry ? LIBRARY_DIRECTORY "\\" : "", sName);
		if(FileExists(sOut))
		{
			return true;
		}
		iLength--;
	}

	const char cDisks[] = { 'C', CD_DISK_LETTER, BOOT_DISK_LETTER };
	for(uint uDisk = 0; uDisk < sizeof(cDisks); uDisk++)
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\" LIBRARY_DIRECTORY "\\%s", cDisks[uDisk], sName);
		if(FileExists(sOut))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What AttachOne() needs while it reads a library. Too much for the stack, because libraries can use each other.
typedef struct _tag_Attach_State {
	char sPath[APPLICATION_MAX_PATH];
	ELFFILE File;
	ELFIMAGE Image;
	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];
} ATTACHSTATE;

static uint AttachAll(const char *sApplication, const ELFIMAGE *pImage, LIBRARYSET *pSet, uint uDepth, LIBRARY **pUsed);

//Is it the version that the file was linked with?
static bool IsVersion(const ELFIMAGE *pImage, const ELFLIBRARY *pNeeded)
{
	return !pNeeded->sVersion || (pImage->sVersion && strcmp(pImage->sVersion, pNeeded->sVersion) == 0);
}

//Finds or loads a library whose file is open. Those that it uses go into the set first.
static uint AttachFile(const char *sApplication, const ELFLIBRARY *pNeeded, ATTACHSTATE *pState, LIBRARYSET *pSet, uint uDepth, LIBRARY **ppOut)
{
	//One that is in memory already says what it uses too, so the file is only read if that is not the same anymore.
	const byte *pBuildId = pState->File.BuildId;
	const LIBRARY *pSame = FindLoaded(pNeeded->sName, pBuildId, NULL);
	uint uResult = pSame ? (uint)PROCESS_EXITED : ReadElfImage(&pState->File, &pState->Image);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	const ELFIMAGE *pImage = pSame ? &pSame->Image : &pState->Image;
	if(!IsVersion(pImage, pNeeded))
	{
		return PROCESS_WRONG_LIBRARY;
	}
	uResult = AttachAll(sApplication, pImage, pSet, uDepth + 1, pState->pUsed);
	if(uResult != PROCESS_EXITED || (*ppOut = FindLoaded(pNeeded->sName, pBuildId, pState->pUsed)))
	{
		return uResult;
	}
	if(pSame && (uResult = ReadElfImage(&pState->File, &pState->Image)) != PROCESS_EXITED)
	{
		return uResult;
	}
	return Add(pNeeded->sName, pBuildId, &pState->Image, pState->pUsed, pSet, ppOut);
}

//Adds one library to the set, after those that it uses.
static uint AttachOne(const char *sApplication, const ELFLIBRARY *pNeeded, LIBRARYSET *pSet, uint uDepth, LIBRARY **ppOut)
{
	if((*ppOut = FindInSet(pSet, pNeeded->sName)))
	{
		return IsVersion(&(*ppOut)->Image, pNeeded) ? PROCESS_EXITED : PROCESS_WRONG_LIBRARY;
	}

	ATTACHSTATE *pState = (ATTACHSTATE *)calloc(1, sizeof(ATTACHSTATE));
	if(!pState)
	{
		return PROCESS_NO_MEMORY;
	}
	uint uResult = PROCESS_NO_LIBRARY;
	if(FindFile(sApplication, pNeeded->sName, pState->sPath))
	{
		uResult = OpenElf(pState->sPath, ELFTYPE_LIBRARY, &pState->File);
		if(uResult == PROCESS_EXITED)
		{
			uResult = AttachFile(sApplication, pNeeded, pState, pSet, uDepth, ppOut);
			CloseElf(&pState->File);
		}
		uResult = (uResult == PROCESS_WRONG_VERSION || uResult == PROCESS_INVALID) ? (uint)PROCESS_WRONG_LIBRARY : uResult;
	}
	if(uResult == PROCESS_EXITED && pSet->uCount >= BINARY_MAX_LIBRARIES)
	{
		uResult = PROCESS_INVALID;
		if((*ppOut)->uUsers == 0)
		{
			FreeLibrary(*ppOut); //Release() does not know it.
		}
	}
	if(uResult == PROCESS_EXITED)
	{
		(*ppOut)->uUsers++;
		pSet->pLibraries[pSet->uCount++] = *ppOut;
	}
	FreeElfImage(&pState->Image);
	free(pState);
	return uResult;
}

//Adds all libraries that an image uses. pUsed gets them in the order of the image, and NULL after that.
static uint AttachAll(const char *sApplication, const ELFIMAGE *pImage, LIBRARYSET *pSet, uint uDepth, LIBRARY **pUsed)
{
	if(uDepth > LIBRARY_MAX_DEPTH)
	{
		return PROCESS_INVALID; //They use each other in a circle. ApplicationBuilder does not make that.
	}
	memset(pUsed, 0, BINARY_MAX_LIBRARIES * sizeof(LIBRARY *));
	for(uint uLibrary = 0; uLibrary < pImage->uLibraries; uLibrary++)
	{
		const uint uResult = AttachOne(sApplication, &pImage->Libraries[uLibrary], pSet, uDepth, &pUsed[uLibrary]);
		if(uResult != PROCESS_EXITED)
		{
			if(!pSet->sFailed[0])
			{
				strcpy(pSet->sFailed, pImage->Libraries[uLibrary].sName);
			}
			return uResult;
		}
	}
	return PROCESS_EXITED;
}

uint Libraries::Attach(const char *sApplication, ELFIMAGE *pImage, LIBRARYSET *pSet)
{
	LIBRARY *pUsed[BINARY_MAX_LIBRARIES];
	const uint uResult = AttachAll(sApplication, pImage, pSet, 1, pUsed);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	if(Bind(pImage, PROCESS_IMAGE_ADDRESS, pUsed, pSet))
	{
		return PROCESS_EXITED;
	}
	return pSet->sFailed[0] ? PROCESS_WRONG_LIBRARY : PROCESS_INVALID;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Libraries::AreCurrent(const char *sApplication, const LIBRARYSET *pSet)
{
	bool bSame = true;
	for(uint uLibrary = 0; uLibrary < pSet->uCount && bSame; uLibrary++)
	{
		const LIBRARY *pLibrary = pSet->pLibraries[uLibrary];
		char sPath[APPLICATION_MAX_PATH];
		ELFFILE File;
		bSame = FindFile(sApplication, pLibrary->sName, sPath) && OpenElf(sPath, ELFTYPE_LIBRARY, &File) == PROCESS_EXITED;
		if(bSame)
		{
			bSame = memcmp(File.BuildId, (void *)pLibrary->BuildId, BUILD_ID_SIZE) == 0;
			CloseElf(&File);
		}
	}
	return bSame;
}

void Libraries::CountProcess(const LIBRARYSET *pSet, bool bStarts)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		pSet->pLibraries[uLibrary]->uProcesses += bStarts ? 1 : -1;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Libraries::Map(PAGEENTRY *pSpace, const LIBRARYSET *pSet)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		const LIBRARY *pLibrary = pSet->pLibraries[uLibrary];
		if(!Paging_MapImage(pSpace, pLibrary->uAddress, pLibrary->Image.pMemory, pLibrary->Image.uSharedBytes,
			pLibrary->Image.uDataBytes, pLibrary->Image.uMemoryBytes))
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
		if(--pLibrary->uUsers == 0)
		{
			Serial->Log("Library %s is not used anymore", pLibrary->sName);
			FreeLibrary(pLibrary);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint PrivateBytesOf(const LIBRARY *pLibrary)
{
	return WholePages(pLibrary->Image.uMemoryBytes - pLibrary->Image.uSharedBytes) * MEMORY_PAGE_SIZE;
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
			pInfo->uSharedBytes = pLibrary->Image.uSharedBytes;
			pInfo->uPrivateBytes = PrivateBytesOf(pLibrary);
			pInfo->uProcesses = pLibrary->uProcesses;
		}
	}
	return uCount;
}

uint Libraries::ListModules(const LIBRARYSET *pSet, DEBUGMODULE *pOut, uint uMaxCount)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount && uLibrary < uMaxCount; uLibrary++)
	{
		const LIBRARY *pLibrary = pSet->pLibraries[uLibrary];
		memset(&pOut[uLibrary], 0, sizeof(pOut[uLibrary]));
		strcpy(pOut[uLibrary].sName, pLibrary->sName);
		pOut[uLibrary].uAddress = pLibrary->uAddress - pLibrary->Image.uBase;
		pOut[uLibrary].uStart = pLibrary->uAddress;
		pOut[uLibrary].uBytes = pLibrary->Image.uMemoryBytes;
	}
	return pSet->uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *Libraries::Find(const LIBRARYSET *pSet, uintptr_t uAddress, uint *pOffset)
{
	for(uint uLibrary = 0; uLibrary < pSet->uCount; uLibrary++)
	{
		const LIBRARY *pLibrary = pSet->pLibraries[uLibrary];
		if(uAddress >= pLibrary->uAddress && uAddress - pLibrary->uAddress < pLibrary->Image.uMemoryBytes)
		{
			*pOffset = (uint)(uAddress - pLibrary->uAddress);
			return pLibrary->sName;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADFILES_CPP_
#define _LOADFILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LoadFiles.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "LoadFiles.h"
#include "MemoryManager.h"

#include "../FileSystems/Drives.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MEMORY_HANDLE		0x20000000u		//Of a file in the set, plus its number. FileManager has no handles like that.
#define MAX_FILE_SIZE		(256u * ONEMEGABYTE)
#define MAX_SET_FILES		256				//An application looks for each of its libraries in two directories.

typedef struct _tag_Loaded_File {
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	bool bExists;
	byte *pData;
	struct _tag_Loaded_File *pNext;
} LOADEDFILE;

struct _tag_Load_Set {
	LOADEDFILE *pFirst;			//The last one that was read.
	uint uCount;
	char sMissing[APPLICATION_MAX_PATH];
};

static LOADSET *gpSet;			//Of the thread that has gStorageLock.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LOADSET *LoadFiles::Begin(const char *sApplication)
{
	return Drives::Has(sApplication) ? (LOADSET *)calloc(1, sizeof(LOADSET)) : NULL;
}

void LoadFiles::Use(LOADSET *pSet)
{
	gpSet = pSet;
}

bool LoadFiles::IsMissing(const LOADSET *pSet)
{
	return pSet && pSet->sMissing[0];
}

void LoadFiles::End(LOADSET *pSet)
{
	while(pSet && pSet->pFirst)
	{
		LOADEDFILE *pFile = pSet->pFirst;
		pSet->pFirst = pFile->pNext;
		if(pFile->pData)
		{
			free(pFile->pData);
		}
		free(pFile);
	}
	if(pSet)
	{
		free(pSet);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All of a file of a drive. NULL if it could not be read.
static byte *ReadAll(const char *sPath, uint uSize)
{
	byte *pData = (byte *)malloc(uSize);
	const uint uHandle = pData ? Drives::OpenFile(sPath, FILE_READ) : 0;
	const bool bRead = uHandle && Drives::ReadFile(uHandle, pData, uSize) == uSize;
	if(uHandle)
	{
		(void)Drives::CloseFile(uHandle);
	}
	if(!bRead && pData)
	{
		free(pData);
	}
	return bRead ? pData : NULL;
}

bool LoadFiles::Fetch(LOADSET *pSet)
{
	if(!IsMissing(pSet) || pSet->uCount >= MAX_SET_FILES)
	{
		return false;
	}
	LOADEDFILE *pFile = (LOADEDFILE *)calloc(1, sizeof(LOADEDFILE));
	if(!pFile)
	{
		return false;
	}
	strcpy(pFile->sPath, pSet->sMissing);
	pSet->sMissing[0] = '\0';
	const bool bIsFile = Drives::GetFileInfo(pFile->sPath, &pFile->Info) && !(pFile->Info.uAttributes & FILEATTRIB_DIRECTORY);
	if(bIsFile && pFile->Info.uSize && pFile->Info.uSize <= MAX_FILE_SIZE)
	{
		pFile->pData = ReadAll(pFile->sPath, (uint)pFile->Info.uSize);
		pFile->bExists = pFile->pData != NULL;
	}
	pFile->pNext = pSet->pFirst;
	pSet->pFirst = pFile;
	pSet->uCount++;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds a file of a drive in the set. If it is not there, this remembers that it is missing.
static LOADEDFILE *Find(const char *sPath)
{
	LOADEDFILE *pFile = gpSet ? gpSet->pFirst : NULL;
	while(pFile && strcmpi(pFile->sPath, sPath) != 0)
	{
		pFile = pFile->pNext;
	}
	if(!pFile && gpSet && !gpSet->sMissing[0] && strlen(sPath) < APPLICATION_MAX_PATH)
	{
		strcpy(gpSet->sMissing, sPath);
	}
	return (pFile && pFile->bExists) ? pFile : NULL;
}

//The number of a file in the set, counted from the oldest one: that does not change when there are more.
static LOADEDFILE *FromHandle(uint uHandle)
{
	uint uNumber = gpSet ? gpSet->uCount : 0;
	for(LOADEDFILE *pFile = gpSet ? gpSet->pFirst : NULL; pFile; pFile = pFile->pNext, uNumber--)
	{
		if((MEMORY_HANDLE | uNumber) == uHandle)
		{
			return pFile;
		}
	}
	return NULL;
}

bool LoadFiles::GetInfo(const char *sPath, SYSFILEINFO *pOut)
{
	if(!Drives::Has(sPath))
	{
		return Files->GetFileInfo(sPath, pOut);
	}
	const LOADEDFILE *pFile = Find(sPath);
	if(pFile)
	{
		*pOut = pFile->Info;
	}
	return pFile != NULL;
}

uint LoadFiles::Open(const char *sPath)
{
	if(!Drives::Has(sPath))
	{
		return Files->OpenFile(sPath, FILE_READ);
	}
	const LOADEDFILE *pFile = Find(sPath);
	uint uNumber = gpSet ? gpSet->uCount : 0;
	for(LOADEDFILE *pOther = gpSet ? gpSet->pFirst : NULL; pOther && pOther != pFile; pOther = pOther->pNext)
	{
		uNumber--;
	}
	return pFile ? (MEMORY_HANDLE | uNumber) : 0;
}

bool LoadFiles::ReadAt(uint uHandle, ui64 uOffset, void *pOut, uint uBytes)
{
	if((uHandle & ~0xFFFFu) != MEMORY_HANDLE)
	{
		return Files->SeekFile(uHandle, uOffset) && Files->ReadFile(uHandle, pOut, uBytes) == uBytes;
	}
	const LOADEDFILE *pFile = FromHandle(uHandle);
	if(!pFile || uOffset > pFile->Info.uSize || uBytes > pFile->Info.uSize - uOffset)
	{
		return false;
	}
	memcpy(pOut, pFile->pData + uOffset, uBytes);
	return true;
}

void LoadFiles::Close(uint uHandle)
{
	if((uHandle & ~0xFFFFu) != MEMORY_HANDLE)
	{
		(void)Files->CloseFile(uHandle);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGES_CPP_
#define _IMAGES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Images.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Images.h"
#include "MemoryManager.h"

#include "../Drivers/SerialPort.h"

#define UNUSED_PART		8	//At most 1/8 of the memory is for applications that no process runs.

struct _tag_Application_Image {
	APPLICATIONIMAGE *pNext;	//All of them, the last one that a process started with first.
	byte BuildId[BUILD_ID_SIZE];
	bool bBuildId;				//Otherwise nothing says if another file is the same, and it is freed with its process.
	ELFIMAGE Image;
	LIBRARYSET Libraries;		//These stay in memory as long as the image.
	uint uProcesses;
};

static APPLICATIONIMAGE *gImages;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Unlink(APPLICATIONIMAGE *pImage)
{
	for(APPLICATIONIMAGE **ppLink = &gImages; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pImage)
		{
			*ppLink = pImage->pNext;
			return;
		}
	}
}

static void FreeImage(APPLICATIONIMAGE *pImage)
{
	Unlink(pImage);
	FreeElfImage(&pImage->Image);
	Libraries::Release(&pImage->Libraries);
	free(pImage);
}

bool Images::FreeUnused(void)
{
	bool bFreed = false;
	for(APPLICATIONIMAGE *pImage = gImages; pImage; )
	{
		APPLICATIONIMAGE *pNext = pImage->pNext;
		if(!pImage->uProcesses)
		{
			FreeImage(pImage);
			bFreed = true;
		}
		pImage = pNext;
	}
	return bFreed;
}

//Keeps those that were used last, as far as there is room for them.
static void LimitUnused(void)
{
	const ui64 uLimit = (ui64)Mem->Pages.uCount * Mem->Pages.uSize / UNUSED_PART;
	ui64 uBytes = 0;
	for(APPLICATIONIMAGE *pImage = gImages; pImage; )
	{
		APPLICATIONIMAGE *pNext = pImage->pNext;
		if(!pImage->uProcesses)
		{
			uBytes += pImage->Image.uDataBytes;
			if(uBytes > uLimit || !pImage->bBuildId)
			{
				uBytes -= pImage->Image.uDataBytes;
				FreeImage(pImage);
			}
		}
		pImage = pNext;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The one of an open file, with the libraries that it would get now.
static APPLICATIONIMAGE *FindLoaded(const char *sPath, const ELFFILE *pFile)
{
	for(APPLICATIONIMAGE *pImage = gImages; pImage && pFile->bBuildId; pImage = pImage->pNext)
	{
		if(pImage->bBuildId && memcmp(pImage->BuildId, (void *)pFile->BuildId, BUILD_ID_SIZE) == 0 && Libraries::AreCurrent(sPath, &pImage->Libraries))
		{
			return pImage;
		}
	}
	return NULL;
}

static uint Load(const char *sPath, const ELFFILE *pFile, APPLICATIONIMAGE **ppOut, char *sFailed)
{
	APPLICATIONIMAGE *pImage = (APPLICATIONIMAGE *)calloc(1, sizeof(APPLICATIONIMAGE));
	if(!pImage)
	{
		return PROCESS_NO_MEMORY;
	}
	memcpy(pImage->BuildId, (void *)pFile->BuildId, BUILD_ID_SIZE);
	pImage->bBuildId = pFile->bBuildId;
	uint uResult = ReadElfImage(pFile, &pImage->Image);
	if(uResult == PROCESS_EXITED && pImage->Image.uMemoryBytes > PROCESS_LIMIT_ADDRESS - PROCESS_IMAGE_ADDRESS - PROCESS_STACK_MAX)
	{
		uResult = PROCESS_NO_MEMORY;
	}
	if(uResult == PROCESS_EXITED)
	{
		uResult = Libraries::Attach(sPath, &pImage->Image, &pImage->Libraries);
	}
	if(uResult != PROCESS_EXITED)
	{
		strcpy(sFailed, pImage->Libraries.sFailed);
		FreeImage(pImage);
		return uResult;
	}
	*ppOut = pImage;
	return PROCESS_EXITED;
}

uint Images::Attach(const char *sPath, APPLICATIONIMAGE **ppOut, char *sFailed)
{
	ELFFILE File;
	sFailed[0] = '\0';
	uint uResult = OpenElf(sPath, ELFTYPE_APPLICATION, &File);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	*ppOut = FindLoaded(sPath, &File);
	if(!*ppOut)
	{
		uResult = Load(sPath, &File, ppOut, sFailed);
		if(uResult == PROCESS_NO_MEMORY && FreeUnused())
		{
			uResult = Load(sPath, &File, ppOut, sFailed);
		}
	}
	CloseElf(&File);
	if(uResult != PROCESS_EXITED)
	{
		return uResult;
	}
	Unlink(*ppOut);
	(*ppOut)->pNext = gImages;
	gImages = *ppOut;
	(*ppOut)->uProcesses++;
	Libraries::CountProcess(&(*ppOut)->Libraries, true);
	return PROCESS_EXITED;
}

void Images::Release(APPLICATIONIMAGE *pImage)
{
	pImage->uProcesses--;
	Libraries::CountProcess(&pImage->Libraries, false);
	LimitUnused();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Images::ListModules(const APPLICATIONIMAGE *pImage, DEBUGMODULE *pOut, uint uMaxCount)
{
	if(uMaxCount)
	{
		memset(pOut, 0, sizeof(*pOut));
		pOut->uStart = PROCESS_IMAGE_ADDRESS;
		pOut->uBytes = pImage->Image.uMemoryBytes;
	}
	return 1 + Libraries::ListModules(&pImage->Libraries, pOut + 1, uMaxCount ? uMaxCount - 1 : 0);
}

PAGEENTRY *Images::Map(const APPLICATIONIMAGE *pImage)
{
	const ELFIMAGE *pElf = &pImage->Image;
	PAGEENTRY *pSpace = Paging_CreateSpace(PrivateBytes(pImage));
	if(pSpace && (!Paging_MapImage(pSpace, PROCESS_IMAGE_ADDRESS, pElf->pMemory, pElf->uSharedBytes, pElf->uDataBytes, pElf->uMemoryBytes)
		|| !Libraries::Map(pSpace, &pImage->Libraries)))
	{
		Paging_FreeSpace(pSpace);
		return NULL;
	}
	return pSpace;
}

uintptr_t Images::Entry(const APPLICATIONIMAGE *pImage)
{
	return PROCESS_IMAGE_ADDRESS + pImage->Image.uEntry;
}

uint Images::PrivateBytes(const APPLICATIONIMAGE *pImage)
{
	const uint uBytes = pImage->Image.uMemoryBytes - pImage->Image.uSharedBytes;
	return (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE * MEMORY_PAGE_SIZE + Libraries::PrivateBytes(&pImage->Libraries);
}

const LIBRARYSET *Images::LibrariesOf(const APPLICATIONIMAGE *pImage)
{
	return &pImage->Libraries;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

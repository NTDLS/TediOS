////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_ICONS_CPP_
#define _IMAGING_ICONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Icons.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ICONS_FOLDER		"System\\Icons"

typedef struct _tag_Icon_Entry {
	char sName[ICONS_MAX_NAME];
	int iSize;
	Image *pImage;				//NULL if there is no such file, or it could not be read.
	struct _tag_Icon_Entry *pNext;
} ICONENTRY;

//All zero at the start: no constructors.
static Mutex IconsLock;
static ICONENTRY *pIconList;
static bool bFolderSearched;
static char sIconFolder[PROGRAM_MAX_PATH];		//Empty if there is none.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Sets sIconFolder. The lock must be held.
static void FindFolder(void)
{
	bFolderSearched = true;
	if(!FindSystemFile(ICONS_FOLDER, sIconFolder))
	{
		sIconFolder[0] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Letters, digits and "_", with a "\" between the names of directories. No dots, so that a name can not leave the directory of the icons.
static bool IsValidName(const char *sName)
{
	if(!sName || !sName[0] || strlen(sName) >= ICONS_MAX_NAME)
	{
		return false;
	}
	for(const char *sChar = sName; *sChar; sChar++)
	{
		const char c = *sChar;
		if(c == '\\' && sChar > sName && sChar[-1] != '\\' && sChar[1])
		{
			continue;
		}
		if(!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *Icons::Folder(void)
{
	MutexGuard Guard(&IconsLock);
	if(!bFolderSearched)
	{
		FindFolder();
	}
	return sIconFolder[0] ? sIconFolder : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Image *Icons::Get(const char *sName, int iSize)
{
	if(!IsValidName(sName) || iSize <= 0 || iSize > IMAGE_MAX_SIZE)
	{
		return NULL;
	}

	MutexGuard Guard(&IconsLock);

	for(ICONENTRY *pEntry = pIconList; pEntry; pEntry = pEntry->pNext)
	{
		if(pEntry->iSize == iSize && strcmpi(pEntry->sName, sName) == 0)
		{
			return pEntry->pImage;
		}
	}

	ICONENTRY *pEntry = (ICONENTRY *)malloc(sizeof(ICONENTRY));
	if(!pEntry)
	{
		return NULL; //Not remembered, so it is tried again.
	}
	strcpy(pEntry->sName, sName);
	pEntry->iSize = iSize;
	pEntry->pImage = NULL;

	if(!bFolderSearched)
	{
		FindFolder();
	}
	if(sIconFolder[0])
	{
		char sPath[PROGRAM_MAX_PATH];
		snprintf(sPath, sizeof(sPath), "%s\\%s_%d.png", sIconFolder, sName, iSize);

		Image *pImage = new Image();
		if(pImage->Load(sPath))
		{
			pEntry->pImage = pImage;
		}
		else{
			delete pImage;
		}
	}

	pEntry->pNext = pIconList;
	pIconList = pEntry;
	return pEntry->pImage;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

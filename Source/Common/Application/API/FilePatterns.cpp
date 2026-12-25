////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILEPATTERNS_CPP_
#define _API_FILEPATTERNS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files with a name like "*.txt", see FileSystem.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "FileSystem.h"
#include "Applications.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FIRST_MATCHES	64		//Space for this many files, it doubles when there are more.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::HasPattern(const char *sPath)
{
	return IndexOf(sPath, '*') >= 0 || IndexOf(sPath, '?') >= 0;
}

bool FileSystem::MatchesPattern(const char *sName, const char *sPattern)
{
	if(strcmp(sPattern, "*.*") == 0)
	{
		return true;	//Everywhere else that is all files, also those without a dot.
	}
	//After a * that did not fit, try again with one more character for it. Only the last * matters.
	const char *sStar = NULL;
	const char *sRetry = NULL;
	while(*sName)
	{
		if(*sPattern == '*')
		{
			sStar = ++sPattern;
			sRetry = sName;
		}
		else if(*sPattern == '?' || (*sPattern && ToLower(*sPattern) == ToLower(*sName)))
		{
			sPattern++;
			sName++;
		}
		else if(sStar)
		{
			sPattern = sStar;
			sName = ++sRetry;
		}
		else{
			return false;
		}
	}
	while(*sPattern == '*')
	{
		sPattern++;
	}
	return *sPattern == '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts the item where it belongs in a heap: every item comes after the two below it.
static void SiftDown(SYSFILEINFO *pItems, uint uItem, uint uCount)
{
	const SYSFILEINFO Item = pItems[uItem];
	for(uint uChild; (uChild = uItem * 2 + 1) < uCount; uItem = uChild)
	{
		uChild += (uChild + 1 < uCount && strcmpi(pItems[uChild + 1].sName, pItems[uChild].sName) > 0) ? 1 : 0;
		if(strcmpi(pItems[uChild].sName, Item.sName) <= 0)
		{
			break;
		}
		pItems[uItem] = pItems[uChild];
	}
	pItems[uItem] = Item;
}

static void SortByName(SYSFILEINFO *pItems, uint uCount)
{
	for(uint uItem = uCount / 2; uItem > 0; uItem--)
	{
		SiftDown(pItems, uItem - 1, uCount);
	}
	for(uint uEnd = uCount; uEnd > 1; uEnd--)
	{
		const SYSFILEINFO Last = pItems[uEnd - 1];
		pItems[uEnd - 1] = pItems[0];
		pItems[0] = Last;
		SiftDown(pItems, 0, uEnd - 1);
	}
}

SYSFILEINFO *FileSystem::ListMatches(const char *sPath, uint *pCount)
{
	char sDirectory[APPLICATION_MAX_PATH];
	*pCount = 0;
	const int iSlash = LastIndexOf(sPath, '\\');
	if(iSlash < 0 || strlen(sPath) >= sizeof(sDirectory))
	{
		return NULL;
	}
	strcpy(sDirectory, sPath);
	sDirectory[iSlash + (iSlash == 2 ? 1 : 0)] = '\0';	//"C:\" keeps it.

	uint uSpace = FIRST_MATCHES;
	uint uPosition = 0;
	SYSFILEINFO *pItems = (SYSFILEINFO *)malloc(uSpace * sizeof(SYSFILEINFO));
	while(pItems)
	{
		//Into the free part. What does not match is overwritten by the next one.
		const uint uGot = ReadDirectory(sDirectory, &uPosition, pItems + *pCount, uSpace - *pCount);
		if(uGot == FILE_ERROR)
		{
			free(pItems);
			*pCount = 0;
			return NULL;
		}
		if(uGot == 0)
		{
			SortByName(pItems, *pCount);
			return pItems;
		}
		const uint uFirst = *pCount;
		for(uint uItem = uFirst; uItem < uFirst + uGot; uItem++)
		{
			if(MatchesPattern(pItems[uItem].sName, sPath + iSlash + 1))
			{
				if(uItem != *pCount)
				{
					pItems[*pCount] = pItems[uItem];
				}
				(*pCount)++;
			}
		}
		if(*pCount == uSpace)
		{
			uSpace *= 2;
			SYSFILEINFO *pMore = (SYSFILEINFO *)realloc(pItems, uSpace * sizeof(SYSFILEINFO));
			if(!pMore)
			{
				free(pItems);
			}
			pItems = pMore;
		}
	}
	*pCount = 0;
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first uLength characters of both are the same, without looking at capitals, and the name ends there in both.
static bool HasSameStart(const char *sPath, const char *sOther, uint uLength)
{
	return strnicmp(sPath, sOther, uLength) == 0 && (sOther[uLength] == '\\' || sOther[uLength] == '\0');
}

void FileSystem::RealCase(char *sPath)
{
	if(!sPath[0] || sPath[1] != ':' || sPath[2] != '\\')
	{
		return;
	}
	sPath[0] = ToUpper(sPath[0]);

	//The drive of another system only gives back the name that it was asked for, so its directories have to be read. The names in the current directory
	//	are known already.
	SYSDISKINFO Disks[26];
	const uint uDisks = ListDisks(Disks, sizeof(Disks) / sizeof(Disks[0]));
	bool bServed = false;
	for(uint uDisk = 0; uDisk < uDisks && uDisk < sizeof(Disks) / sizeof(Disks[0]); uDisk++)
	{
		bServed = bServed || (Disks[uDisk].cLetter == sPath[0] && Disks[uDisk].uType == DISKTYPE_SERVED);
	}
	const char *sCurrent = bServed ? GetCurrentDirectory() : "";

	for(char *sName = sPath + 3; *sName; )
	{
		const int iSlash = IndexOf(sName, '\\');
		const uint uLength = (iSlash >= 0) ? (uint)iSlash : strlen(sName);
		const uint uPath = (uint)(sName - sPath) + uLength;
		const char cEnd = sPath[uPath];
		sPath[uPath] = '\0';
		if(uPath <= strlen(sCurrent) && HasSameStart(sPath, sCurrent, uPath))
		{
			memcpy(sName, sCurrent + (sName - sPath), uLength);
		}
		else{
			SYSFILEINFO Info;
			Info.sName[0] = '\0';
			if(bServed)
			{
				uint uCount;
				SYSFILEINFO *pFound = ListMatches(sPath, &uCount);
				if(pFound && uCount)
				{
					Info = pFound[0];
				}
				free(pFound);
			}
			else if(!GetFileInfo(sPath, &Info))
			{
				Info.sName[0] = '\0';
			}
			if(strcmpi(Info.sName, sName) == 0)
			{
				memcpy(sName, Info.sName, uLength);
			}
		}
		sPath[uPath] = cEnd;
		sName += uLength + (cEnd ? 1 : 0);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

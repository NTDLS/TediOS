////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PHYSICALDISKS_CPP_
#define _PHYSICALDISKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See "PhysicalDisks.h".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"

#include "PhysicalDisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The drive letter that the application was started from, in upper case, 0 if it has none.
static char ApplicationDrive(void)
{
	const char *sPath = GetApplicationPath();
	return (sPath && sPath[0] && sPath[1] == ':') ? ToUpper(sPath[0]) : 0;
}

//Writes the text of an error, when the application wants one.
static void SetError(char *sError, uint uErrorSize, const char *sText)
{
	if(sError && uErrorSize)
	{
		snprintf(sError, uErrorSize, "%s", sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint PhysicalDisks::List(PHYSICALDISK *pOut, uint uMax)
{
	uint uCount = 0;

	ATAATTACHEDINFO ADI;
	ATADisks::GetADI(&ADI);
	for(ushort uChannel = 0; uChannel < ADI.uChannels; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < ADI.Channel[uChannel].uMaxDisks; uDisk++)
		{
			if(ADI.Channel[uChannel].Disk[uDisk].bPresent && uCount < uMax)
			{
				PHYSICALDISK *pDisk = &pOut[uCount++];
				pDisk->uChannel = uChannel;
				pDisk->uDisk = uDisk;
				pDisk->cLetter = 0;
				pDisk->bSystem = false;
				memcpy(&pDisk->Info, &ADI.Channel[uChannel].Disk[uDisk], sizeof(ATADISKINFO));
			}
		}
	}
	ATADisks::DestroyADI(&ADI);

	//The letters of the formatted disks, and which of them the application runs from.
	const char cApplication = ApplicationDrive();
	char sPath[4] = "C:\\";
	for(char cLetter = 'C'; cLetter <= 'Z'; cLetter++)
	{
		SYSSFSDISKINFO Info;
		sPath[0] = cLetter;
		if(cLetter == BOOT_DISK_LETTER || !FileSystem::GetDisk(sPath, &Info))
		{
			continue;
		}
		for(uint uIndex = 0; uIndex < uCount; uIndex++)
		{
			if(pOut[uIndex].uChannel == Info.uChannel && pOut[uIndex].uDisk == Info.uDisk)
			{
				pOut[uIndex].cLetter = Info.cIdentifier;
				pOut[uIndex].bSystem = (ToUpper(Info.cIdentifier) == cApplication);
			}
		}
	}
	return uCount;
}

//Like "C:  255.94 MB  Virtual HD", or "--" instead of the letter if it is not formatted.
void PhysicalDisks::Describe(const PHYSICALDISK *pDisk, char *sOut, int iMaxOut)
{
	char sSize[32];
	FriendlySize(sSize, sizeof(sSize), pDisk->Info.uCapacity, 2);

	char sLetter[4] = "--";
	if(pDisk->cLetter)
	{
		sLetter[0] = pDisk->cLetter;
		sLetter[1] = ':';
	}

	//printf has no widths for text, so add the spaces here to keep the columns straight.
	char sColumns[64];
	memset(sColumns, ' ', sizeof(sColumns));
	memcpy(sColumns, sLetter, strlen(sLetter));
	const int iSize = strlen(sSize) < 12 ? strlen(sSize) : 12;
	memcpy(sColumns + 4 + 12 - iSize, sSize, iSize);
	sColumns[4 + 12 + 2] = '\0';

	snprintf(sOut, iMaxOut, "%s%s", sColumns, pDisk->Info.sModel);
}

bool PhysicalDisks::Find(const char *sName, PHYSICALDISK *pOut)
{
	PHYSICALDISK Disks[PHYSICALDISK_MAX];
	const uint uCount = List(Disks, PHYSICALDISK_MAX);
	if(!sName || !*sName)
	{
		return false;
	}

	const bool bLetter = !(sName[0] >= '0' && sName[0] <= '9');
	const uint uNumber = bLetter ? 0 : (uint)atoi(sName);
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		const bool bSame = bLetter
			? (Disks[uIndex].cLetter && ToUpper(Disks[uIndex].cLetter) == ToUpper(sName[0]) && (sName[1] == '\0' || (sName[1] == ':' && sName[2] == '\0')))
			: (uNumber == uIndex + 1);
		if(bSame)
		{
			*pOut = Disks[uIndex];
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes the letter and the system flag of the disk again, after what was done to it changed them.
void PhysicalDisks::Refresh(PHYSICALDISK *pDisk)
{
	PHYSICALDISK Disks[PHYSICALDISK_MAX];
	const uint uCount = List(Disks, PHYSICALDISK_MAX);
	pDisk->cLetter = 0;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		if(Disks[uIndex].uChannel == pDisk->uChannel && Disks[uIndex].uDisk == pDisk->uDisk)
		{
			pDisk->cLetter = Disks[uIndex].cLetter;
			pDisk->bSystem = Disks[uIndex].bSystem;
		}
	}
}

bool PhysicalDisks::Format(PHYSICALDISK *pDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData, char *sError, uint uErrorSize)
{
	SetError(sError, uErrorSize, "");
	Refresh(pDisk); //Is it still the disk that it was, and still not the system one?
	if(pDisk->bSystem)
	{
		SetError(sError, uErrorSize, "TediOS runs from this disk, it can not be formatted. Start TediOS from the CD or from another disk.");
		return false;
	}
	if(!FileSystem::FormatDisk(pDisk->uChannel, pDisk->uDisk, pCallback, pUserData))
	{
		SetError(sError, uErrorSize, FileSystem::LastErrorText());
		Refresh(pDisk);
		return false;
	}
	Refresh(pDisk);
	return true;
}

bool PhysicalDisks::Wipe(PHYSICALDISK *pDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData, char *sError, uint uErrorSize)
{
	SetError(sError, uErrorSize, "");
	Refresh(pDisk);
	if(pDisk->bSystem)
	{
		SetError(sError, uErrorSize, "TediOS runs from this disk, it can not be wiped. Start TediOS from the CD or from another disk.");
		return false;
	}
	const bool bWiped = ATADisks::ZeroDisk(pDisk->uChannel, pDisk->uDisk, pCallback, pUserData);
	if(!bWiped)
	{
		SetError(sError, uErrorSize, Keyboard::KillCommand() ? "Wiping was stopped, format the disk to use it." : "The disk reported an error.");
	}
	Refresh(pDisk);
	return bWiped;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

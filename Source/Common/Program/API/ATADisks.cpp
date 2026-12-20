////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_ATADISKS_CPP_
#define _API_ATADISKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ATADisks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "ATADisks.h"
#include "Heap.h"
#include "Keyboard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void ATADisks::GetADI(ATAATTACHEDINFO *pADI)
{
	pADI->uChannels = SysCall(SYS_ATA_GETCHANNELCOUNT);
	pADI->Channel = (ATACHANNELINFO *)calloc(sizeof(ATACHANNELINFO), pADI->uChannels);

	for(ushort uChannel = 0; uChannel < pADI->uChannels; uChannel++)
	{
		ATACHANNELINFO *pChannel = &pADI->Channel[uChannel];

		SYSCHANNELINFO Info;
		memset(&Info, 0, sizeof(Info));
		SysCall(SYS_ATA_GETCHANNEL, uChannel, (uintptr_t)&Info);

		pChannel->uDisks = Info.uDisks;
		pChannel->uMaxDisks = Info.uMaxDisks;
		pChannel->bPresent = Info.bPresent;
		pChannel->Disk = (ATADISKINFO *)calloc(sizeof(ATADISKINFO), ATA_DISKS_PER_CHANNEL);

		for(ushort uDisk = 0; uDisk < ATA_DISKS_PER_CHANNEL; uDisk++)
		{
			GetDisk(uChannel, uDisk, &pChannel->Disk[uDisk]); //Stays zeroed if there is no disk.
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ATADisks::DestroyADI(ATAATTACHEDINFO *pADI)
{
	if(pADI->Channel)
	{
		for(ushort uChannel = 0; uChannel < pADI->uChannels; uChannel++)
		{
			free(pADI->Channel[uChannel].Disk);
		}
		free(pADI->Channel);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::GetDisk(ushort uChannel, ushort uDisk, ATADISKINFO *pOut)
{
	return SysCall(SYS_ATA_GETDISK, uChannel, uDisk, (uintptr_t)pOut) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ZERO_SECTORS_PER_CALL 255 //The most that SYS_ATA_ZEROSECTORS takes.

bool ATADisks::ZeroDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData)
{
	ATADISKINFO Disk;
	if(!GetDisk(uChannel, uDisk, &Disk))
	{
		return false;
	}

	Keyboard::KillCommand(false); //Only a CTRL+C from now on stops it.
	if(pCallback)
	{
		pCallback(0, pUserData);
	}

	for(uint uSector = 0; uSector < Disk.uSectors; uSector += ZERO_SECTORS_PER_CALL)
	{
		uint uCount = Disk.uSectors - uSector; //The last one can be shorter.
		if(uCount > ZERO_SECTORS_PER_CALL)
		{
			uCount = ZERO_SECTORS_PER_CALL;
		}
		if(Keyboard::KillCommand() || !SysCall(SYS_ATA_ZEROSECTORS, uChannel, uDisk, uSector, uCount))
		{
			return false;
		}
		if(pCallback)
		{
			pCallback(((float)uSector / (float)Disk.uSectors) * 100.0f, pUserData);
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ATADisks::Debug(void)
{
	SysCall(SYS_ATA_DEBUG);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

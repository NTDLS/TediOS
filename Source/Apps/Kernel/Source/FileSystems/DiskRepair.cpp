////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISKREPAIR_CPP_
#define _DISKREPAIR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of SimpleFileSystem that repairs disks, for programs like ScanDisk. The program decides what has to be changed, and
        the kernel only makes sure that nothing else happens to the disk between looking at it and changing it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "../Drivers/ATADisks.h"

#include "SimpleFileSystem.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::Repair(SFSENUMDISK *pDisk, SFSREPAIR *pRepair)
{
	this->uLastError = SFSERROR_NONE;

	if(!this->IsWritable(pDisk))
	{
		return false;
	}
	if(pRepair->uChanges != pDisk->uChanges)
	{
		return this->Fail(SFSERROR_CHANGED);
	}
	//An open file remembers where its blocks and its entry are.
	for(uint uFile = 0; uFile < SFS_MAX_OPEN_FILES; uFile++)
	{
		if(this->Files[uFile].pDisk == pDisk)
		{
			return this->Fail(SFSERROR_IN_USE);
		}
	}

	pRepair->uLostSectors = 0;
	bool bResult;
	switch(pRepair->uAction)
	{
		case SFSREPAIR_LINKS:	bResult = this->RepairLinks(pDisk, pRepair); break;
		case SFSREPAIR_ENTRY:	bResult = this->RepairEntry(pDisk, pRepair); break;
		case SFSREPAIR_COPY:	bResult = this->RepairCopy(pDisk, pRepair); break;
		default:
			return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	pRepair->uChanges = pDisk->uChanges;
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::RepairLinks(SFSENUMDISK *pDisk, const SFSREPAIR *pRepair)
{
	const uint uFirst = pRepair->uBlock;
	const uint uValue = pRepair->uValue;
	const uint uRoot = pDisk->SB.uRootBlock;

	if(pRepair->uCount == 0 || uFirst >= pDisk->SB.uTotalBlocks || pRepair->uCount > pDisk->SB.uTotalBlocks - uFirst)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	const uint uEnd = uFirst + pRepair->uCount;

	if(uFirst < uRoot)
	{
		//The boot area and the map itself.
		if(uEnd > uRoot || uValue != SFSMAP_RESERVED)
		{
			return this->Fail(SFSERROR_INVALID_PARAMETER);
		}
	}
	else if(uValue != SFSMAP_END && (uValue <= uRoot || uValue >= pDisk->SB.uTotalBlocks)
		&& (uFirst == uRoot || (uValue != SFSMAP_FREE && uValue != SFSMAP_BAD)))
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	pDisk->bFreeBlocksKnown = false;
	for(uint uBlock = uFirst; uBlock < uEnd; uBlock++)
	{
		if(!this->LoadMap(pDisk, uBlock))
		{
			return false;
		}
		pDisk->pMap[uBlock % (pDisk->SB.uBlockSize / sizeof(uint))] = uValue;

		//Each sector once, when its last entry is changed.
		if((uBlock + 1 == uEnd || (uBlock + 1) % (SECTOR_SIZE / sizeof(uint)) == 0) && !this->WriteMapSector(pDisk, uBlock))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::RepairEntry(SFSENUMDISK *pDisk, const SFSREPAIR *pRepair)
{
	if(!this->IsFileBlock(pDisk, pRepair->uBlock) || pRepair->uIndex >= pDisk->SB.uBlockSize / sizeof(INDEXENTRY))
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	SFSLOCATION Location;
	Location.uBlock = pRepair->uBlock;
	Location.uIndex = pRepair->uIndex;
	return this->WriteEntry(pDisk, &Location, &pRepair->Entry);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SimpleFileSystem::RepairCopy(SFSENUMDISK *pDisk, SFSREPAIR *pRepair)
{
	uint uValue;
	if(!this->IsFileBlock(pDisk, pRepair->uBlock) || !this->GetMap(pDisk, pRepair->uValue, &uValue) || uValue != SFSMAP_FREE)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}

	const uint uSectors = pDisk->SB.uSectorsPerBlock;
	if(!this->ReadSectors(pDisk, pRepair->uBlock * uSectors, uSectors, this->pData))
	{
		//Save what is left of it.
		for(uint uSector = 0; uSector < uSectors; uSector++)
		{
			byte *pSector = this->pData + uSector * SECTOR_SIZE;
			if(!this->ReadSectors(pDisk, pRepair->uBlock * uSectors + uSector, 1, pSector))
			{
				memset(pSector, 0, SECTOR_SIZE);
				pRepair->uLostSectors++;
			}
		}
	}
	return this->WriteBlock(pDisk, pRepair->uValue, this->pData);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A disk in use has its superblock in memory, so that is written again. Otherwise it is made from the rest of the disk.
bool SimpleFileSystem::Recover(ushort uChannel, ushort uDisk, bool bWrite)
{
	this->uLastError = SFSERROR_NONE;

	SFSENUMDISK *pDisk = this->GetDisk(uChannel, uDisk);
	if(!pDisk)
	{
		return this->Fail(SFSERROR_NO_DISK);
	}
	if(!this->IsWritable(pDisk))
	{
		return false;
	}

	SUPERBLOCK SB;
	if(pDisk->cIdentifier)
	{
		if(!bWrite)
		{
			return false; //It has a letter, so it does not need this.
		}
		memcpy(&SB, &pDisk->SB, sizeof(SB));
		SB.uBootSignature = SB.uBootCode[0] ? SFS_BOOT_SIGNATURE : 0;
	}
	else{
		if(!this->FindLayout(pDisk, &SB))
		{
			return this->Fail(this->uLastError ? this->uLastError : SFSERROR_DAMAGED);
		}
		if(!bWrite)
		{
			return true;
		}
	}

	SB.uChecksum = SuperBlockChecksum(&SB);
	if(!this->WriteSectors(pDisk, 0, 1, &SB))
	{
		return this->Fail(SFSERROR_DISK_ERROR);
	}
	memcpy(&pDisk->SB, &SB, sizeof(SB));
	return pDisk->cIdentifier || this->MountDisk(pDisk);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
	Works out the superblock of a formatted disk. The map always starts at the same sector, and its first entries are those of the
		boot area and the map itself, all marked as reserved. Their number is the block of the root folder. The size of the map is
		what is left after the boot area, so each block size gives one layout. Often more than one of them fits on the disk, so
		the map and the root folder must also look right: a wrong layout would make everything on the disk lost.
	The boot code and what else is in the sector stay as they are.
*/
bool SimpleFileSystem::FindLayout(SFSENUMDISK *pDisk, SUPERBLOCK *pSB)
{
	const uint uEntriesPerSector = SECTOR_SIZE / sizeof(uint);
	uint Entries[SECTOR_SIZE / sizeof(uint)];

	uint uRoot = 0;
	for(uint uSector = SFS_RESERVED_SECTORS; uSector < pDisk->uSectors; uSector++)
	{
		if(!this->ReadSectors(pDisk, uSector, 1, Entries))
		{
			return this->Fail(SFSERROR_DISK_ERROR);
		}
		uint uEntry = 0;
		while(uEntry < uEntriesPerSector && Entries[uEntry] == SFSMAP_RESERVED)
		{
			uEntry++;
		}
		uRoot += uEntry;
		if(uEntry < uEntriesPerSector)
		{
			break;
		}
	}

	SUPERBLOCK Found;
	if(!this->ReadSectors(pDisk, 0, 1, &Found))
	{
		memset(&Found, 0, sizeof(Found));
	}
	if(Found.uBootSignature != SFS_BOOT_SIGNATURE)
	{
		Found.uBootSignature = 0;
	}
	Found.uMagicNumber = SFS_MAGICNUMBER;
	Found.uVersion = SFS_CURRENTVERSION;
	Found.uReserved = 0;
	memcpy(Found.sSignature, SFS_SIGNATURE, sizeof(Found.sSignature));

	uint uFound = 0;
	for(uint uBlockSize = SECTOR_SIZE; uBlockSize <= SFS_MAX_BLOCK_SIZE; uBlockSize *= 2)
	{
		Found.uBlockSize = uBlockSize;
		Found.uSectorsPerBlock = uBlockSize / SECTOR_SIZE;
		Found.uStartingBlock = SFS_RESERVED_SECTORS / Found.uSectorsPerBlock;
		Found.uRootBlock = uRoot;
		if(uRoot <= Found.uStartingBlock || uRoot >= pDisk->uSectors / Found.uSectorsPerBlock)
		{
			continue;
		}
		Found.uMapBlocks = uRoot - Found.uStartingBlock;

		if(this->IsLayout(pDisk, &Found))
		{
			memcpy(pSB, &Found, sizeof(Found));
			uFound++;
		}
	}
	return uFound == 1; //Never guess.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Does this superblock fit what is on the disk? Also fills in uTotalBlocks.
bool SimpleFileSystem::IsLayout(SFSENUMDISK *pDisk, SUPERBLOCK *pSB)
{
	const uint uSectorsPerBlock = pSB->uSectorsPerBlock;
	const uint uEntriesPerSector = SECTOR_SIZE / sizeof(uint);
	const uint uMapSectors = pSB->uMapBlocks * uSectorsPerBlock;
	uint Entries[SECTOR_SIZE / sizeof(uint)];

	//The entries after the last block of the disk are reserved too, less than a block of them.
	uint uReserved = 0;
	for(uint uSector = uMapSectors; uSector > uMapSectors - uSectorsPerBlock; uSector--)
	{
		if(!this->ReadSectors(pDisk, SFS_RESERVED_SECTORS + uSector - 1, 1, Entries))
		{
			return false;
		}
		uint uEntry = uEntriesPerSector;
		while(uEntry > 0 && Entries[uEntry - 1] == SFSMAP_RESERVED)
		{
			uEntry--;
		}
		uReserved += uEntriesPerSector - uEntry;
		if(uEntry > 0)
		{
			break;
		}
	}
	pSB->uTotalBlocks = uMapSectors * uEntriesPerSector - uReserved;

	if(pSB->uTotalBlocks <= pSB->uRootBlock || pSB->uTotalBlocks > pDisk->uSectors / uSectorsPerBlock)
	{
		return false;
	}

	//Formatting chooses the block size by the size of the disk. Less than a block at its end can be left over.
	SUPERBLOCK Expected;
	this->BuildSuperBlock(pSB->uTotalBlocks * uSectorsPerBlock, &Expected);
	if(Expected.uBlockSize != pSB->uBlockSize)
	{
		this->BuildSuperBlock((pSB->uTotalBlocks + 1) * uSectorsPerBlock - 1, &Expected);
		if(Expected.uBlockSize != pSB->uBlockSize)
		{
			return false;
		}
	}

	//Almost all links must go to blocks that exist. The map can be damaged too, but files in its place have few numbers like that.
	uint uWrong = 0;
	for(uint uSector = 0; uSector < uMapSectors; uSector++)
	{
		if(!this->ReadSectors(pDisk, SFS_RESERVED_SECTORS + uSector, 1, Entries))
		{
			return false;
		}
		for(uint uEntry = 0; uEntry < uEntriesPerSector; uEntry++)
		{
			const uint uValue = Entries[uEntry];
			uWrong += (uValue != SFSMAP_FREE && uValue != SFSMAP_END && uValue != SFSMAP_BAD && uValue != SFSMAP_RESERVED
				&& (uValue <= pSB->uRootBlock || uValue >= pSB->uTotalBlocks));
		}
	}
	if(uWrong > pSB->uTotalBlocks / 64)
	{
		return false;
	}

	//The root folder must have more good entries than damaged ones.
	if(!this->ReadSectors(pDisk, pSB->uRootBlock * uSectorsPerBlock, uSectorsPerBlock, this->pData))
	{
		return false;
	}
	uint uGood = 0;
	uint uDamaged = 0;
	for(uint uIndex = 0; uIndex < pSB->uBlockSize / sizeof(INDEXENTRY); uIndex++)
	{
		const INDEXENTRY *pEntry = &((const INDEXENTRY *)this->pData)[uIndex];
		if(pEntry->uAttributes == 0 && pEntry->sName[0] == '\0')
		{
			continue;
		}
		uint uLength = 0;
		while(uLength < FILE_MAX_NAME && (uchar)pEntry->sName[uLength] >= ' ')
		{
			uLength++;
		}
		const bool bGood = (pEntry->uAttributes & FILEATTRIB_USED)
			&& !(pEntry->uAttributes & ~(FILEATTRIB_USED | FILEATTRIB_FOLDER | FILEATTRIB_READONLY))
			&& uLength > 0 && uLength < FILE_MAX_NAME && pEntry->sName[uLength] == '\0' && pEntry->uFirstBlock < pSB->uTotalBlocks;
		uGood += bGood;
		uDamaged += !bGood;
	}
	if(uGood + uDamaged > 0)
	{
		return uGood > uDamaged;
	}
	//An empty root folder says nothing, zeros are everywhere. But then the layout must at least be that of the whole disk.
	const uint uUsable = (pDisk->uSectors > SFS_MAX_SECTORS) ? SFS_MAX_SECTORS : pDisk->uSectors;
	return pSB->uTotalBlocks == uUsable / uSectorsPerBlock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

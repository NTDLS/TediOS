////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISKCACHE_CPP_
#define _DISKCACHE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See DiskCache.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/IOCacheSettings.h"
#include "../../../../Common/STDLib.H"

#include "DiskCache.h"
#include "FileManager.h"
#include "SimpleFileSystem.h"

#include "../Core/Locks.h"
#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FLUSHER_STACK_SIZE		8192
#define FLUSHER_INTERVAL		250		//Milliseconds between two looks for pieces that waited long enough.

DiskCache *IOCache = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The sectors from uFirst on, uCount of them, as bits of a piece.
static inline byte SectorMask(uint uFirst, uint uCount)
{
	return (byte)(((1u << uCount) - 1) << uFirst);
}

//The kernel's free() does not take NULL.
static void FreeIfAny(void *pMemory)
{
	if(pMemory)
	{
		free(pMemory);
	}
}

//Writes the pieces that waited long enough, a few times a second.
static void FlusherThread(void *pArgument)
{
	(void)pArgument;
	(void)Bkl::ReleaseAll(); //gStorageLock is enough. So nothing but the calls for files waits while it writes.
	for(;;)
	{
		(void)Scheduler::Sleep(FLUSHER_INTERVAL, false);
		if(IOCache->HasChanges())
		{
			SYSIOCACHEINFO Info;
			MutexGuard Guard(&gStorageLock);
			IOCache->GetInfo(&Info);
			if(Info.Settings.uFlushAfter) //0: only on a sync or when the cache is full.
			{
				(void)IOCache->Flush(NULL, Info.Settings.uFlushAfter);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskCache::Initialize(CACHEWRITER Writer)
{
	memset(this, 0, sizeof(DiskCache));
	this->Writer = Writer;
	this->Settings.bEnabled = false;
	this->Settings.uFlushAfter = IOCACHE_DEFAULT_FLUSH;
}

//When the system starts, after the scheduler can start threads: reads System\IOCache.yaml and starts the cache with it.
//	The error in the file, for the screen, or "".
const bool DiskCache::Start(BootStatusMsg bootStatusMsg)
{
	static char sError[160];
	sError[0] = '\0';
	IOCACHEFILE File;
	memset(&File, 0, sizeof(File));
	DefaultIOCacheSettings(&File.Settings);
	{
		MutexGuard Guard(&gStorageLock);
		SYSFILEINFO Info;
		if(Files->GetFileInfo(IOCACHE_SETTINGS_FILE, &Info))
		{
			char *sText = (Info.uSize <= IOCACHE_SETTINGS_SIZE) ? (char *)calloc((uint)Info.uSize + 4, 1) : NULL;
			const uint uHandle = sText ? Files->OpenFile(IOCACHE_SETTINGS_FILE, FILE_READ) : 0;
			bool bRead = false;
			if(uHandle)
			{
				bRead = Files->ReadFile(uHandle, sText, (uint)Info.uSize) == Info.uSize;
				Files->CloseFile(uHandle);
			}
			if(!bRead)
			{
				File.sError = "the file could not be read";
				bootStatusMsg(BMS_VERBOSE, "The file could not be read");
			}
			else if(!ParseIOCacheSettings(sText, &File))
			{
				snprintf(sError, sizeof(sError), "%s, line %u: %s. The defaults are used.", IOCACHE_SETTINGS_FILE, File.uErrorLine, File.sError);
				bootStatusMsg(BMS_VERBOSE, sError);
			}
			FreeIfAny(sText);
		}
		if(File.sError && !sError[0])
		{
			snprintf(sError, sizeof(sError), "%s: %s. The defaults are used.", IOCACHE_SETTINGS_FILE, File.sError);
			bootStatusMsg(BMS_VERBOSE, sError);
		}
		(void)this->Configure(&File.Settings);
	}
	if(sError[0])
	{
		Serial->Log("Disk cache: %s", sError);
	}
	if(!Scheduler::CreateThread("DiskCache", FlusherThread, NULL, FLUSHER_STACK_SIZE))
	{
		Serial->Log("Disk cache: no thread, what is written waits for a sync or a full cache");
	}
	return sError[0] == '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskCache::Free(void)
{
	for(uint uPiece = 0; uPiece < this->uReady; uPiece += IOCACHE_GROW_PIECES)
	{
		free(this->pPieces[uPiece].pData);
	}
	FreeIfAny(this->pPieces);
	FreeIfAny(this->pBuckets);
	FreeIfAny(this->pOrder);
	FreeIfAny(this->pRun);
	this->pPieces = NULL;
	this->pBuckets = NULL;
	this->pOrder = NULL;
	this->pRun = NULL;
	this->pFree = NULL;
	this->uPieces = 0;
	this->uReady = 0;
	this->uBuckets = 0;
	this->uUsed = 0;
	this->uChanged = 0;
}

//Gets memory for the next pieces. False if it has all of them, or if there is no memory.
bool DiskCache::Grow(void)
{
	byte *pData = (this->uReady < this->uPieces) ? (byte *)malloc(IOCACHE_GROW_PIECES * IOCACHE_PIECE) : NULL;
	if(!pData)
	{
		return false;
	}
	for(uint uPiece = 0; uPiece < IOCACHE_GROW_PIECES; uPiece++)
	{
		CACHEPIECE *pPiece = &this->pPieces[this->uReady++];
		pPiece->pData = pData + uPiece * IOCACHE_PIECE;
		pPiece->pNext = this->pFree;
		this->pFree = pPiece;
	}
	return true;
}

//The size when the settings have none.
static uint AutomaticMegabytes(void)
{
	const uint uPart = (uint)(((ui64)Mem->Pages.uCount * Mem->Pages.uSize / IOCACHE_AUTO_PART) >> 20);
	return (uPart < IOCACHE_AUTO_MIN) ? IOCACHE_AUTO_MIN : (uPart > IOCACHE_AUTO_MAX) ? IOCACHE_AUTO_MAX : uPart;
}

bool DiskCache::Configure(const SYSIOCACHESETTINGS *pSettings)
{
	if(!this->Flush(NULL))
	{
		return false; //What could not be written stays, with the old settings.
	}
	SYSIOCACHESETTINGS New = *pSettings;
	New.uMegabytes = (New.uMegabytes < 1) ? AutomaticMegabytes() : (New.uMegabytes > IOCACHE_MAX_MB) ? IOCACHE_MAX_MB : New.uMegabytes;
	New.sExclude[IOCACHE_LETTERS - 1] = '\0';

	//Only the memory needs a new start.
	if(New.bEnabled && this->Settings.bEnabled && this->pPieces && New.uMegabytes == this->Settings.uMegabytes)
	{
		this->Settings = New;
		return true;
	}
	this->Free();
	this->Settings = New;
	if(!New.bEnabled)
	{
		return true;
	}

	this->uPieces = (uint)(((ui64)New.uMegabytes * 1024 * 1024) / IOCACHE_PIECE);
	for(this->uBuckets = 1; this->uBuckets < this->uPieces; this->uBuckets <<= 1)
	{
	}
	this->pPieces = (CACHEPIECE *)calloc(this->uPieces, sizeof(CACHEPIECE));
	this->pBuckets = (CACHEPIECE **)calloc(this->uBuckets, sizeof(CACHEPIECE *));
	this->pOrder = (CACHEPIECE **)calloc(this->uPieces, sizeof(CACHEPIECE *));
	this->pRun = (byte *)malloc(IOCACHE_RUN_SECTORS * SECTOR_SIZE);
	if(!this->pPieces || !this->pBuckets || !this->pOrder || !this->pRun || !this->Grow())
	{
		Serial->Log("Disk cache: no memory for %u MB, it is off", New.uMegabytes);
		this->Free();
		this->Settings.bEnabled = false;
		return false;
	}
	Serial->Log("Disk cache: up to %u MB, written after %u ms at the latest", New.uMegabytes, New.uFlushAfter);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DiskCache::GetInfo(SYSIOCACHEINFO *pOut)
{
	memset(pOut, 0, sizeof(SYSIOCACHEINFO));
	pOut->Settings = this->Settings;
	pOut->uPieces = this->uPieces;
	pOut->uUsed = this->uUsed;
	pOut->uChanged = this->uChanged;
	pOut->uWritten = this->uWritten;
	pOut->uFlushed = this->uFlushed;
	pOut->uReadFromCache = this->uReadFromCache;
	pOut->uFlushes = this->uFlushes;
	pOut->uErrors = this->uErrors;
}

bool DiskCache::HasChanges(void)
{
	return this->uChanged != 0;
}

//The boot disk is in memory already, and a disk without a letter is being formatted or repaired: that goes to the disk at once.
bool DiskCache::IsCached(SFSENUMDISK *pDisk)
{
	if(!this->pPieces || pDisk->pMemory || !pDisk->cIdentifier || pDisk->bReadOnly || pDisk->bRemovable)
	{
		return false;
	}
	for(const char *pLetter = this->Settings.sExclude; *pLetter; pLetter++)
	{
		if((*pLetter & ~0x20) == (pDisk->cIdentifier & ~0x20))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DiskCache::Bucket(SFSENUMDISK *pDisk, uint uPiece)
{
	return (((uint)((uintptr_t)pDisk >> 4)) ^ (uPiece * 2654435761u)) & (this->uBuckets - 1);
}

CACHEPIECE *DiskCache::Find(SFSENUMDISK *pDisk, uint uPiece)
{
	for(CACHEPIECE *pPiece = this->pBuckets[this->Bucket(pDisk, uPiece)]; pPiece; pPiece = pPiece->pNext)
	{
		if(pPiece->pDisk == pDisk && pPiece->uPiece == uPiece)
		{
			return pPiece;
		}
	}
	return NULL;
}

void DiskCache::Release(CACHEPIECE *pPiece)
{
	CACHEPIECE **ppLink = &this->pBuckets[this->Bucket(pPiece->pDisk, pPiece->uPiece)];
	while(*ppLink && *ppLink != pPiece)
	{
		ppLink = &(*ppLink)->pNext;
	}
	if(*ppLink)
	{
		*ppLink = pPiece->pNext;
	}
	if(pPiece->uDirty)
	{
		this->uChanged--;
	}
	pPiece->pDisk = NULL;
	pPiece->uValid = 0;
	pPiece->uDirty = 0;
	pPiece->pNext = this->pFree;
	this->pFree = pPiece;
	this->uUsed--;
}

//Frees the pieces that were not used in the last uKeepUses uses, and that the disk has. Returns how many.
uint DiskCache::ReleaseUnused(uint uKeepUses)
{
	uint uReleased = 0;
	for(uint u = 0; u < this->uReady; u++)
	{
		CACHEPIECE *pPiece = &this->pPieces[u];
		if(pPiece->pDisk && !pPiece->uDirty && this->uUses - pPiece->uLastUsed >= uKeepUses)
		{
			this->Release(pPiece);
			uReleased++;
		}
	}
	return uReleased;
}

//When it is full: frees at least the half that was used the longest ago, so that this happens seldom. Only writes if most of that was not written yet.
CACHEPIECE *DiskCache::Take(SFSENUMDISK *pDisk, uint uPiece)
{
	CACHEPIECE *pPiece = this->Find(pDisk, uPiece);
	if(pPiece)
	{
		return pPiece;
	}
	if(!this->pFree && !this->Grow() && this->ReleaseUnused(this->uReady / 2) < this->uReady / 8)
	{
		if(!this->Flush(NULL))
		{
			return NULL;
		}
		(void)this->ReleaseUnused(this->uReady / 2);
	}
	if(!this->pFree)
	{
		return NULL;
	}
	pPiece = this->pFree;
	this->pFree = pPiece->pNext;
	pPiece->pDisk = pDisk;
	pPiece->uPiece = uPiece;
	pPiece->uValid = 0;
	pPiece->uDirty = 0;
	const uint uBucket = this->Bucket(pDisk, uPiece);
	pPiece->pNext = this->pBuckets[uBucket];
	this->pBuckets[uBucket] = pPiece;
	this->uUsed++;
	return pPiece;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskCache::Write(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn)
{
	const byte *pBytes = (const byte *)pIn;
	this->uWritten += (ui64)uCount * SECTOR_SIZE;
	while(uCount > 0)
	{
		const uint uFirst = uSector % IOCACHE_SECTORS;
		const uint uPart = (uCount < IOCACHE_SECTORS - uFirst) ? uCount : IOCACHE_SECTORS - uFirst;
		CACHEPIECE *pPiece = this->Take(pDisk, uSector / IOCACHE_SECTORS);
		if(!pPiece)
		{
			//No room, because the disk could not be written: then the rest goes to the disk itself, or fails like before.
			if(!this->Writer(pDisk, uSector, uCount, pBytes))
			{
				return false;
			}
			this->Written(pDisk, uSector, uCount, pBytes);
			return true;
		}
		memcpy(pPiece->pData + uFirst * SECTOR_SIZE, pBytes, uPart * SECTOR_SIZE);
		if(!pPiece->uDirty)
		{
			pPiece->uSequence = ++this->uSequence;
			pPiece->uChangedAt = GetTickCount();
			this->uChanged++;
		}
		const byte uMask = SectorMask(uFirst, uPart);
		pPiece->uValid |= uMask;
		pPiece->uDirty |= uMask;
		pPiece->uLastUsed = ++this->uUses;
		uSector += uPart;
		uCount -= uPart;
		pBytes += uPart * SECTOR_SIZE;
	}
	return true;
}

//The disk has these sectors now: the pieces get them too, and do not have to write them anymore.
void DiskCache::Written(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn)
{
	const byte *pBytes = (const byte *)pIn;
	while(uCount > 0 && this->uUsed)
	{
		const uint uFirst = uSector % IOCACHE_SECTORS;
		const uint uPart = (uCount < IOCACHE_SECTORS - uFirst) ? uCount : IOCACHE_SECTORS - uFirst;
		CACHEPIECE *pPiece = this->Find(pDisk, uSector / IOCACHE_SECTORS);
		if(pPiece)
		{
			if(pBytes)
			{
				memcpy(pPiece->pData + uFirst * SECTOR_SIZE, pBytes, uPart * SECTOR_SIZE);
			}
			else{
				memset(pPiece->pData + uFirst * SECTOR_SIZE, 0, uPart * SECTOR_SIZE);
			}
			const byte uMask = SectorMask(uFirst, uPart);
			pPiece->uValid |= uMask;
			if(pPiece->uDirty)
			{
				pPiece->uDirty &= ~uMask;
				this->uChanged -= pPiece->uDirty ? 0 : 1;
			}
		}
		uSector += uPart;
		uCount -= uPart;
		pBytes = pBytes ? pBytes + uPart * SECTOR_SIZE : NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskCache::ReadAll(SFSENUMDISK *pDisk, uint uSector, uint uCount, void *pOut)
{
	if(!this->uUsed)
	{
		return false;
	}
	byte *pBytes = (byte *)pOut;
	const uint uBytes = uCount * SECTOR_SIZE;
	while(uCount > 0)
	{
		const uint uFirst = uSector % IOCACHE_SECTORS;
		const uint uPart = (uCount < IOCACHE_SECTORS - uFirst) ? uCount : IOCACHE_SECTORS - uFirst;
		const byte uMask = SectorMask(uFirst, uPart);
		CACHEPIECE *pPiece = this->Find(pDisk, uSector / IOCACHE_SECTORS);
		if(!pPiece || (pPiece->uValid & uMask) != uMask)
		{
			return false;
		}
		memcpy(pBytes, pPiece->pData + uFirst * SECTOR_SIZE, uPart * SECTOR_SIZE);
		pPiece->uLastUsed = ++this->uUses;
		uSector += uPart;
		uCount -= uPart;
		pBytes += uPart * SECTOR_SIZE;
	}
	this->uReadFromCache += uBytes;
	return true;
}

void DiskCache::Keep(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn)
{
	const byte *pBytes = (const byte *)pIn;
	while(uCount > 0)
	{
		const uint uFirst = uSector % IOCACHE_SECTORS;
		const uint uPart = (uCount < IOCACHE_SECTORS - uFirst) ? uCount : IOCACHE_SECTORS - uFirst;
		CACHEPIECE *pPiece = this->Take(pDisk, uSector / IOCACHE_SECTORS);
		if(!pPiece)
		{
			return;
		}
		//What it had already is the same, because ReadOver() put that there.
		memcpy(pPiece->pData + uFirst * SECTOR_SIZE, pBytes, uPart * SECTOR_SIZE);
		pPiece->uValid |= SectorMask(uFirst, uPart);
		pPiece->uLastUsed = ++this->uUses;
		uSector += uPart;
		uCount -= uPart;
		pBytes += uPart * SECTOR_SIZE;
	}
}

void DiskCache::ReadOver(SFSENUMDISK *pDisk, uint uSector, uint uCount, void *pOut)
{
	byte *pBytes = (byte *)pOut;
	while(uCount > 0 && this->uUsed)
	{
		const uint uFirst = uSector % IOCACHE_SECTORS;
		const uint uPart = (uCount < IOCACHE_SECTORS - uFirst) ? uCount : IOCACHE_SECTORS - uFirst;
		const CACHEPIECE *pPiece = this->Find(pDisk, uSector / IOCACHE_SECTORS);
		if(pPiece)
		{
			for(uint u = 0; u < uPart; u++)
			{
				if(pPiece->uValid & (1u << (uFirst + u)))
				{
					memcpy(pBytes + u * SECTOR_SIZE, pPiece->pData + (uFirst + u) * SECTOR_SIZE, SECTOR_SIZE);
					this->uReadFromCache += SECTOR_SIZE;
				}
			}
		}
		uSector += uPart;
		uCount -= uPart;
		pBytes += uPart * SECTOR_SIZE;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DiskCache::WriteRun(SFSENUMDISK *pDisk, uint uSector, uint uCount)
{
	if(!this->Writer(pDisk, uSector, uCount, this->pRun))
	{
		this->uErrors++;
		Serial->Log("Disk cache: %u sectors at %u of disk %c could not be written, they stay in the cache", uCount, uSector,
			pDisk->cIdentifier ? pDisk->cIdentifier : '?');
		return false;
	}
	this->uFlushed += (ui64)uCount * SECTOR_SIZE;
	return true;
}

//The changed sectors of the pieces, in the order in which they were changed first. Each piece is one part: from its first changed
//	sector to its last, when it has all in between. Parts that follow each other on the disk are written at once.
bool DiskCache::Flush(SFSENUMDISK *pDisk, uint uOlderThan)
{
	if(!this->uChanged)
	{
		return true;
	}
	const uint uNow = GetTickCount();
	uint uCount = 0;
	for(uint u = 0; u < this->uReady; u++)
	{
		CACHEPIECE *pPiece = &this->pPieces[u];
		if(pPiece->uDirty && (!pDisk || pPiece->pDisk == pDisk) && (!uOlderThan || uNow - pPiece->uChangedAt >= uOlderThan))
		{
			this->pOrder[uCount++] = pPiece;
		}
	}
	if(!uCount)
	{
		return true;
	}

	//Shell sort, by when they were changed.
	for(uint uGap = uCount / 2; uGap > 0; uGap /= 2)
	{
		for(uint u = uGap; u < uCount; u++)
		{
			CACHEPIECE *pPiece = this->pOrder[u];
			uint uTo = u;
			for(; uTo >= uGap && (int)(this->pOrder[uTo - uGap]->uSequence - pPiece->uSequence) > 0; uTo -= uGap)
			{
				this->pOrder[uTo] = this->pOrder[uTo - uGap];
			}
			this->pOrder[uTo] = pPiece;
		}
	}

	bool bAllWritten = true;
	SFSENUMDISK *pRunDisk = NULL;
	uint uRunSector = 0, uRunCount = 0, uRunFirst = 0; //uRunFirst: the first piece of the run in pOrder.
	for(uint u = 0; u <= uCount; u++)
	{
		CACHEPIECE *pPiece = (u < uCount) ? this->pOrder[u] : NULL;
		uint uFirst = 0, uLast = 0;
		bool bWhole = true;
		if(pPiece)
		{
			for(uFirst = 0; !(pPiece->uDirty & (1u << uFirst)); uFirst++)
			{
			}
			for(uLast = IOCACHE_SECTORS - 1; !(pPiece->uDirty & (1u << uLast)); uLast--)
			{
			}
			const byte uSpan = SectorMask(uFirst, uLast - uFirst + 1);
			bWhole = (pPiece->uValid & uSpan) == uSpan;
		}
		const uint uSector = pPiece ? pPiece->uPiece * IOCACHE_SECTORS + uFirst : 0;
		const uint uSectors = uLast - uFirst + 1;

		//The run so far is written when this piece can not be added to it.
		const bool bJoins = pPiece && bWhole && uRunCount && pPiece->pDisk == pRunDisk && uRunSector + uRunCount == uSector
			&& uRunCount + uSectors <= IOCACHE_RUN_SECTORS;
		if(uRunCount && !bJoins)
		{
			const bool bWritten = this->WriteRun(pRunDisk, uRunSector, uRunCount);
			bAllWritten &= bWritten;
			for(uint uDone = uRunFirst; uDone < u && bWritten; uDone++)
			{
				this->pOrder[uDone]->uDirty = 0;
				this->uChanged--;
			}
			uRunCount = 0;
		}
		if(!pPiece)
		{
			break;
		}
		if(!bWhole)
		{
			//Changed sectors with ones between them that it does not have, seldom: each sector on its own.
			bool bWritten = true;
			for(uint uOne = uFirst; uOne <= uLast; uOne++)
			{
				if(pPiece->uDirty & (1u << uOne))
				{
					memcpy(this->pRun, pPiece->pData + uOne * SECTOR_SIZE, SECTOR_SIZE);
					bWritten &= this->WriteRun(pPiece->pDisk, pPiece->uPiece * IOCACHE_SECTORS + uOne, 1);
				}
			}
			bAllWritten &= bWritten;
			if(bWritten)
			{
				pPiece->uDirty = 0;
				this->uChanged--;
			}
			continue;
		}
		if(!uRunCount)
		{
			pRunDisk = pPiece->pDisk;
			uRunSector = uSector;
			uRunFirst = u;
		}
		memcpy(this->pRun + uRunCount * SECTOR_SIZE, pPiece->pData + uFirst * SECTOR_SIZE, uSectors * SECTOR_SIZE);
		uRunCount += uSectors;
	}
	this->uFlushes++;
	return bAllWritten;
}

void DiskCache::Forget(SFSENUMDISK *pDisk)
{
	for(uint u = 0; u < this->uReady && this->uUsed; u++)
	{
		if(this->pPieces[u].pDisk == pDisk)
		{
			this->Release(&this->pPieces[u]);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEMANAGER_CPP_
#define _FILEMANAGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files and directories on all disks. Passes each call on to the file system of that disk: CDFileSystem for the CD drive, and
        SimpleFileSystem for everything else.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "CDFileSystem.h"
#include "Drives.h"
#include "FileManager.h"
#include "SimpleFileSystem.h"

#include "../Core/MemoryManager.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CD_HANDLE	0x80000000u	//Added to the handles of CDFileSystem, to tell them apart.

#define FILE_TABLE_START	64		//Entries at first. Each time it becomes twice as large.

FileManager *Files = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GrowFileTable(void **pTable, uint *uCount, uint uEntrySize)
{
	const uint uNewCount = *uCount ? *uCount * 2 : FILE_TABLE_START;
	void *pNew = calloc(uNewCount, uEntrySize);
	if(!pNew)
	{
		return false;
	}
	if(*pTable)
	{
		memcpy(pNew, *pTable, *uCount * uEntrySize);
		free(*pTable);
	}
	*pTable = pNew;
	*uCount = uNewCount;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::IsCD(const char *sPath)
{
	return CD->IsPresent() && ToUpper(sPath[0]) == CD_DISK_LETTER && sPath[1] == ':';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Remembers the error of the file system that was used, for this thread: others use files at the same time.
uint FileManager::Result(uint uResult, bool bIsCD)
{
	Scheduler::Current()->uFileError = bIsCD ? CDFS->LastError() : SFS->LastError();
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::ReadOnly(void)
{
	Scheduler::Current()->uFileError = SFSERROR_READ_ONLY;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileManager::LastError(void)
{
	return Scheduler::Current()->uFileError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileManager::OpenFile(const char *sPath, uint uMode)
{
	if(this->IsCD(sPath))
	{
		const uint uHandle = this->Result(CDFS->OpenFile(sPath, uMode), true);
		return uHandle ? (uHandle | CD_HANDLE) : 0;
	}
	return this->Result(SFS->OpenFile(sPath, uMode), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keeps the last error, to be able to close a file after one.
bool FileManager::CloseFile(uint uHandle)
{
	const bool bIsCD = (uHandle & CD_HANDLE) != 0;
	const bool bResult = bIsCD ? CDFS->CloseFile(uHandle & ~CD_HANDLE) : SFS->CloseFile(uHandle);
	if(bResult && !bIsCD)
	{
		Scheduler::WakeAll(&gUnlocked); //Its locks are gone.
	}
	return bResult || this->Result(false, bIsCD);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileManager::ReadFile(uint uHandle, void *pOut, uint uBytes)
{
	if(uHandle & CD_HANDLE)
	{
		return this->Result(CDFS->ReadFile(uHandle & ~CD_HANDLE, pOut, uBytes), true);
	}
	return this->Result(SFS->ReadFile(uHandle, pOut, uBytes), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileManager::WriteFile(uint uHandle, const void *pIn, uint uBytes)
{
	if(uHandle & CD_HANDLE)
	{
		return this->ReadOnly();
	}
	return this->Result(SFS->WriteFile(uHandle, pIn, uBytes), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::SeekFile(uint uHandle, ui64 uPosition)
{
	if(uHandle & CD_HANDLE)
	{
		return this->Result(CDFS->SeekFile(uHandle & ~CD_HANDLE, uPosition), true);
	}
	return this->Result(SFS->SeekFile(uHandle, uPosition), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::SetFileSize(uint uHandle, ui64 uSize)
{
	return (uHandle & CD_HANDLE) ? this->ReadOnly() : this->Result(SFS->SetFileSize(uHandle, uSize), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ui64 FileManager::GetFileSize(uint uHandle)
{
	if(uHandle & CD_HANDLE)
	{
		const ui64 uSize = CDFS->GetFileSize(uHandle & ~CD_HANDLE);
		this->Result(0, true);
		return uSize;
	}
	const ui64 uSize = SFS->GetFileSize(uHandle);
	this->Result(0, false);
	return uSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Nothing can change a file on a CD, so every lock is granted there: there is nobody to keep out. Every lock that works can have
//	given back one, so it wakes those that wait. The handle can be closed while this waits, then the next try fails.
bool FileManager::LockFile(uint uHandle, ui64 uStart, ui64 uLength, uint uMode, uint uTimeout)
{
	if(uHandle & CD_HANDLE)
	{
		return this->Result(CDFS->GetFileSize(uHandle & ~CD_HANDLE) != FILE_NO_SIZE, true);
	}
	const uint uBegin = GetTickCount();
	for(;;)
	{
		const uint uSeen = gUnlocked.uGeneration; //Before the try: a lock that goes after it still ends the wait.
		if(SFS->LockFile(uHandle, uStart, uLength, uMode))
		{
			Scheduler::WakeAll(&gUnlocked);
			return this->Result(true, false);
		}
		const uint uWaited = GetTickCount() - uBegin;
		if(SFS->LastError() != SFSERROR_LOCKED || uWaited >= uTimeout)
		{
			return this->Result(false, false);
		}
		Scheduler::Unlock(&gStorageLock);
		const uint uWake = Scheduler::Wait(&gUnlocked, uSeen, uTimeout == WAIT_FOREVER ? WAIT_FOREVER : uTimeout - uWaited, true);
		Scheduler::Lock(&gStorageLock);
		if(uWake == WAKE_KILLED)
		{
			return this->Result(false, false);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::WaitUnlock(uint uTimeout)
{
	const uint uSeen = gUnlocked.uGeneration;
	Scheduler::Unlock(&gStorageLock);
	const uint uWake = Scheduler::Wait(&gUnlocked, uSeen, uTimeout, true);
	Scheduler::Lock(&gStorageLock);
	return uWake == WAKE_EVENT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::GetFileInfo(const char *sPath, SYSFILEINFO *pOut)
{
	if(this->IsCD(sPath))
	{
		return this->Result(CDFS->GetFileInfo(sPath, pOut), true);
	}
	return this->Result(SFS->GetFileInfo(sPath, pOut), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::DeleteFile(const char *sPath)
{
	return this->IsCD(sPath) ? this->ReadOnly() : this->Result(SFS->DeleteFile(sPath), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::CreateDirectory(const char *sPath)
{
	return this->IsCD(sPath) ? this->ReadOnly() : this->Result(SFS->CreateDirectory(sPath), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::DeleteDirectory(const char *sPath)
{
	return this->IsCD(sPath) ? this->ReadOnly() : this->Result(SFS->DeleteDirectory(sPath), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileManager::ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	if(this->IsCD(sPath))
	{
		return this->Result(CDFS->ReadDirectory(sPath, uPosition, pOut, uMaxCount), true);
	}
	return this->Result(SFS->ReadDirectory(sPath, uPosition, pOut, uMaxCount), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::GetFreeSpace(const char *sPath, ui64 *uBytes)
{
	return this->IsCD(sPath) ? this->ReadOnly() : this->Result(SFS->GetFreeSpace(sPath, uBytes), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A CD has nothing in the write cache.
bool FileManager::Sync(const char *sPath)
{
	return (sPath && this->IsCD(sPath)) ? true : this->Result(SFS->Sync(sPath), false);
}

bool FileManager::SyncFile(uint uHandle)
{
	return (uHandle & CD_HANDLE) ? true : this->Result(SFS->SyncFile(uHandle), false);
}

bool FileManager::SetCache(const SYSIOCACHESETTINGS *pSettings)
{
	return this->Result(SFS->SetCache(pSettings), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::WriteBootCode(const char *sPath, const byte *pCode, uint uBytes, bool bUefi)
{
	return this->IsCD(sPath) ? this->ReadOnly() : this->Result(bUefi ? SFS->WriteEfiPartition(sPath, pCode, uBytes) : SFS->WriteBootCode(sPath, pCode, uBytes), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::Rename(const char *sFrom, const char *sTo)
{
	if(this->IsCD(sFrom))
	{
		return this->ReadOnly();
	}
	if(this->IsCD(sTo))
	{
		Scheduler::Current()->uFileError = SFSERROR_NOT_SAME_DISK;
		return false;
	}
	return this->Result(SFS->Rename(sFrom, sTo), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::SetFileTime(const char *sPath, const SYSFILETIME *pModified)
{
	return this->IsCD(sPath) ? this->ReadOnly() : this->Result(SFS->SetFileTime(sPath, pModified), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The disks of SimpleFileSystem, the CD drive and those of processes, by letter.
uint FileManager::ListDisks(SYSDISKINFO *pOut, uint uMaxCount)
{
	uint uCount = SFS->ListDisks(pOut, uMaxCount);

	if(CD->IsPresent() && uCount < uMaxCount)
	{
		SYSDISKINFO *pInfo = &pOut[uCount++];
		memset(pInfo, 0, sizeof(SYSDISKINFO));
		pInfo->cLetter = CD_DISK_LETTER;
		pInfo->uType = DISKTYPE_CD;
		pInfo->bReadOnly = true;
	}

	uCount += Drives::List(pOut + uCount, uMaxCount - uCount);

	//Only a few, so sorting them like this is fast enough.
	for(uint uFirst = 0; uFirst < uCount; uFirst++)
	{
		for(uint uOther = uFirst + 1; uOther < uCount; uOther++)
		{
			if(pOut[uOther].cLetter < pOut[uFirst].cLetter)
			{
				SYSDISKINFO Swap = pOut[uFirst];
				pOut[uFirst] = pOut[uOther];
				pOut[uOther] = Swap;
			}
		}
	}

	Scheduler::Current()->uFileError = SFSERROR_NONE;
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::ReadBlocks(SFSENUMDISK *pDisk, uint uBlock, uint uCount, void *pOut)
{
	return this->Result(SFS->ReadBlocks(pDisk, uBlock, uCount, pOut), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::Repair(SFSENUMDISK *pDisk, SFSREPAIR *pRepair)
{
	return this->Result(SFS->Repair(pDisk, pRepair), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::MoveBlocks(SFSENUMDISK *pDisk, SFSMOVE *pMove)
{
	return this->Result(SFS->MoveBlocks(pDisk, pMove), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileManager::Recover(ushort uChannel, ushort uDisk, bool bWrite)
{
	return this->Result(SFS->Recover(uChannel, uDisk, bWrite), false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MUTEX gStorageLock;
WAITQUEUE gUnlocked; //Woken when a handle gives back a lock, see LockFile().

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileManager::CloseAllFiles(uint uProcess)
{
	CDFS->CloseAllFiles(uProcess);
	SFS->CloseAllFiles(uProcess);
	Scheduler::WakeAll(&gUnlocked);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

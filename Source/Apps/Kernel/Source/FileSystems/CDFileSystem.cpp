////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CDFILESYSTEM_CPP_
#define _CDFILESYSTEM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the files of the disc in the CD drive (ISO 9660). The disc can be replaced at any time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "CDFileSystem.h"
#include "FileManager.h"

#include "../Core/Loader.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CD_VOLUME_SECTOR	16		//Describes the disc.
#define CD_ROOT_OFFSET		156		//The entry of the root directory in that sector.

//An entry in a directory. Numbers are stored twice, the first time in the byte order of Intel.
#define RECORD_LENGTH		0
#define RECORD_SECTOR		2
#define RECORD_BYTES		10
#define RECORD_DATE			18
#define RECORD_FLAGS		25
#define RECORD_NAME_LENGTH	32
#define RECORD_NAME			33

#define RECORDFLAG_DIRECTORY	0x02
#define RECORDFLAG_SPECIAL	0x04	//Extra data of another file.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CDFileSystem *CDFS = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint GetNumber(const byte *pBytes)
{
	return pBytes[0] | (pBytes[1] << 8) | (pBytes[2] << 16) | (pBytes[3] << 24);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Remembers why something failed. Always returns false, so that it can be used as the result of a function.
bool CDFileSystem::Fail(uint uError)
{
	this->uLastError = uError;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CDFileSystem::LastError(void)
{
	return this->uLastError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Must be called before using a path, to find out if it still is the same disc.
bool CDFileSystem::Mount(void)
{
	this->uLastError = SFSERROR_NONE;

	const CDSTATUS Status = CD->Check();

	if(CD->HasChanged())
	{
		for(uint uFile = 0; uFile < this->uFileCount; uFile++)
		{
			this->Files[uFile].bUsed = false;
		}
		this->uLoadedSector = 0;
		this->bMounted = false;
	}
	if(Status != CD_READY)
	{
		return this->Fail((Status == CD_NO_DISC) ? SFSERROR_NO_DISC : SFSERROR_DISK_ERROR);
	}
	if(this->bMounted)
	{
		return true;
	}

	CD->ClearChanged();
	if(!this->LoadSector(CD_VOLUME_SECTOR))
	{
		return false;
	}
	if(this->Sector[0] != 1 || strncmp((const char *)this->Sector + 1, "CD001", 5) != 0
		|| !this->ParseEntry(this->Sector + CD_ROOT_OFFSET, CD_SECTOR_SIZE - CD_ROOT_OFFSET, &this->Root)
		|| !(this->Root.Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return this->Fail(SFSERROR_NOT_SUPPORTED); //A music CD, for example.
	}

	this->bMounted = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDFileSystem::ReadSectors(uint uSector, uint uCount, void *pOut)
{
	//If the disc was replaced, the driver has read the right sector of the wrong disc.
	if(CD->HasChanged() || CD->Read(uSector, uCount, pOut) != CD_READY || CD->HasChanged())
	{
		return this->Fail(SFSERROR_DISK_ERROR);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDFileSystem::LoadSector(uint uSector)
{
	if(this->uLoadedSector != uSector)
	{
		this->uLoadedSector = 0;
		if(!this->ReadSectors(uSector, 1, this->Sector))
		{
			return false;
		}
		this->uLoadedSector = uSector;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns false if the entry is damaged.
bool CDFileSystem::ParseEntry(const byte *pRecord, uint uMaxBytes, CDENTRY *pOut)
{
	const uint uLength = pRecord[RECORD_LENGTH];
	if(uLength <= RECORD_NAME || uLength > uMaxBytes || pRecord[RECORD_NAME_LENGTH] > uLength - RECORD_NAME)
	{
		return false;
	}

	memset(pOut, 0, sizeof(CDENTRY));
	pOut->uSector = GetNumber(pRecord + RECORD_SECTOR);
	pOut->uBytes = GetNumber(pRecord + RECORD_BYTES);

	pOut->Info.uAttributes = FILEATTRIB_USED | FILEATTRIB_READONLY;
	if(pRecord[RECORD_FLAGS] & RECORDFLAG_DIRECTORY)
	{
		pOut->Info.uAttributes |= FILEATTRIB_DIRECTORY;
	}
	else{
		pOut->Info.uSize = pOut->uBytes;
	}

	const byte *pDate = pRecord + RECORD_DATE;
	pOut->Info.Modified.uYear = 1900 + pDate[0];
	pOut->Info.Modified.uMonth = pDate[1];
	pOut->Info.Modified.uDay = pDate[2];
	pOut->Info.Modified.uHour = pDate[3];
	pOut->Info.Modified.uMinute = pDate[4];
	pOut->Info.Modified.uSecond = pDate[5];
	pOut->Info.Created = pOut->Info.Modified;

	//The name ends with a version, like "README.TXT;1" or "README.;1".
	uint uName = 0;
	while(uName < pRecord[RECORD_NAME_LENGTH] && uName < FILE_MAX_NAME - 1 && pRecord[RECORD_NAME + uName] != ';')
	{
		pOut->Info.sName[uName] = pRecord[RECORD_NAME + uName];
		uName++;
	}
	if(uName > 1 && pOut->Info.sName[uName - 1] == '.')
	{
		uName--;
	}
	pOut->Info.sName[uName] = '\0';
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns false at the end of the directory, or if it failed. *uPosition is the offset of the next entry, in bytes.
bool CDFileSystem::ReadNextEntry(const CDENTRY *pDirectory, uint *uPosition, CDENTRY *pOut)
{
	while(*uPosition < pDirectory->uBytes)
	{
		const uint uOffset = *uPosition % CD_SECTOR_SIZE;
		if(!this->LoadSector(pDirectory->uSector + (*uPosition / CD_SECTOR_SIZE)))
		{
			return false;
		}

		const byte *pRecord = this->Sector + uOffset;
		if(pRecord[RECORD_LENGTH] == 0)
		{
			*uPosition += CD_SECTOR_SIZE - uOffset; //Entries do not cross the end of a sector.
			continue;
		}
		if(!this->ParseEntry(pRecord, CD_SECTOR_SIZE - uOffset, pOut))
		{
			return this->Fail(SFSERROR_DAMAGED);
		}
		*uPosition += pRecord[RECORD_LENGTH];

		//The first two entries are the directory itself and the one that contains it. Their names are a byte 0 and 1.
		const bool bIsName = (pRecord[RECORD_NAME_LENGTH] != 1 || pRecord[RECORD_NAME] > 1);
		if(bIsName && !(pRecord[RECORD_FLAGS] & RECORDFLAG_SPECIAL))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDFileSystem::FindPath(const char *sPath, CDENTRY *pOut)
{
	if(!this->Mount())
	{
		return false;
	}

	*pOut = this->Root;
	pOut->Info.sName[0] = '\0';
	sPath += 2; //The drive letter.

	while(true)
	{
		while(*sPath == '\\' || *sPath == '/')
		{
			sPath++;
		}
		if(*sPath == '\0')
		{
			return true;
		}

		uint uLength = 0;
		while(sPath[uLength] != '\0' && sPath[uLength] != '\\' && sPath[uLength] != '/')
		{
			uLength++;
		}
		const bool bIsLast = (sPath[uLength] == '\0');

		if(!(pOut->Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return this->Fail(SFSERROR_PATH_NOT_FOUND);
		}

		const CDENTRY Directory = *pOut;
		uint uPosition = 0;
		bool bFound = false;
		while(!bFound && this->ReadNextEntry(&Directory, &uPosition, pOut))
		{
			bFound = (strlen(pOut->Info.sName) == uLength && strnicmp(pOut->Info.sName, sPath, uLength) == 0);
		}
		if(!bFound)
		{
			if(this->uLastError == SFSERROR_NONE)
			{
				this->Fail(bIsLast ? SFSERROR_NOT_FOUND : SFSERROR_PATH_NOT_FOUND);
			}
			return false;
		}
		sPath += uLength;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDFileSystem::GetFileInfo(const char *sPath, SYSFILEINFO *pOut)
{
	CDENTRY Entry;
	if(!this->FindPath(sPath, &Entry))
	{
		return false;
	}
	*pOut = Entry.Info;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint CDFileSystem::ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	CDENTRY Directory;
	CDENTRY Entry;
	uint uCount = 0;

	if(!this->FindPath(sPath, &Directory))
	{
		return FILE_ERROR;
	}
	if(!(Directory.Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->Fail(SFSERROR_NOT_DIRECTORY);
		return FILE_ERROR;
	}

	while(uCount < uMaxCount && this->ReadNextEntry(&Directory, uPosition, &Entry))
	{
		pOut[uCount++] = Entry.Info;
	}
	return (this->uLastError == SFSERROR_NONE) ? uCount : FILE_ERROR;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns a handle, or 0 if it failed.
uint CDFileSystem::OpenFile(const char *sPath, uint uMode)
{
	CDENTRY Entry;

	if((uMode & ~FILE_SHARED) != FILE_READ) //Everybody can read the same file.
	{
		return this->Fail((uMode & FILE_WRITE) ? SFSERROR_READ_ONLY : SFSERROR_INVALID_PARAMETER);
	}
	if(!this->FindPath(sPath, &Entry))
	{
		return 0;
	}
	if(Entry.Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		return this->Fail(SFSERROR_IS_DIRECTORY);
	}

	uint uFile = 0;
	while(uFile < this->uFileCount && this->Files[uFile].bUsed)
	{
		uFile++;
	}
	if(uFile == this->uFileCount && !GrowFileTable((void **)&this->Files, &this->uFileCount, sizeof(CDFILEHANDLE)))
	{
		return this->Fail(SFSERROR_TOO_MANY_FILES);
	}
	CDFILEHANDLE *pFile = &this->Files[uFile];
	pFile->bUsed = true;
	pFile->uProcess = CurrentProcessId();
	pFile->uSector = Entry.uSector;
	pFile->uSize = Entry.uBytes;
	pFile->uPosition = 0;
	return uFile + 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CDFILEHANDLE *CDFileSystem::GetHandle(uint uHandle)
{
	if(uHandle < 1 || uHandle > this->uFileCount || !this->Files[uHandle - 1].bUsed
		|| this->Files[uHandle - 1].uProcess != CurrentProcessId())
	{
		this->Fail(SFSERROR_INVALID_PARAMETER);
		return NULL;
	}
	return &this->Files[uHandle - 1];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDFileSystem::CloseFile(uint uHandle)
{
	CDFILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile)
	{
		return false;
	}
	pFile->bUsed = false;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CDFileSystem::CloseAllFiles(uint uProcess)
{
	for(uint uFile = 0; uFile < this->uFileCount; uFile++)
	{
		if(this->Files[uFile].uProcess == uProcess)
		{
			this->Files[uFile].bUsed = false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CDFileSystem::SeekFile(uint uHandle, ui64 uPosition)
{
	this->uLastError = SFSERROR_NONE;

	CDFILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile)
	{
		return false;
	}
	if(uPosition > pFile->uSize)
	{
		return this->Fail(SFSERROR_INVALID_PARAMETER);
	}
	pFile->uPosition = uPosition;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ui64 CDFileSystem::GetFileSize(uint uHandle)
{
	this->uLastError = SFSERROR_NONE;

	CDFILEHANDLE *pFile = this->GetHandle(uHandle);
	return pFile ? pFile->uSize : FILE_NO_SIZE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns the number of bytes read, 0 at the end of the file, or FILE_ERROR.
uint CDFileSystem::ReadFile(uint uHandle, void *pOut, uint uBytes)
{
	this->uLastError = SFSERROR_NONE;

	CDFILEHANDLE *pFile = this->GetHandle(uHandle);
	if(!pFile)
	{
		return FILE_ERROR;
	}
	if(uBytes > pFile->uSize - pFile->uPosition)
	{
		uBytes = (uint)(pFile->uSize - pFile->uPosition);
	}

	uint uDone = 0;
	while(uDone < uBytes)
	{
		const uint uSector = pFile->uSector + (uint)(pFile->uPosition / CD_SECTOR_SIZE);
		const uint uOffset = (uint)(pFile->uPosition % CD_SECTOR_SIZE);
		byte *pTarget = ((byte *)pOut) + uDone;
		uint uPart;

		if(uOffset == 0 && uBytes - uDone >= CD_SECTOR_SIZE)
		{
			uPart = CD_SECTOR_SIZE;
			if(!this->ReadSectors(uSector, 1, pTarget))
			{
				return FILE_ERROR;
			}
		}
		else{
			uPart = CD_SECTOR_SIZE - uOffset;
			if(uPart > uBytes - uDone)
			{
				uPart = uBytes - uDone;
			}
			if(!this->LoadSector(uSector))
			{
				return FILE_ERROR;
			}
			memcpy(pTarget, this->Sector + uOffset, uPart);
		}

		pFile->uPosition += uPart;
		uDone += uPart;
	}
	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

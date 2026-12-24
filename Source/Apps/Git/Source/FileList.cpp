////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_FILELIST_CPP_
#define _GIT_FILELIST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The classes of FileList.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "FileList.h"
#include "../../../Common/SHA1/SHA1.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INDEX_HEADER	12
#define ENTRY_FIXED		62				//The bytes before the path, 2 more when there are extra flags.
#define FLAG_EXTENDED	0x4000
#define FLAG_STAGE		12				//The bit where the stage starts.
#define FLAG_NAME		0x0FFF
#define EXTRA_SKIP		0x4000			//"skip-worktree"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileList::Clear(void)
{
	for(uint uEntry = 0; uEntry < this->Entries.Count(); uEntry++)
	{
		free(this->Entries[uEntry].sPath);
	}
	this->Entries.Cut(0);
}

void FileList::Append(const FILEENTRY *pEntry)
{
	FILEENTRY Entry = *pEntry;
	Entry.sPath = CopyOf(pEntry->sPath);
	this->Entries.Add(Entry);
}

void FileList::Append(const char *sPath, uint uMode, const OBJECTID *pId)
{
	FILEENTRY Entry;
	memset(&Entry, 0, sizeof(Entry));
	Entry.sPath = CopyOf(sPath);
	Entry.uMode = uMode;
	Entry.Id = *pId;
	this->Entries.Add(Entry);
}

static int CompareEntries(const FILEENTRY *pFirst, const FILEENTRY *pSecond)
{
	const int iPath = ComparePaths(pFirst->sPath, pSecond->sPath);
	return iPath ? iPath : (int)pFirst->uStage - (int)pSecond->uStage;
}

void FileList::Sort(void)
{
	this->Entries.Sort(CompareEntries);
}

uint FileList::LowerBound(const char *sPath) const
{
	uint uLow = 0;
	uint uHigh = this->Entries.Count();
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(ComparePaths(this->Entries[uMiddle].sPath, sPath) < 0)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return uLow;
}

int FileList::Find(const char *sPath) const
{
	const uint uIndex = this->LowerBound(sPath);
	return (uIndex < this->Entries.Count() && strcmp(this->Entries[uIndex].sPath, sPath) == 0) ? (int)uIndex : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

GitIndex::GitIndex(void)
{
	this->sFile[0] = '\0';
	this->uWritten = 0;
	this->bChanged = false;
}

bool GitIndex::Read(const char *sPath)
{
	ByteBuffer Data;
	SYSFILEINFO Info;
	snprintf(this->sFile, sizeof(this->sFile), "%s", sPath);
	this->Clear();
	this->uWritten = 0;
	this->bChanged = false;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return true;
	}
	if(!ReadFile(sPath, &Data))
	{
		return false;
	}
	this->uWritten = FileTimeNumber(&Info.Modified);

	const byte *pData = Data.Data();
	const size_t uSize = Data.Size();
	const uint uVersion = (uSize >= INDEX_HEADER + ID_BYTES) ? GetBig32(pData + 4) : 0;
	if(!uVersion || CompareBytes(pData, "DIRC", 4) != 0)
	{
		return Fail("%s is damaged. Delete it and use \"git reset\" to make it again.", sPath);
	}
	if(uVersion != 2 && uVersion != 3)
	{
		return Fail("%s has version %u, this Git knows 2 and 3.", sPath, uVersion);
	}
	SHA1_CTX Context;
	OBJECTID Hash;
	SHA1Init(&Context);
	SHA1Update(&Context, pData, (uint)(uSize - ID_BYTES));
	SHA1Final(Hash.uBytes, &Context);
	const OBJECTID *pStored = (const OBJECTID *)(pData + uSize - ID_BYTES);
	if(!IsZeroId(pStored) && !SameId(&Hash, pStored))	//Git can be told to leave it out.
	{
		return Fail("%s is damaged. Delete it and use \"git reset\" to make it again.", sPath);
	}

	const uint uCount = GetBig32(pData + 8);
	size_t uAt = INDEX_HEADER;
	for(uint uEntry = 0; uEntry < uCount; uEntry++)
	{
		if(uAt + ENTRY_FIXED + 2 + ID_BYTES > uSize)
		{
			return Fail("%s is damaged.", sPath);
		}
		const byte *pEntry = pData + uAt;
		const uint uFlags = ((uint)pEntry[60] << 8) | pEntry[61];
		const uint uFixed = ENTRY_FIXED + ((uFlags & FLAG_EXTENDED) ? 2 : 0);
		const char *sName = (const char *)pEntry + uFixed;
		const uint uName = strlen(sName);	//Data always has a 0 at its end.
		FILEENTRY Entry;
		memset(&Entry, 0, sizeof(Entry));
		Entry.uTime = GetBig32(pEntry + 8);
		Entry.uMode = GetBig32(pEntry + 24);
		Entry.uSize = GetBig32(pEntry + 36);
		memcpy(&Entry.Id, pEntry + 40, ID_BYTES);
		Entry.uStage = (byte)((uFlags >> FLAG_STAGE) & 3);
		Entry.bSkip = (uFlags & FLAG_EXTENDED) && ((((uint)pEntry[62] << 8) | pEntry[63]) & EXTRA_SKIP);
		Entry.sPath = (char *)sName;
		uAt += (uFixed + uName + 8) & ~7u;
		if(!uName || uAt > uSize - ID_BYTES)
		{
			return Fail("%s is damaged.", sPath);
		}
		this->Append(&Entry);
	}
	return true;
}

bool GitIndex::Write(void)
{
	ByteBuffer Data;
	bool bExtended = false;
	for(uint uEntry = 0; uEntry < this->Count(); uEntry++)
	{
		bExtended = bExtended || this->Entries[uEntry].bSkip;
	}
	byte uHeader[INDEX_HEADER];
	memcpy(uHeader, "DIRC", 4);
	PutBig32(uHeader + 4, bExtended ? 3 : 2);
	PutBig32(uHeader + 8, this->Count());
	Data.Add(uHeader, sizeof(uHeader));
	for(uint uEntry = 0; uEntry < this->Count(); uEntry++)
	{
		const FILEENTRY *pEntry = &this->Entries[uEntry];
		const uint uName = strlen(pEntry->sPath);
		const uint uFlags = ((uint)pEntry->uStage << FLAG_STAGE) | (pEntry->bSkip ? FLAG_EXTENDED : 0) | (uName < FLAG_NAME ? uName : FLAG_NAME);
		byte uFixed[ENTRY_FIXED + 2];
		memset(uFixed, 0, sizeof(uFixed));
		PutBig32(uFixed, pEntry->uTime);
		PutBig32(uFixed + 8, pEntry->uTime);
		PutBig32(uFixed + 24, pEntry->uMode);
		PutBig32(uFixed + 36, pEntry->uSize);
		memcpy(uFixed + 40, &pEntry->Id, ID_BYTES);
		uFixed[60] = (byte)(uFlags >> 8);
		uFixed[61] = (byte)uFlags;
		uFixed[62] = pEntry->bSkip ? (byte)(EXTRA_SKIP >> 8) : 0;
		const uint uLength = ENTRY_FIXED + (pEntry->bSkip ? 2 : 0);
		static const byte uZeros[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
		Data.Add(uFixed, uLength);
		Data.Add(pEntry->sPath, uName);
		Data.Add(uZeros, ((uLength + uName + 8) & ~7u) - uLength - uName);
	}
	SHA1_CTX Context;
	OBJECTID Hash;
	SHA1Init(&Context);
	SHA1Update(&Context, Data.Data(), (uint)Data.Size());
	SHA1Final(Hash.uBytes, &Context);
	Data.Add(&Hash, ID_BYTES);
	this->bChanged = false;
	return SaveFile(this->sFile, Data.Data(), Data.Size());
}

bool GitIndex::WriteIfChanged(void)
{
	return !this->bChanged || this->Write();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FILEENTRY *GitIndex::Set(const char *sPath, uint uMode, const OBJECTID *pId)
{
	char *sNew = CopyOf(sPath);		//Before Remove(), sPath can be the one in the list.
	this->Remove(sNew);
	FILEENTRY Entry;
	memset(&Entry, 0, sizeof(Entry));
	Entry.sPath = sNew;
	Entry.uMode = uMode;
	Entry.Id = *pId;
	const uint uAt = this->LowerBound(sNew);
	this->Entries.Insert(uAt, Entry);
	this->bChanged = true;
	return &this->Entries[uAt];
}

void GitIndex::SetStage(const char *sPath, uint uStage, uint uMode, const OBJECTID *pId)
{
	uint uAt = this->LowerBound(sPath);
	while(uAt < this->Count() && strcmp(this->Entries[uAt].sPath, sPath) == 0 && this->Entries[uAt].uStage < uStage)
	{
		uAt++;
	}
	FILEENTRY Entry;
	memset(&Entry, 0, sizeof(Entry));
	Entry.sPath = CopyOf(sPath);
	Entry.uMode = uMode;
	Entry.Id = *pId;
	Entry.uStage = (byte)uStage;
	this->Entries.Insert(uAt, Entry);
	this->bChanged = true;
}

bool GitIndex::Remove(const char *sPath)
{
	bool bFound = false;
	int iEntry;
	while((iEntry = this->Find(sPath)) >= 0)
	{
		char *sOld = this->Entries[iEntry].sPath;
		this->Entries.Remove(iEntry);
		bFound = true;
		this->bChanged = true;
		if(sOld == sPath)
		{
			free(sOld);
			return true;	//sPath is gone. Callers that pass one of the list only do that for entries without a conflict.
		}
		free(sOld);
	}
	return bFound;
}

bool GitIndex::HasConflicts(void) const
{
	for(uint uEntry = 0; uEntry < this->Count(); uEntry++)
	{
		if(this->Entries[uEntry].uStage)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

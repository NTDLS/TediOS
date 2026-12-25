////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_OBJECTSTORE_CPP_
#define _GIT_OBJECTSTORE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class of ObjectStore.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ObjectStore.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CACHE_BYTES		(48 * 1024 * 1024)
#define CACHE_LARGEST	(8 * 1024 * 1024)
#define MAX_CHAIN		10000		//Deltas of deltas. Git itself makes at most 4095.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ObjectStore::ObjectStore(void)
{
	this->sDirectory[0] = '\0';
	this->sPacks[0] = '\0';
	this->pCache = (CACHED *)Allocate(NULL, CACHE_SLOTS * sizeof(CACHED));
	memset(this->pCache, 0, CACHE_SLOTS * sizeof(CACHED));
	this->uCacheSize = 0;
	this->uDepth = 0;
}

ObjectStore::~ObjectStore(void)
{
	this->ClosePacks();
	free(this->pCache);
}

void ObjectStore::ClosePacks(void)
{
	this->ClearCache();
	for(uint uPack = 0; uPack < this->Packs.Count(); uPack++)
	{
		delete this->Packs[uPack];
	}
	this->Packs.Cut(0);
}

bool ObjectStore::Open(const char *sPath)
{
	snprintf(this->sDirectory, sizeof(this->sDirectory), "%s", sPath);
	return JoinPath(this->sPacks, sPath, "pack") && this->LoadPacks();
}

bool ObjectStore::LoadPacks(void)
{
	SYSFILEINFO Info;
	uint uPosition = 0;
	TextList Names;
	this->ClosePacks();
	while(FileSystem::ReadDirectory(this->sPacks, &uPosition, &Info, 1) == 1)
	{
		const uint uLength = strlen(Info.sName);
		if(uLength > 4 && strcmpi(Info.sName + uLength - 4, ".idx") == 0)
		{
			Names.Add(Info.sName);
		}
	}
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		char sPath[APPLICATION_MAX_PATH];
		PackFile *pPack = new PackFile;
		if(!JoinPath(sPath, this->sPacks, Names[uName]) || !pPack->Open(sPath))
		{
			delete pPack;
			return false;
		}
		this->Packs.Add(pPack);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ObjectStore::ClearCache(void)
{
	for(uint uSlot = 0; uSlot < CACHE_SLOTS; uSlot++)
	{
		free(this->pCache[uSlot].pData);
	}
	memset(this->pCache, 0, CACHE_SLOTS * sizeof(CACHED));
	this->uCacheSize = 0;
}

//Where an object is if it is in the cache.
ObjectStore::CACHED *ObjectStore::CacheSlot(PackFile *pPack, ui64 uOffset)
{
	const uint uHash = (uint)(uOffset ^ (uOffset >> 11) ^ (uOffset >> 23)) + (uint)((uintptr_t)pPack >> 5);
	return &this->pCache[uHash & (CACHE_SLOTS - 1)];
}

void ObjectStore::AddToCache(PackFile *pPack, ui64 uOffset, uint uType, const ByteBuffer *pData)
{
	if(pData->Size() > CACHE_LARGEST)
	{
		return;
	}
	if(this->uCacheSize + pData->Size() > CACHE_BYTES)
	{
		this->ClearCache();
	}
	CACHED *pSlot = this->CacheSlot(pPack, uOffset);
	this->uCacheSize -= pSlot->uSize;
	free(pSlot->pData);
	pSlot->pPack = pPack;
	pSlot->uOffset = uOffset;
	pSlot->uType = uType;
	pSlot->uSize = (uint)pData->Size();
	pSlot->pData = (byte *)Allocate(NULL, pData->Size());
	memcpy(pSlot->pData, pData->Data(), pData->Size());
	this->uCacheSize += pSlot->uSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ObjectStore::LoosePath(const OBJECTID *pId, char *sOut) const
{
	char sId[ID_TEXT_SIZE], sName[ID_TEXT_SIZE + 1];
	FormatId(pId, sId);
	snprintf(sName, sizeof(sName), "%c%c\\%s", sId[0], sId[1], sId + 2);
	return JoinPath(sOut, this->sDirectory, sName);
}

//An object with a file of its own: "blob 12", a 0, and then the data.
bool ObjectStore::ReadLoose(const char *sPath, ByteBuffer *pOut, uint *pType)
{
	ByteBuffer Packed;
	if(!ReadFile(sPath, &Packed))
	{
		return false;
	}
	if(!Decompress(Packed.Data(), Packed.Size(), pOut))
	{
		return Fail("%s is damaged.", sPath);
	}
	const char *sHeader = pOut->Text();
	const uint uHeader = strlen(sHeader);
	const int iSpace = IndexOf(sHeader, ' ');
	char sType[16];
	if(iSpace <= 0 || iSpace >= (int)sizeof(sType) || uHeader >= pOut->Size())
	{
		return Fail("%s is damaged.", sPath);
	}
	memcpy(sType, sHeader, iSpace);
	sType[iSpace] = '\0';
	*pType = TypeOf(sType);
	if(*pType == OBJECT_NONE || ParseNumber(sHeader + iSpace + 1, 0xFFFFFFFFu) != pOut->Size() - uHeader - 1)
	{
		return Fail("%s is damaged.", sPath);
	}
	pOut->Remove(0, uHeader + 1);
	return true;
}

//An object in a pack. When it is a delta, first what it is based on.
bool ObjectStore::ReadPacked(PackFile *pPack, ui64 uOffset, ByteBuffer *pOut, uint *pType)
{
	PodList<ByteBuffer *> Deltas;
	PodList<ui64> Offsets;
	PACKENTRY Entry;
	bool bOk = false;
	while(true)
	{
		const CACHED *pSlot = this->CacheSlot(pPack, uOffset);
		if(pSlot->pPack == pPack && pSlot->uOffset == uOffset)
		{
			pOut->Clear();
			pOut->Add(pSlot->pData, pSlot->uSize);
			*pType = pSlot->uType;
			bOk = true;
			break;
		}
		if(!pPack->Reader.ReadEntry(uOffset, &Entry, pOut))
		{
			break;
		}
		if(Entry.uType <= OBJECT_TAG)
		{
			*pType = Entry.uType;
			bOk = true;
			if(Deltas.Count())
			{
				this->AddToCache(pPack, uOffset, *pType, pOut);
			}
			break;
		}
		ByteBuffer *pDelta = new ByteBuffer;
		pDelta->Swap(pOut);
		Deltas.Add(pDelta);
		Offsets.Add(uOffset);
		if(Deltas.Count() > MAX_CHAIN)
		{
			Fail("A pack is damaged: a delta is based on itself.");
			break;
		}
		if(Entry.uType == DELTA_OFFSET)
		{
			uOffset = Entry.uBase;
		}
		else if(!pPack->Find(&Entry.BaseId, &uOffset))
		{
			bOk = this->Read(&Entry.BaseId, OBJECT_NONE, pOut, pType);	//In another pack.
			break;
		}
	}
	ByteBuffer Result;
	for(uint uDelta = Deltas.Count(); uDelta-- > 0; )
	{
		bOk = bOk && ApplyDelta(pOut, Deltas[uDelta], &Result);
		if(bOk)
		{
			pOut->Swap(&Result);
			this->AddToCache(pPack, Offsets[uDelta], *pType, pOut);
		}
		delete Deltas[uDelta];
	}
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ObjectStore::FindPacked(const OBJECTID *pId, PackFile **ppPack, ui64 *pOffset)
{
	for(uint uPack = 0; uPack < this->Packs.Count(); uPack++)
	{
		if(this->Packs[uPack]->Find(pId, pOffset))
		{
			*ppPack = this->Packs[uPack];
			if(uPack)
			{
				this->Packs[uPack] = this->Packs[0];	//The next one is probably in the same pack.
				this->Packs[0] = *ppPack;
			}
			return true;
		}
	}
	return false;
}

bool ObjectStore::Has(const OBJECTID *pId)
{
	PackFile *pPack;
	ui64 uOffset;
	char sPath[APPLICATION_MAX_PATH];
	return this->FindPacked(pId, &pPack, &uOffset) || (this->LoosePath(pId, sPath) && FileExists(sPath));
}

bool ObjectStore::Read(const OBJECTID *pId, uint uExpected, ByteBuffer *pOut, uint *pType)
{
	PackFile *pPack;
	ui64 uOffset;
	uint uType = OBJECT_NONE;
	char sPath[APPLICATION_MAX_PATH], sId[ID_TEXT_SIZE];
	FormatId(pId, sId);
	if(this->uDepth > 50)
	{
		return Fail("The object %s is based on itself.", sId);
	}
	this->uDepth++;
	bool bOk;
	if(this->FindPacked(pId, &pPack, &uOffset))
	{
		bOk = this->ReadPacked(pPack, uOffset, pOut, &uType);
	}
	else if(!this->LoosePath(pId, sPath) || !FileExists(sPath))
	{
		bOk = Fail("The object %s is missing in this repository.", sId);
	}
	else{
		bOk = this->ReadLoose(sPath, pOut, &uType);
	}
	this->uDepth--;
	if(bOk && uExpected != OBJECT_NONE && uType != uExpected)
	{
		return Fail("%s is a %s, and not a %s.", sId, TypeName(uType), TypeName(uExpected));
	}
	if(pType)
	{
		*pType = uType;
	}
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ObjectStore::Write(uint uType, const void *pData, size_t uBytes, OBJECTID *pOut)
{
	char sPath[APPLICATION_MAX_PATH];
	HashObject(uType, pData, uBytes, pOut);
	if(this->Has(pOut))
	{
		return true;
	}
	ByteBuffer Plain;
	ByteBuffer Packed;
	Plain.Reserve(uBytes + 32);
	Plain.AddFormat("%s %u", TypeName(uType), (uint)uBytes);
	Plain.AddByte(0);
	Plain.Add(pData, uBytes);
	Compress(Plain.Data(), Plain.Size(), &Packed);
	return this->LoosePath(pOut, sPath) && SaveFile(sPath, Packed.Data(), Packed.Size());
}

bool ObjectStore::WriteFile(const char *sPath, OBJECTID *pOut)
{
	ByteBuffer Data;
	return ReadFile(sPath, &Data) && this->Write(OBJECT_BLOB, Data.Data(), Data.Size(), pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ObjectStore::FindShort(const char *sDigits, OBJECTID *pOut)
{
	char sLow[ID_TEXT_SIZE], sId[ID_TEXT_SIZE], sPath[APPLICATION_MAX_PATH];
	OBJECTID Id;
	const uint uLength = strlen(sDigits);
	uint uFound = 0;
	if(uLength < 4 || uLength > ID_BYTES * 2)
	{
		return 0;
	}
	snprintf(sLow, sizeof(sLow), "%s", sDigits);
	PadRight(sLow, '0', ID_BYTES * 2);
	LCase(sLow);
	if(!ParseId(sLow, &Id))
	{
		return 0;
	}
	const OBJECTID Lowest = Id;

	for(uint uPack = 0; uPack < this->Packs.Count(); uPack++)
	{
		for(uint uIndex = this->Packs[uPack]->LowerBound(&Lowest); uIndex < this->Packs[uPack]->Count(); uIndex++)
		{
			this->Packs[uPack]->GetId(uIndex, &Id);
			if(strncmp(FormatId(&Id, sId), sLow, uLength) != 0)
			{
				break;
			}
			if(!uFound || !SameId(&Id, pOut))
			{
				uFound++;
				*pOut = Id;
			}
		}
	}

	char sFirst[3] = { sLow[0], sLow[1], '\0' };
	SYSFILEINFO Info;
	uint uPosition = 0;
	if(JoinPath(sPath, this->sDirectory, sFirst))
	{
		while(FileSystem::ReadDirectory(sPath, &uPosition, &Info, 1) == 1)
		{
			snprintf(sId, sizeof(sId), "%s%s", sFirst, Info.sName);
			if(strncmp(sId, sLow, uLength) == 0 && ParseId(sId, &Id) && (!uFound || !SameId(&Id, pOut)))
			{
				uFound++;
				*pOut = Id;
			}
		}
	}
	return (uFound > 2) ? 2 : uFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

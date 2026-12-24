////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PACKINDEXER_CPP_
#define _GIT_PACKINDEXER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class of PackIndexer.h: first all objects in the order of the pack, which gives the ids of those that are complete. Then, from each
        of them, the deltas that are based on it, and the deltas of those. Only one such line is in the memory at a time.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PackIndexer.h"
#include "../../../Common/SHA1/SHA1.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIECE	65536

struct PackIndexer::LEVEL {
	uint uEntry;
	int iNextChild;		//In Entries.
	uint uNextWaiting;	//In Waiting.
	ByteBuffer Data;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PackIndexer::PackIndexer(void)
{
	this->uDeltas = 0;
	this->uResolved = 0;
}

PackIndexer::~PackIndexer(void)
{
}

int PackIndexer::CompareWaiting(const WAITING *pFirst, const WAITING *pSecond)
{
	return CompareBytes(&pFirst->BaseId, &pSecond->BaseId, ID_BYTES);
}

int PackIndexer::CompareEntries(const ENTRY *pFirst, const ENTRY *pSecond)
{
	return CompareBytes(&pFirst->Id, &pSecond->Id, ID_BYTES);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The last bytes of the pack are the hash of all that is before them.
bool PackIndexer::CheckTrailer(void)
{
	SHA1_CTX Context;
	OBJECTID Hash;
	byte *pPiece = (byte *)Allocate(NULL, PIECE);
	ui64 uLeft = this->Reader.Size() - ID_BYTES;
	ui64 uAt = 0;
	bool bOk = true;
	SHA1Init(&Context);
	while(bOk && uLeft)
	{
		const uint uBytes = (uLeft < PIECE) ? (uint)uLeft : PIECE;
		bOk = this->Reader.ReadAt(uAt, pPiece, uBytes);
		if(bOk)
		{
			SHA1Update(&Context, pPiece, uBytes);
		}
		uAt += uBytes;
		uLeft -= uBytes;
	}
	free(pPiece);
	SHA1Final(Hash.uBytes, &Context);
	return bOk && this->Reader.ReadAt(uAt, &this->Trailer, ID_BYTES)
		&& (SameId(&Hash, &this->Trailer) || Fail("The pack did not arrive whole: its checksum is wrong."));
}

//The entry that starts at an offset, -1 if there is none.
int PackIndexer::FindOffset(ui64 uOffset) const
{
	uint uLow = 0;
	uint uHigh = this->Entries.Count();
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(this->Entries[uMiddle].uOffset < uOffset)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return (uLow < this->Entries.Count() && this->Entries[uLow].uOffset == uOffset) ? (int)uLow : -1;
}

bool PackIndexer::ReadAll(uint uCount)
{
	ByteBuffer Data;
	PACKENTRY Pack;
	ui64 uOffset = PACK_HEADER_SIZE;
	this->Shown.Start("Reading objects");
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		if(Cancelled() || !this->Reader.ReadEntry(uOffset, &Pack, &Data))
		{
			return false;
		}
		ENTRY Entry;
		memset(&Entry, 0, sizeof(Entry));
		Entry.uOffset = uOffset;
		Entry.uCrc = Pack.uCrc;
		Entry.uType = Pack.uType;
		Entry.iFirstChild = -1;
		Entry.iNextChild = -1;
		if(Pack.uType == DELTA_OFFSET)
		{
			const int iBase = this->FindOffset(Pack.uBase);
			if(iBase < 0)
			{
				return Fail("The pack is damaged: a delta has no base.");
			}
			Entry.iNextChild = this->Entries[iBase].iFirstChild;
			this->Entries[iBase].iFirstChild = (int)uIndex;
			this->uDeltas++;
		}
		else if(Pack.uType == DELTA_ID)
		{
			WAITING Item;
			Item.BaseId = Pack.BaseId;
			Item.uEntry = uIndex;
			this->Waiting.Add(Item);
			this->uDeltas++;
		}
		else{
			HashObject(Pack.uType, Data.Data(), Data.Size(), &Entry.Id);
			Entry.bKnown = true;
		}
		this->Entries.Add(Entry);
		uOffset = Pack.uNext;
		this->Shown.Update(uIndex + 1, uCount);
	}
	this->Shown.Finish();
	return uOffset == this->Reader.Size() - ID_BYTES || Fail("The pack is damaged: there is something after its last object.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first delta that waits for this base, or where it would be.
uint PackIndexer::FirstWaiting(const OBJECTID *pBase) const
{
	uint uLow = 0;
	uint uHigh = this->Waiting.Count();
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(CompareBytes(&this->Waiting[uMiddle].BaseId, pBase, ID_BYTES) < 0)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return uLow;
}

//The next delta of the object of this level. False after the last one.
bool PackIndexer::NextChild(LEVEL *pLevel, uint *pEntry)
{
	if(pLevel->iNextChild >= 0)
	{
		*pEntry = (uint)pLevel->iNextChild;
		pLevel->iNextChild = this->Entries[*pEntry].iNextChild;
		return true;
	}
	while(pLevel->uNextWaiting < this->Waiting.Count()
		&& SameId(&this->Waiting[pLevel->uNextWaiting].BaseId, &this->Entries[pLevel->uEntry].Id))
	{
		*pEntry = this->Waiting[pLevel->uNextWaiting++].uEntry;
		if(!this->Entries[*pEntry].bKnown)
		{
			return true;
		}
	}
	return false;
}

//Makes all objects that are based on this one, also over others.
bool PackIndexer::ResolveFrom(uint uRoot)
{
	PodList<LEVEL *> Levels;
	PACKENTRY Pack;
	bool bOk = true;

	LEVEL *pTop = new LEVEL;
	pTop->uEntry = uRoot;
	pTop->iNextChild = this->Entries[uRoot].iFirstChild;
	pTop->uNextWaiting = this->FirstWaiting(&this->Entries[uRoot].Id);
	uint uEntry;
	{
		//Most objects have no deltas, those do not have to be read again.
		LEVEL Probe;
		Probe.uEntry = uRoot;
		Probe.iNextChild = pTop->iNextChild;
		Probe.uNextWaiting = pTop->uNextWaiting;
		if(!this->NextChild(&Probe, &uEntry))
		{
			delete pTop;
			return true;
		}
	}
	bOk = this->Reader.ReadEntry(this->Entries[uRoot].uOffset, &Pack, &pTop->Data);
	Levels.Add(pTop);

	ByteBuffer Delta;
	while(Levels.Count())
	{
		LEVEL *pLevel = Levels[Levels.Count() - 1];
		if(!bOk || !this->NextChild(pLevel, &uEntry))
		{
			delete pLevel;
			Levels.Cut(Levels.Count() - 1);
			continue;
		}
		LEVEL *pNew = new LEVEL;
		bOk = !Cancelled() && this->Reader.ReadEntry(this->Entries[uEntry].uOffset, &Pack, &Delta)
			&& ApplyDelta(&pLevel->Data, &Delta, &pNew->Data);
		if(bOk)
		{
			HashObject(this->Entries[uRoot].uType, pNew->Data.Data(), pNew->Data.Size(), &this->Entries[uEntry].Id);
			this->Entries[uEntry].bKnown = true;
			this->Shown.Update(++this->uResolved, this->uDeltas);
		}
		pNew->uEntry = uEntry;
		pNew->iNextChild = this->Entries[uEntry].iFirstChild;
		pNew->uNextWaiting = this->FirstWaiting(&this->Entries[uEntry].Id);
		Levels.Add(pNew);
	}
	return bOk;
}

bool PackIndexer::ResolveAll(void)
{
	if(!this->uDeltas)
	{
		return true;
	}
	this->Waiting.Sort(CompareWaiting);
	this->Shown.Start("Resolving deltas");
	for(uint uEntry = 0; uEntry < this->Entries.Count(); uEntry++)
	{
		if(this->Entries[uEntry].uType <= OBJECT_TAG && !this->ResolveFrom(uEntry))
		{
			return false;
		}
	}
	this->Shown.Finish();
	return this->uResolved == this->uDeltas || Fail("The pack is not complete: %u objects have no base.", this->uDeltas - this->uResolved);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PackIndexer::WriteIndex(const char *sPath)
{
	this->Entries.Sort(CompareEntries);
	const uint uCount = this->Entries.Count();
	ByteBuffer Index;
	ByteBuffer Large;
	byte uNumber[8];
	Index.Reserve(8 + 256 * 4 + (size_t)uCount * (ID_BYTES + 8) + 2 * ID_BYTES);
	PutBig32(uNumber, 0xFF744F63u);
	PutBig32(uNumber + 4, 2);
	Index.Add(uNumber, 8);

	//How many ids start with each byte or a lower one.
	uint uEntry = 0;
	for(uint uFirst = 0; uFirst < 256; uFirst++)
	{
		while(uEntry < uCount && this->Entries[uEntry].Id.uBytes[0] <= uFirst)
		{
			uEntry++;
		}
		PutBig32(uNumber, uEntry);
		Index.Add(uNumber, 4);
	}
	for(uEntry = 0; uEntry < uCount; uEntry++)
	{
		Index.Add(&this->Entries[uEntry].Id, ID_BYTES);
	}
	for(uEntry = 0; uEntry < uCount; uEntry++)
	{
		PutBig32(uNumber, this->Entries[uEntry].uCrc);
		Index.Add(uNumber, 4);
	}
	for(uEntry = 0; uEntry < uCount; uEntry++)
	{
		const ui64 uOffset = this->Entries[uEntry].uOffset;
		if(uOffset < 0x80000000u)
		{
			PutBig32(uNumber, (uint)uOffset);
		}
		else{
			PutBig32(uNumber, 0x80000000u | (uint)(Large.Size() / 8));
			byte uLarge[8];
			PutBig32(uLarge, (uint)(uOffset >> 32));
			PutBig32(uLarge + 4, (uint)uOffset);
			Large.Add(uLarge, 8);
		}
		Index.Add(uNumber, 4);
	}
	Index.Add(Large.Data(), Large.Size());
	Index.Add(&this->Trailer, ID_BYTES);

	SHA1_CTX Context;
	OBJECTID Hash;
	SHA1Init(&Context);
	SHA1Update(&Context, Index.Data(), (uint)Index.Size());
	SHA1Final(Hash.uBytes, &Context);
	Index.Add(&Hash, ID_BYTES);
	return SaveFile(sPath, Index.Data(), Index.Size());
}

bool PackIndexer::Run(const char *sPath, const char *sPackDirectory, bool bQuiet)
{
	uint uCount;
	this->Shown.SetQuiet(bQuiet);
	if(!this->Reader.Open(sPath) || !this->Reader.ReadHeader(&uCount) || !this->CheckTrailer() || !this->ReadAll(uCount) || !this->ResolveAll())
	{
		return false;
	}
	this->Reader.Close();
	if(!uCount)
	{
		FileSystem::DeleteFile(sPath);
		return true;
	}

	//The pack first: a pack without an index is not used, the other way around would be an error.
	char sId[ID_TEXT_SIZE], sPack[APPLICATION_MAX_PATH], sIndex[APPLICATION_MAX_PATH];
	FormatId(&this->Trailer, sId);
	snprintf(sPack, sizeof(sPack), "%s\\pack-%s.pack", sPackDirectory, sId);
	snprintf(sIndex, sizeof(sIndex), "%s\\pack-%s.idx", sPackDirectory, sId);
	if(FileExists(sPack))
	{
		FileSystem::DeleteFile(sPath);	//The same one came before.
	}
	else if(!FileSystem::Rename(sPath, sPack))
	{
		return FailFile("Could not create", sPack);
	}
	return this->WriteIndex(sIndex);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

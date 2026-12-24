////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PACKWRITER_CPP_
#define _GIT_PACKWRITER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class of PackWriter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PackWriter.h"
#include "Compression.h"
#include "../../../Common/SHA1/SHA1.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BIT_WANTED		1
#define BIT_KNOWN		2
#define PIECE			(256 * 1024)	//Bytes that go to the file at once.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PackWriter::PackWriter(Repository *pOwner)
{
	this->pRepository = pOwner;
}

//Adds a directory with all that is in it, without what is there already or is known.
bool PackWriter::AddTree(const OBJECTID *pTree, IdTable *pOut, uint uDepth)
{
	ByteBuffer Tree;
	size_t uPosition = 0;
	uint uMode;
	const char *sName;
	OBJECTID Id;
	if(this->Known.Has(pTree) || pOut->Has(pTree))
	{
		return true;
	}
	if(uDepth > 200)
	{
		return Fail("The repository has too many directories in each other.");
	}
	pOut->Add(pTree);
	if(Cancelled() || !this->pRepository->Objects.Read(pTree, OBJECT_TREE, &Tree))
	{
		return false;
	}
	while(uPosition < Tree.Size())
	{
		if(!NextTreeEntry(&Tree, &uPosition, &uMode, &sName, &Id))
		{
			return false;
		}
		if(IsTree(uMode))
		{
			if(!this->AddTree(&Id, pOut, uDepth + 1))
			{
				return false;
			}
		}
		else if(!IsModule(uMode) && !this->Known.Has(&Id))
		{
			pOut->Add(&Id);
		}
	}
	return true;
}

bool PackWriter::Collect(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pKnown)
{
	History Walk(this->pRepository);
	IdTable New, Old;
	PodList<OBJECTID> Trees;
	OBJECTID Id;
	Commit Here;
	uint uBits;
	for(uint uIndex = 0; uIndex < pKnown->Count(); uIndex++)
	{
		if(this->pRepository->Objects.Has(&(*pKnown)[uIndex]) && this->pRepository->Peel(&(*pKnown)[uIndex], OBJECT_COMMIT, &Id))
		{
			Walk.Add(&Id, BIT_KNOWN);
		}
	}
	for(uint uIndex = 0; uIndex < pWanted->Count(); uIndex++)
	{
		//A tag with a text is an object too, and it can be of another tag.
		Id = (*pWanted)[uIndex];
		while(true)
		{
			ByteBuffer Data;
			uint uType;
			if(!this->pRepository->Objects.Read(&Id, OBJECT_NONE, &Data, &uType))
			{
				return false;
			}
			if(uType == OBJECT_COMMIT)
			{
				Walk.Add(&Id, BIT_WANTED);
				break;
			}
			if(uType == OBJECT_TREE)
			{
				Trees.Add(Id);
				break;
			}
			this->Objects.Add(&Id);
			if(uType != OBJECT_TAG)
			{
				break;
			}
			if(strncmp(Data.Text(), "object ", 7) != 0 || !ParseId(Data.Text() + 7, &Id))
			{
				return Fail("A tag is damaged.");
			}
		}
	}

	while(Walk.Next(&Id, &uBits, BIT_KNOWN))
	{
		((uBits & BIT_KNOWN) ? &Old : &New)->Add(&Id);
	}
	if(Walk.Failed())
	{
		return false;
	}
	//The commits just before the new ones are enough to know which files the other one has.
	for(uint uCommit = 0; uCommit < New.Count(); uCommit++)
	{
		if(Old.Has(New[uCommit]))
		{
			continue;
		}
		if(this->pRepository->IsShallow(New[uCommit]))
		{
			return Fail("This repository was cloned with --depth, and the older commits are needed for this. Use \"git fetch --unshallow\" first.");
		}
		if(!Here.Load(&this->pRepository->Objects, New[uCommit]))
		{
			return false;
		}
		this->Objects.Add(New[uCommit]);
		Trees.Add(Here.Tree);
		for(uint uParent = 0; uParent < Here.Parents.Count(); uParent++)
		{
			Commit Before;
			if((!New.Has(&Here.Parents[uParent]) || Old.Has(&Here.Parents[uParent]))
				&& (!Before.Load(&this->pRepository->Objects, &Here.Parents[uParent]) || !this->AddTree(&Before.Tree, &this->Known, 0)))
			{
				return false;
			}
		}
	}
	for(uint uTree = 0; uTree < Trees.Count(); uTree++)
	{
		if(!this->AddTree(&Trees[uTree], &this->Objects, 0))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PackWriter::Write(const char *sPath, bool bQuiet)
{
	File Output;
	ByteBuffer Data, Out;
	SHA1_CTX Context;
	Progress Shown;
	byte uHeader[PACK_HEADER_SIZE];
	if(!Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return FailFile("Could not write", sPath);
	}
	SHA1Init(&Context);
	Shown.SetQuiet(bQuiet);
	Shown.Start("Packing objects");
	memcpy(uHeader, "PACK", 4);
	PutBig32(uHeader + 4, 2);
	PutBig32(uHeader + 8, this->Objects.Count());
	Out.Add(uHeader, sizeof(uHeader));
	for(uint uObject = 0; uObject <= this->Objects.Count(); uObject++)
	{
		const bool bLast = (uObject == this->Objects.Count());
		if(!bLast)
		{
			uint uType;
			if(Cancelled() || !this->pRepository->Objects.Read(this->Objects[uObject], OBJECT_NONE, &Data, &uType))
			{
				return false;
			}
			//The type and the size: 4 bits of it in the first byte, 7 in each that follows.
			size_t uSize = Data.Size();
			byte uByte = (byte)((uType << 4) | (uSize & 15));
			for(uSize >>= 4; uSize; uSize >>= 7)
			{
				Out.AddByte((byte)(uByte | 0x80));
				uByte = (byte)(uSize & 0x7F);
			}
			Out.AddByte(uByte);
			Compress(Data.Data(), Data.Size(), &Out);
			Shown.Update(uObject + 1, this->Objects.Count());
		}
		if(bLast || Out.Size() >= PIECE)
		{
			SHA1Update(&Context, Out.Data(), (uint)Out.Size());
			if(bLast)
			{
				OBJECTID Hash;
				SHA1Final(Hash.uBytes, &Context);
				Out.Add(&Hash, ID_BYTES);
			}
			if(Output.Write(Out.Data(), (uint)Out.Size()) != Out.Size())
			{
				return FailFile("Could not write", sPath);
			}
			Out.SetSize(0);
		}
	}
	Shown.Finish();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

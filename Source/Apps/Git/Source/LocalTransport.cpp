////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_LOCALTRANSPORT_CPP_
#define _GIT_LOCALTRANSPORT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A repository in another directory, see Transport.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "LocalTransport.h"
#include "PackIndexer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool LocalTransport::Open(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(!FullPath(sPath, sFull))
	{
		return Fail("The path is too long: %s", sPath);
	}
	return this->Other.Open(sFull);
}

bool LocalTransport::Connect(bool bPush, RefList *pOut, char *sHead)
{
	OBJECTID Id;
	(void)bPush;
	if(!this->Other.Refs.ReadSymbolic("HEAD", sHead))
	{
		sHead[0] = '\0';
	}
	if(this->Other.Head(&Id))
	{
		pOut->Add("HEAD", &Id);
	}
	RefList All;
	this->Other.Refs.List("refs/", &All);
	for(uint uRef = 0; uRef < All.Count(); uRef++)
	{
		REF *pRef = pOut->Add(All[uRef].sName, &All[uRef].Id);
		if(strncmp(pRef->sName, REF_TAGS, sizeof(REF_TAGS) - 1) == 0)
		{
			pRef->bPeeled = this->Other.Peel(&pRef->Id, OBJECT_NONE, &pRef->Peeled) && !SameId(&pRef->Id, &pRef->Peeled);
		}
	}
	return true;
}

bool LocalTransport::Fetch(const PodList<OBJECTID> *pWanted, const PodList<OBJECTID> *pHave, uint uDepth, IdTable *pShallow, const char *sPackPath)
{
	PackWriter Pack(&this->Other);
	if(uDepth || pShallow->Count())
	{
		return Fail("--depth only works with a server.");
	}
	return Pack.Collect(pWanted, pHave) && Pack.Write(sPackPath, this->bQuiet);
}

bool LocalTransport::Push(PodList<REFCHANGE> *pChanges, PackWriter *pPack)
{
	char sPath[APPLICATION_MAX_PATH], sHead[REF_MAX_NAME];
	if(pPack)
	{
		PackIndexer Indexer;
		if(!JoinPath(sPath, this->Other.Objects.PackDirectory(), "tmp_push.pack") || !MakeDirectoriesFor(sPath))
		{
			return false;
		}
		if(!pPack->Write(sPath, this->bQuiet) || !Indexer.Run(sPath, this->Other.Objects.PackDirectory(), true))
		{
			FileSystem::DeleteFile(sPath);
			return false;
		}
	}
	for(uint uChange = 0; uChange < pChanges->Count(); uChange++)
	{
		REFCHANGE *pChange = &(*pChanges)[uChange];
		pChange->bOk = false;
		//The files of somebody who works there would not fit to the commit anymore.
		if(!this->Other.IsBare() && this->Other.Refs.ReadSymbolic("HEAD", sHead) && strcmp(sHead, pChange->sName) == 0)
		{
			strcpy(pChange->sReason, "this branch is checked out there");
			continue;
		}
		pChange->bOk = IsZeroId(&pChange->New) ? this->Other.Refs.Delete(pChange->sName) : this->Other.Refs.Write(pChange->sName, &pChange->New);
		if(!pChange->bOk)
		{
			snprintf(pChange->sReason, sizeof(pChange->sReason), "%s", FailText());
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Transport *OpenTransport(Repository *pOurs, const char *sAddress)
{
	if(IsUrl(sAddress))
	{
		URL Url;
		return ParseUrl(sAddress, &Url) ? new HttpTransport(pOurs, &Url) : NULL;
	}
	LocalTransport *pLocal = new LocalTransport;
	if(!pLocal->Open(sAddress))
	{
		delete pLocal;
		return NULL;
	}
	return pLocal;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

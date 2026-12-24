////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_REMOTE_CPP_
#define _GIT_REMOTE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Remote.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Remote.h"
#include "PackIndexer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_HAVE		512		//Commits that the server is told about. It does not need to know all, only one that is not too old.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The address of a remote, or the text itself if there is no remote with this name.
static const char *AddressOf(Repository *pRepository, const char *sRemote, bool bPush)
{
	char sName[REF_MAX_NAME + 32];
	const char *sAddress = NULL;
	if(bPush)
	{
		snprintf(sName, sizeof(sName), "remote.%s.pushurl", sRemote);
		sAddress = pRepository->Config.Get(sName, NULL);
	}
	snprintf(sName, sizeof(sName), "remote.%s.url", sRemote);
	return sAddress ? sAddress : pRepository->Config.Get(sName, sRemote);
}

static Transport *Open(Repository *pRepository, const char *sRemote, bool bPush)
{
	const char *sAddress = AddressOf(pRepository, sRemote, bPush);
	if(sAddress == sRemote && IndexOf(sRemote, '/') < 0 && IndexOf(sRemote, '\\') < 0 && IndexOf(sRemote, ':') < 0 && !DirectoryExists(sRemote))
	{
		Fail("There is no remote %s. \"git remote add %s <address>\" makes one.", sRemote, sRemote);
		return NULL;
	}
	return OpenTransport(pRepository, sAddress);
}

//One rule like "+refs/heads/*:refs/remotes/origin/*". False if it does not fit the name.
static bool ApplyRule(const char *sRule, const char *sName, char *sOut)
{
	sRule += (*sRule == '+') ? 1 : 0;
	const int iColon = IndexOf(sRule, ':');
	if(iColon <= 0 || !sRule[iColon + 1])
	{
		return false;
	}
	const char *sTo = sRule + iColon + 1;
	const int iStar = IndexOf(sRule, '*');
	if(iStar < 0 || iStar > iColon)
	{
		if((int)strlen(sName) != iColon || strncmp(sName, sRule, iColon) != 0)
		{
			return false;
		}
		snprintf(sOut, REF_MAX_NAME, "%s", sTo);
		return true;
	}
	const int iToStar = IndexOf(sTo, '*');
	const int iEnd = iColon - iStar - 1;		//Characters after the star.
	const int iName = (int)strlen(sName);
	if(iToStar < 0 || iName < iStar + iEnd || strncmp(sName, sRule, iStar) != 0 || strncmp(sName + iName - iEnd, sRule + iStar + 1, iEnd) != 0)
	{
		return false;
	}
	char *sPart = CopyOf(sName + iStar, iName - iStar - iEnd);
	char *sStart = CopyOf(sTo, iToStar);
	const bool bOk = (uint)snprintf(sOut, REF_MAX_NAME, "%s%s%s", sStart, sPart, sTo + iToStar + 1) < REF_MAX_NAME;
	free(sPart);
	free(sStart);
	return bOk;
}

bool TrackingName(Repository *pRepository, const char *sRemote, const char *sName, char *sOut)
{
	char sSetting[REF_MAX_NAME + 32];
	snprintf(sSetting, sizeof(sSetting), "remote.%s.fetch", sRemote);
	for(uint uValue = 0; uValue < pRepository->Config.Count(); uValue++)
	{
		if(strcmp(pRepository->Config.NameAt(uValue), sSetting) == 0 && ApplyRule(pRepository->Config.ValueAt(uValue), sName, sOut)
			&& RefStore::IsValidName(sOut) && strncmp(sOut, "refs/", 5) == 0)
		{
			return true;
		}
	}
	return false;
}

bool FindUpstream(Repository *pRepository, const char *sBranch, char *sRemote, char *sMerge, char *sTracking)
{
	char sName[REF_MAX_NAME + 32];
	snprintf(sName, sizeof(sName), "branch.%s.remote", sBranch);
	const char *sFound = pRepository->Config.Get(sName, NULL);
	snprintf(sName, sizeof(sName), "branch.%s.merge", sBranch);
	const char *sFoundMerge = pRepository->Config.Get(sName, NULL);
	if(!sFound || !sFoundMerge)
	{
		return false;
	}
	snprintf(sRemote, REF_MAX_NAME, "%s", sFound);
	snprintf(sMerge, REF_MAX_NAME, "%s", sFoundMerge);
	return TrackingName(pRepository, sRemote, sMerge, sTracking);
}

//"refs/heads/main" as "main".
static const char *ShortName(const char *sName)
{
	return strncmp(sName, REF_HEADS, 11) == 0 ? sName + 11 : strncmp(sName, REF_TAGS, 10) == 0 ? sName + 10
		: strncmp(sName, REF_REMOTES, 13) == 0 ? sName + 13 : sName;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The commits that we have, the newest ones after those that branches are at.
static void ListHave(Repository *pRepository, PodList<OBJECTID> *pOut)
{
	RefList Refs;
	IdTable Listed;
	History Walk(pRepository);
	OBJECTID Id;
	uint uBits;
	pRepository->Refs.List("refs/", &Refs);
	if(pRepository->Head(&Id))
	{
		Refs.Add("HEAD", &Id);
	}
	for(uint uRef = 0; uRef < Refs.Count(); uRef++)
	{
		if(pRepository->Objects.Has(&Refs[uRef].Id) && pRepository->Peel(&Refs[uRef].Id, OBJECT_COMMIT, &Id))
		{
			Walk.Add(&Id, 1);
			if(Listed.Count() < MAX_HAVE / 2)
			{
				Listed.Add(&Id);
			}
		}
	}
	while(Listed.Count() < MAX_HAVE && Walk.Next(&Id, &uBits))
	{
		Listed.Add(&Id);
	}
	for(uint uId = 0; uId < Listed.Count(); uId++)
	{
		pOut->Add(*Listed[uId]);
	}
}

//Gets the pack, and puts it into the repository.
static bool GetPack(Repository *pRepository, Transport *pTransport, const PodList<OBJECTID> *pWanted, uint uDepth, bool bQuiet)
{
	char sPath[APPLICATION_MAX_PATH];
	PodList<OBJECTID> Have;
	IdTable Shallow;
	PackIndexer Indexer;
	ListHave(pRepository, &Have);
	for(uint uIndex = 0; uIndex < pRepository->ShallowCommits()->Count(); uIndex++)
	{
		Shallow.Add((*pRepository->ShallowCommits())[uIndex]);
	}
	const bool bWasShallow = Shallow.Count() != 0;
	if(!JoinPath(sPath, pRepository->Objects.PackDirectory(), "tmp_fetch.pack"))
	{
		return false;
	}
	if(!pTransport->Fetch(pWanted, &Have, uDepth, &Shallow, sPath) || !Indexer.Run(sPath, pRepository->Objects.PackDirectory(), bQuiet))
	{
		FileSystem::DeleteFile(sPath);
		return false;
	}
	return (!(bWasShallow || Shallow.Count()) || pRepository->SaveShallow(&Shallow)) && pRepository->Objects.LoadPacks();
}

//A line like "   1a2b3c4..5d6e7f8  main -> origin/main".
static void PrintUpdate(Repository *pRepository, const char *sFrom, const char *sTo, const OBJECTID *pOld, const OBJECTID *pNew)
{
	char sOld[ID_TEXT_SIZE], sNew[ID_TEXT_SIZE], sWhat[64];
	const char *sNote = "";
	if(!pOld || IsZeroId(pOld))
	{
		strcpy(sWhat, strncmp(sTo, REF_TAGS, 10) == 0 ? " * [new tag]       " : " * [new branch]    ");
	}
	else if(!pNew || IsZeroId(pNew))
	{
		strcpy(sWhat, " - [deleted]       ");
	}
	else{
		//Both are needed to know if commits got lost, and after --depth that is not always known.
		const bool bForward = !pRepository->Objects.Has(pOld) || pRepository->IsAncestor(pOld, pNew);
		snprintf(sWhat, sizeof(sWhat), " %c %s%s%s%s", bForward ? ' ' : '+', FormatShortId(pOld, sOld), bForward ? ".." : "...", FormatShortId(pNew, sNew),
			bForward ? " " : "");
		sNote = bForward ? "" : "  (forced)";
	}
	Output::Print("%s ", sWhat);
	Output::PrintText(ShortName(sFrom));
	Output::Print(" -> ");
	Output::PrintText(ShortName(sTo));
	Output::Print("%s\n", sNote);
}

bool FetchRemote(Repository *pRepository, const char *sRemote, const FETCHOPTIONS *pOptions, OBJECTID *pFetched, char *sHead)
{
	RefList Theirs, New;
	TextList From;				//The name there, for each of New.
	PodList<OBJECTID> Wanted;
	IdTable Listed;
	char sTheirHead[REF_MAX_NAME], sName[REF_MAX_NAME];
	bool bFound = false;
	Transport *pTransport = Open(pRepository, sRemote, false);
	if(!pTransport)
	{
		return false;
	}
	pTransport->SetQuiet(pOptions->bQuiet);
	if(!pTransport->Connect(false, &Theirs, sTheirHead))
	{
		delete pTransport;
		return false;
	}
	if(sHead)
	{
		strcpy(sHead, sTheirHead);
	}

	//Which of theirs, and what they are called here.
	for(uint uRef = 0; uRef < Theirs.Count(); uRef++)
	{
		const REF *pRef = &Theirs[uRef];
		const bool bTag = strncmp(pRef->sName, REF_TAGS, 10) == 0;
		bool bWant = false;
		if(pOptions->sBranch)
		{
			bWant = strcmp(pRef->sName, pOptions->sBranch) == 0 || (strncmp(pRef->sName, REF_HEADS, 11) == 0 && strcmp(pRef->sName + 11, pOptions->sBranch) == 0)
				|| (bTag && strcmp(pRef->sName + 10, pOptions->sBranch) == 0 && !bFound);
		}
		else if(strcmp(pRef->sName, sTheirHead[0] ? sTheirHead : "HEAD") == 0 && pFetched)
		{
			*pFetched = pRef->Id;
		}
		if(bWant)
		{
			bFound = true;
			if(pFetched)
			{
				*pFetched = pRef->Id;
			}
		}
		const bool bMapped = (bWant || !pOptions->sBranch) && !bTag && TrackingName(pRepository, sRemote, pRef->sName, sName);
		if(bMapped)
		{
			New.Add(sName, &pRef->Id);
			From.Add(pRef->sName);
		}
		//A tag: when we want all, when it was asked for, or when we have its commit already.
		bool bTagWanted = false;
		if(bTag)
		{
			OBJECTID Old;
			bTagWanted = (bWant || pOptions->bAllTags || pRepository->Objects.Has(pRef->bPeeled ? &pRef->Peeled : &pRef->Id))
				&& !pRepository->Refs.Read(pRef->sName, &Old);
		}
		if((bWant || bMapped || bTagWanted) && !Listed.Has(&pRef->Id) && (pOptions->uDepth || !pRepository->Objects.Has(&pRef->Id)))
		{
			Listed.Add(&pRef->Id);
			Wanted.Add(pRef->Id);
		}
	}
	bool bOk = true;
	if(pOptions->sBranch && !bFound)
	{
		bOk = Fail("There is no branch %s there.", pOptions->sBranch);
	}
	else if(Wanted.Count())
	{
		bOk = GetPack(pRepository, pTransport, &Wanted, pOptions->uDepth, pOptions->bQuiet);
	}
	delete pTransport;
	if(!bOk)
	{
		return false;
	}

	//All tags whose commit is here now.
	for(uint uRef = 0; uRef < Theirs.Count(); uRef++)
	{
		OBJECTID Old;
		if(strncmp(Theirs[uRef].sName, REF_TAGS, 10) == 0 && pRepository->Objects.Has(&Theirs[uRef].Id) && !pRepository->Refs.Read(Theirs[uRef].sName, &Old))
		{
			New.Add(Theirs[uRef].sName, &Theirs[uRef].Id);
			From.Add(Theirs[uRef].sName);
		}
	}
	RefList Changed, Ours;
	TextList Removed;
	const bool bNames = !pOptions->bQuiet && !pOptions->bNoNames;
	bool bTitle = !bNames;
	pRepository->Refs.List("refs/", &Ours);
	for(uint uRef = 0; uRef < New.Count(); uRef++)
	{
		const REF *pOld = Ours.Find(New[uRef].sName);
		if(pOld && SameId(&pOld->Id, &New[uRef].Id))
		{
			continue;
		}
		Changed.Add(New[uRef].sName, &New[uRef].Id);
		if(bNames)
		{
			if(!bTitle)
			{
				Output::Print("From %s\n", sRemote);
				bTitle = true;
			}
			PrintUpdate(pRepository, From[uRef], New[uRef].sName, pOld ? &pOld->Id : NULL, &New[uRef].Id);
		}
	}
	if(pOptions->bPrune && !pOptions->sBranch)
	{
		char sPrefix[REF_MAX_NAME];
		snprintf(sPrefix, sizeof(sPrefix), REF_REMOTES "%s/", sRemote);
		for(uint uRef = 0; uRef < Ours.Count(); uRef++)
		{
			const char *sOurs = Ours[uRef].sName;
			if(strncmp(sOurs, sPrefix, strlen(sPrefix)) == 0 && strcmp(sOurs + strlen(sPrefix), "HEAD") != 0 && !New.Find(sOurs))
			{
				Removed.Add(sOurs);
				if(bNames)
				{
					PrintUpdate(pRepository, "(none)", sOurs, &Ours[uRef].Id, NULL);
				}
			}
		}
	}
	return (!Changed.Count() && !Removed.Count()) || pRepository->Refs.Update(&Changed, &Removed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which ref "name" means there: the one that exists, or else a branch.
static bool TheirName(const RefList *pTheirs, const char *sName, const char *sOurs, char *sOut)
{
	if(strncmp(sName, "refs/", 5) == 0)
	{
		snprintf(sOut, REF_MAX_NAME, "%s", sName);
	}
	else{
		char sTag[REF_MAX_NAME + 16];
		snprintf(sOut, REF_MAX_NAME, REF_HEADS "%s", sName);
		snprintf(sTag, sizeof(sTag), REF_TAGS "%s", sName);
		if(strncmp(sOurs, REF_TAGS, 10) == 0 || (!sOurs[0] && !pTheirs->Find(sOut) && pTheirs->Find(sTag)))
		{
			snprintf(sOut, REF_MAX_NAME, "%s", sTag);
		}
	}
	return RefStore::IsValidName(sOut) || Fail("This is not a valid name: %s", sName);
}

//Adds what one argument says. sOurs becomes the full name of our branch or tag, or "" if it is only a commit.
static bool AddChange(Repository *pRepository, const RefList *pTheirs, const char *sWhat, bool bForce, PodList<REFCHANGE> *pChanges, PodList<byte> *pForced,
	TextList *pOurs)
{
	REFCHANGE Change;
	char sOurs[REF_MAX_NAME + 16], sName[REF_MAX_NAME];
	memset(&Change, 0, sizeof(Change));
	if(*sWhat == '+')
	{
		bForce = true;
		sWhat++;
	}
	const int iColon = IndexOf(sWhat, ':');
	snprintf(sName, sizeof(sName), "%s", sWhat);
	if(iColon >= 0 && iColon < (int)sizeof(sName))
	{
		sName[iColon] = '\0';
	}
	sOurs[0] = '\0';
	if(sName[0])
	{
		OBJECTID Id;
		if((strcmp(sName, "HEAD") == 0 || strcmp(sName, "@") == 0) && pRepository->CurrentBranch(sName))
		{
			//The branch that is checked out.
		}
		snprintf(sOurs, sizeof(sOurs), REF_HEADS "%s", sName);
		if(strncmp(sName, "refs/", 5) == 0)
		{
			strcpy(sOurs, sName);
		}
		else if(!pRepository->Refs.Read(sOurs, &Id))
		{
			snprintf(sOurs, sizeof(sOurs), REF_TAGS "%s", sName);
		}
		if(!pRepository->Refs.Read(sOurs, &Change.New))
		{
			sOurs[0] = '\0';
			if(!pRepository->ResolveCommit(sName, &Change.New))
			{
				return false;
			}
			if(iColon < 0)
			{
				return Fail("%s is no branch. Say which one it should be there: %s:branch", sName, sName);
			}
		}
	}
	if(!TheirName(pTheirs, iColon >= 0 ? sWhat + iColon + 1 : sName, sOurs, Change.sName))
	{
		return false;
	}
	const REF *pOld = pTheirs->Find(Change.sName);
	if(pOld)
	{
		Change.Old = pOld->Id;
	}
	else if(!sName[0])
	{
		return Fail("There is no %s there.", ShortName(Change.sName));
	}
	pChanges->Add(Change);
	pForced->Add(bForce ? 1 : 0);
	pOurs->Add(sOurs);
	return true;
}

//Do commits get lost there? Says so.
static bool MayReplace(Repository *pRepository, const REFCHANGE *pChange)
{
	OBJECTID Old, New;
	if(IsZeroId(&pChange->Old) || IsZeroId(&pChange->New))
	{
		return true;
	}
	if(strncmp(pChange->sName, REF_TAGS, 10) == 0)
	{
		return Fail("The tag %s exists there, with another commit. -f replaces it.", ShortName(pChange->sName));
	}
	if(!pRepository->Objects.Has(&pChange->Old))
	{
		return Fail("%s has commits there that you do not have. Use \"git pull\" first.", ShortName(pChange->sName));
	}
	if(!pRepository->Peel(&pChange->Old, OBJECT_COMMIT, &Old) || !pRepository->Peel(&pChange->New, OBJECT_COMMIT, &New))
	{
		return false;
	}
	return pRepository->IsAncestor(&Old, &New)
		|| Fail("%s has commits there that yours does not have. Use \"git pull\" first, or -f to throw them away.", ShortName(pChange->sName));
}

bool PushRemote(Repository *pRepository, const char *sRemote, const TextList *pWhat, const PUSHOPTIONS *pOptions)
{
	RefList Theirs, Tracking;
	TextList Ours, Removed;
	PodList<REFCHANGE> Changes;
	PodList<byte> Forced;
	char sHead[REF_MAX_NAME], sName[REF_MAX_NAME];
	Transport *pTransport = Open(pRepository, sRemote, true);
	if(!pTransport)
	{
		return false;
	}
	pTransport->SetQuiet(pOptions->bQuiet);
	bool bOk = pTransport->Connect(true, &Theirs, sHead);
	for(uint uWhat = 0; bOk && uWhat < pWhat->Count(); uWhat++)
	{
		bOk = AddChange(pRepository, &Theirs, (*pWhat)[uWhat], pOptions->bForce, &Changes, &Forced, &Ours);
	}
	if(bOk && pOptions->bTags)
	{
		RefList Tags;
		pRepository->Refs.List(REF_TAGS, &Tags);
		for(uint uTag = 0; bOk && uTag < Tags.Count(); uTag++)
		{
			if(pOptions->bForce || !Theirs.Find(Tags[uTag].sName))
			{
				bOk = AddChange(pRepository, &Theirs, Tags[uTag].sName, pOptions->bForce, &Changes, &Forced, &Ours);
			}
		}
	}

	//What is the same there already does not have to be sent, but it counts for -u.
	PodList<REFCHANGE> Send;
	PodList<OBJECTID> Wanted, Known;
	for(uint uChange = 0; bOk && uChange < Changes.Count(); uChange++)
	{
		REFCHANGE *pChange = &Changes[uChange];
		pChange->bOk = SameId(&pChange->Old, &pChange->New);
		if(!pChange->bOk)
		{
			bOk = Forced[uChange] || MayReplace(pRepository, pChange);
			Send.Add(*pChange);
			if(!IsZeroId(&pChange->New))
			{
				Wanted.Add(pChange->New);
			}
		}
	}
	for(uint uRef = 0; uRef < Theirs.Count(); uRef++)
	{
		Known.Add(Theirs[uRef].Id);
	}
	if(bOk && Send.Count())
	{
		PackWriter Pack(pRepository);
		bOk = (!Wanted.Count() || Pack.Collect(&Wanted, &Known)) && pTransport->Push(&Send, Wanted.Count() ? &Pack : NULL);
	}
	delete pTransport;
	if(!bOk)
	{
		return false;
	}
	if(!Send.Count())
	{
		Output::Print("Everything is there already.\n");
	}

	bool bAll = true;
	uint uSent = 0;
	for(uint uChange = 0; uChange < Changes.Count(); uChange++)
	{
		REFCHANGE *pChange = &Changes[uChange];
		if(!SameId(&pChange->Old, &pChange->New))
		{
			if(!uSent)
			{
				Output::Print("To %s\n", sRemote);
			}
			*pChange = Send[uSent++];
			if(pChange->bOk)
			{
				PrintUpdate(pRepository, Ours[uChange][0] ? Ours[uChange] : "(commit)", pChange->sName, &pChange->Old, &pChange->New);
			}
			else{
				Output::Print(" ! [rejected]       ");
				Output::PrintText(ShortName(pChange->sName));
				Output::Print("  (");
				Output::PrintText(pChange->sReason);
				Output::Print(")\n");
				bAll = false;
				continue;
			}
		}
		if(TrackingName(pRepository, sRemote, pChange->sName, sName))
		{
			if(IsZeroId(&pChange->New))
			{
				Removed.Add(sName);
			}
			else{
				Tracking.Add(sName, &pChange->New);
			}
		}
		if(pOptions->bUpstream && strncmp(Ours[uChange], REF_HEADS, 11) == 0 && strncmp(pChange->sName, REF_HEADS, 11) == 0)
		{
			char sSetting[REF_MAX_NAME + 32];
			snprintf(sSetting, sizeof(sSetting), "branch.%s.remote", ShortName(Ours[uChange]));
			bool bSet = pRepository->Config.Set(sSetting, sRemote, false);
			snprintf(sSetting, sizeof(sSetting), "branch.%s.merge", ShortName(Ours[uChange]));
			if(!bSet || !pRepository->Config.Set(sSetting, pChange->sName, false))
			{
				return false;
			}
			Output::Print("\"git pull\" of %s uses %s of %s now.\n", ShortName(Ours[uChange]), ShortName(pChange->sName), sRemote);
		}
	}
	if((Tracking.Count() || Removed.Count()) && !pRepository->Refs.Update(&Tracking, &Removed))
	{
		return false;
	}
	return bAll || Fail("Not everything was accepted there.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

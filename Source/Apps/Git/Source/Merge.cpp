////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_MERGE_CPP_
#define _GIT_MERGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The function of Merge.h. A file that one side renamed counts as deleted, and as another new one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Merge.h"
#include "Diff.h"
#include "PatchPrinter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct CONFLICT {
	char *sPath;
	const FILEENTRY *pVersions[3];		//The common one, ours and theirs. NULL if it did not exist.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool SameFile(const FILEENTRY *pFirst, const FILEENTRY *pSecond)
{
	return (!pFirst && !pSecond) || (pFirst && pSecond && SameId(&pFirst->Id, &pSecond->Id) && pFirst->uMode == pSecond->uMode);
}

static const FILEENTRY *EntryOf(const FileList *pFiles, const char *sPath)
{
	const int iEntry = pFiles->Find(sPath);
	return (iEntry >= 0) ? &(*pFiles)[iEntry] : NULL;
}

//Merges a file that both sides changed. The result is in pResult. *pConflict: the user has to look at it.
static bool MergeFile(Repository *pRepository, const FILEENTRY *pBase, const FILEENTRY *pOurs, const FILEENTRY *pTheirs, const char *sName,
	FileList *pResult, bool *pConflict)
{
	ByteBuffer Base, Ours, Theirs, Merged;
	OBJECTID Id;
	const char *sPath = pOurs ? pOurs->sPath : pTheirs->sPath;
	*pConflict = true;
	if(!pOurs || !pTheirs)
	{
		//One side deleted it, and the other one changed it: that version stays, until the user decides.
		const FILEENTRY *pLeft = pOurs ? pOurs : pTheirs;
		Output::Print("Conflict: %s deleted it, and %s changed it: ", pOurs ? sName : "HEAD", pOurs ? "HEAD" : sName);
		Output::PrintText(sPath);
		Output::Print("\n");
		pResult->Append(sPath, pLeft->uMode, &pLeft->Id);
		return true;
	}
	const bool bText = !IsModule(pOurs->uMode) && !IsModule(pTheirs->uMode) && (pOurs->uMode & MODE_KIND) != MODE_LINK
		&& (pTheirs->uMode & MODE_KIND) != MODE_LINK;
	if(bText)
	{
		if((pBase && !pRepository->Objects.Read(&pBase->Id, OBJECT_BLOB, &Base)) || !pRepository->Objects.Read(&pOurs->Id, OBJECT_BLOB, &Ours)
			|| !pRepository->Objects.Read(&pTheirs->Id, OBJECT_BLOB, &Theirs))
		{
			return false;
		}
	}
	if(!bText || IsBinary(&Ours) || IsBinary(&Theirs))
	{
		Output::Print("Conflict: this is no text, so it has that of HEAD now: ");
		Output::PrintText(sPath);
		Output::Print("\n");
		pResult->Append(sPath, pOurs->uMode, &pOurs->Id);
		return true;
	}
	*pConflict = MergeTexts(&Base, &Ours, &Theirs, sName, &Merged) != 0;
	Output::Print(*pConflict ? "Conflict, both changed the same lines: " : "Merged: ");
	Output::PrintText(sPath);
	Output::Print("\n");
	if(!pRepository->Objects.Write(OBJECT_BLOB, Merged.Data(), Merged.Size(), &Id))
	{
		return false;
	}
	pResult->Append(sPath, (pBase && pOurs->uMode == pBase->uMode) ? pTheirs->uMode : pOurs->uMode, &Id);
	return true;
}

//Makes the list of files with the changes of both sides.
static bool MergeLists(Repository *pRepository, const FileList *pBase, const FileList *pOurs, const FileList *pTheirs, const char *sName,
	FileList *pResult, PodList<CONFLICT> *pConflicts)
{
	const FileList *pLists[] = { pBase, pOurs, pTheirs };
	uint uAt[3] = { 0, 0, 0 };
	while(true)
	{
		//The first path of the three lists.
		const char *sPath = NULL;
		for(uint uList = 0; uList < 3; uList++)
		{
			if(uAt[uList] < pLists[uList]->Count() && (!sPath || ComparePaths((*pLists[uList])[uAt[uList]].sPath, sPath) < 0))
			{
				sPath = (*pLists[uList])[uAt[uList]].sPath;
			}
		}
		if(!sPath)
		{
			return true;
		}
		const FILEENTRY *pEntries[3];
		for(uint uList = 0; uList < 3; uList++)
		{
			const bool bHere = uAt[uList] < pLists[uList]->Count() && strcmp((*pLists[uList])[uAt[uList]].sPath, sPath) == 0;
			pEntries[uList] = bHere ? &(*pLists[uList])[uAt[uList]++] : NULL;
		}

		if(SameFile(pEntries[1], pEntries[2]) || SameFile(pEntries[0], pEntries[2]))
		{
			if(pEntries[1])
			{
				pResult->Append(pEntries[1]);
			}
		}
		else if(SameFile(pEntries[0], pEntries[1]))
		{
			if(pEntries[2])
			{
				pResult->Append(pEntries[2]);
			}
		}
		else{
			bool bConflict;
			if(Cancelled() || !MergeFile(pRepository, pEntries[0], pEntries[1], pEntries[2], sName, pResult, &bConflict))
			{
				return false;
			}
			if(bConflict)
			{
				CONFLICT Conflict;
				Conflict.sPath = CopyOf(sPath);
				memcpy(Conflict.pVersions, pEntries, sizeof(pEntries));
				pConflicts->Add(Conflict);
			}
		}
	}
}

//A file of one side can have the name of a directory of the other one. That is so rare that it only has to be noticed.
static bool CheckDirectories(const FileList *pFiles)
{
	for(uint uEntry = 0; uEntry < pFiles->Count(); uEntry++)
	{
		char sDirectory[APPLICATION_MAX_PATH];
		if((uint)snprintf(sDirectory, sizeof(sDirectory), "%s/", (*pFiles)[uEntry].sPath) >= sizeof(sDirectory))
		{
			continue;
		}
		const uint uNext = pFiles->LowerBound(sDirectory);
		if(uNext < pFiles->Count() && strncmp((*pFiles)[uNext].sPath, sDirectory, strlen(sDirectory)) == 0)
		{
			return Fail("One side has a file %s, and the other one a directory. Rename one of them first.", (*pFiles)[uEntry].sPath);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Writes MERGE_HEAD and MERGE_MSG: "git commit" uses them after the user has solved the conflicts.
static bool RememberMerge(Repository *pRepository, const OBJECTID *pTheirs, const char *sMessage)
{
	char sPath[APPLICATION_MAX_PATH], sId[ID_TEXT_SIZE + 1];
	ByteBuffer Text;
	strcat(FormatId(pTheirs, sId), "\n");
	Text.AddFormat("%s\n", sMessage);
	return pRepository->GitPath("MERGE_MSG", sPath) && SaveFile(sPath, Text.Data(), Text.Size())
		&& pRepository->GitPath("MERGE_HEAD", sPath) && SaveFile(sPath, sId, strlen(sId));
}

uint MergeCommit(Repository *pRepository, const OBJECTID *pTheirs, const char *sName, const char *sMessage, bool bOnlyForward, bool bCommit)
{
	OBJECTID Head, Base, Tree, New;
	GitIndex Index;
	FileList OldFiles, TheirFiles;
	char sPath[APPLICATION_MAX_PATH], sOld[ID_TEXT_SIZE], sNew[ID_TEXT_SIZE];
	if(!pRepository->GitPath("index", sPath) || !Index.Read(sPath))
	{
		return MERGE_ERROR;
	}
	if(Index.HasConflicts() || (pRepository->GitPath("MERGE_HEAD", sPath) && FileExists(sPath)))
	{
		Fail("The last merge is not finished. Use \"git commit\" when it is, or \"git merge --abort\".");
		return MERGE_ERROR;
	}
	WorkTree Work(pRepository, &Index);
	if(!pRepository->ReadCommitFiles(pTheirs, &TheirFiles))
	{
		return MERGE_ERROR;
	}
	if(!pRepository->Head(&Head))
	{
		//There is no commit yet, so this is the first one.
		return (Work.Checkout(&OldFiles, &TheirFiles, CHECKOUT_SAFE, false) && pRepository->MoveHead(pTheirs)) ? MERGE_DONE : MERGE_ERROR;
	}
	if(!pRepository->MergeBase(&Head, pTheirs, &Base) || !pRepository->ReadCommitFiles(&Head, &OldFiles))
	{
		return MERGE_ERROR;
	}
	if(SameId(&Base, pTheirs))
	{
		Output::Print("Already up to date.\n");
		return MERGE_DONE;
	}
	if(SameId(&Base, &Head))
	{
		Output::Print("Updating %s..%s\n", FormatShortId(&Head, sOld), FormatShortId(pTheirs, sNew));
		if(!Work.Checkout(&OldFiles, &TheirFiles, CHECKOUT_SAFE, false) || !pRepository->Refs.Write("ORIG_HEAD", &Head) || !pRepository->MoveHead(pTheirs))
		{
			return MERGE_ERROR;
		}
		PrintChangeSummary(pRepository, &OldFiles, &TheirFiles);
		return MERGE_DONE;
	}
	if(bOnlyForward)
	{
		Fail("Both have commits that the other one does not have, so this needs a merge.");
		return MERGE_ERROR;
	}

	//A merge commits the index, so there can be nothing else in it.
	ByteBuffer Identity;
	if(!pRepository->GetIdentity(&Identity))
	{
		return MERGE_ERROR;
	}
	bool bSame = (Index.Count() == OldFiles.Count());
	for(uint uEntry = 0; bSame && uEntry < Index.Count(); uEntry++)
	{
		bSame = strcmp(Index[uEntry].sPath, OldFiles[uEntry].sPath) == 0 && SameFile(&Index[uEntry], &OldFiles[uEntry]);
	}
	if(!bSame)
	{
		Fail("There are changes that were added but not committed. Commit them first, or use \"git reset\".");
		return MERGE_ERROR;
	}

	FileList BaseFiles, Result;
	PodList<CONFLICT> Conflicts;
	bool bOk = pRepository->ReadCommitFiles(&Base, &BaseFiles) && MergeLists(pRepository, &BaseFiles, &OldFiles, &TheirFiles, sName, &Result, &Conflicts)
		&& CheckDirectories(&Result) && Work.Checkout(&OldFiles, &Result, CHECKOUT_SAFE, false) && pRepository->Refs.Write("ORIG_HEAD", &Head);
	if(bOk && (Conflicts.Count() || !bCommit))
	{
		for(uint uConflict = 0; uConflict < Conflicts.Count(); uConflict++)
		{
			Index.Remove(Conflicts[uConflict].sPath);
			for(uint uVersion = 0; uVersion < 3; uVersion++)
			{
				const FILEENTRY *pVersion = Conflicts[uConflict].pVersions[uVersion];
				if(pVersion)
				{
					Index.SetStage(Conflicts[uConflict].sPath, uVersion + 1, pVersion->uMode, &pVersion->Id);
				}
			}
		}
		bOk = Index.Write() && RememberMerge(pRepository, pTheirs, sMessage);
	}
	else if(bOk)
	{
		PodList<OBJECTID> Parents;
		Parents.Add(Head);
		Parents.Add(*pTheirs);
		bOk = pRepository->WriteTree(&Index, &Tree) && pRepository->WriteCommit(&Tree, &Parents, sMessage, NULL, &New) && pRepository->MoveHead(&New);
	}
	for(uint uConflict = 0; uConflict < Conflicts.Count(); uConflict++)
	{
		free(Conflicts[uConflict].sPath);
	}
	if(!bOk)
	{
		return MERGE_ERROR;
	}
	if(Conflicts.Count())
	{
		Output::Print("\nEdit the files with a conflict, look for \"<<<<<<<\". Then use \"git add\" for each, and \"git commit\".\n"
			"To go back to how it was: git merge --abort\n");
		return MERGE_CONFLICT;
	}
	if(!bCommit)
	{
		Output::Print("Merged, but not committed. Use \"git commit\" for that.\n");
		return MERGE_DONE;
	}
	PrintChangeSummary(pRepository, &OldFiles, &Result);
	return MERGE_DONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

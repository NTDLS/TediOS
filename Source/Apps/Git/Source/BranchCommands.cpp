////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_BRANCHCOMMANDS_CPP_
#define _GIT_BRANCHCOMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Commands for branches and tags: branch, checkout, switch, merge and tag.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Commands.h"
#include "Merge.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"main" as "refs/heads/main".
static bool BranchRef(const char *sBranch, char *sOut)
{
	if((uint)snprintf(sOut, REF_MAX_NAME, REF_HEADS "%s", sBranch) >= REF_MAX_NAME || !RefStore::IsValidName(sBranch) || !RefStore::IsValidName(sOut)
		|| strcmp(sBranch, "HEAD") == 0)
	{
		return Fail("This is not a valid name: %s", sBranch);
	}
	return true;
}

//"origin/main" becomes "origin" and "refs/heads/main", if it is one of our copies.
static bool SplitTracking(Repository *pRepository, const char *sTracking, char *sRemote, char *sMerge)
{
	RefList Refs;
	pRepository->Refs.List(REF_REMOTES, &Refs);
	for(uint uRef = 0; uRef < Refs.Count(); uRef++)
	{
		const char *sName = Refs[uRef].sName + sizeof(REF_REMOTES) - 1;
		const int iSlash = IndexOf(sName, '/');
		if(iSlash > 0 && strcmp(sName, sTracking) == 0)
		{
			memcpy(sRemote, sName, iSlash);
			sRemote[iSlash] = '\0';
			snprintf(sMerge, REF_MAX_NAME, REF_HEADS "%s", sName + iSlash + 1);
			return true;
		}
	}
	return false;
}

//"git pull" of the branch uses this from now on.
static bool SetUpstream(Repository *pRepository, const char *sBranch, const char *sTracking)
{
	char sRemote[REF_MAX_NAME], sMerge[REF_MAX_NAME], sName[REF_MAX_NAME + 32];
	if(!SplitTracking(pRepository, sTracking, sRemote, sMerge))
	{
		return Fail("There is no branch %s of a remote. \"git fetch\" gets them.", sTracking);
	}
	snprintf(sName, sizeof(sName), "branch.%s.remote", sBranch);
	if(!pRepository->Config.Set(sName, sRemote, false))
	{
		return false;
	}
	snprintf(sName, sizeof(sName), "branch.%s.merge", sBranch);
	if(!pRepository->Config.Set(sName, sMerge, false))
	{
		return false;
	}
	Output::Print("\"git pull\" of %s uses %s now.\n", sBranch, sTracking);
	return true;
}

static bool MakeBranch(Repository *pRepository, const char *sBranch, const char *sStart, bool bForce)
{
	char sName[REF_MAX_NAME], sCurrent[REF_MAX_NAME], sRemote[REF_MAX_NAME], sMerge[REF_MAX_NAME];
	OBJECTID Old, Start;
	if(!BranchRef(sBranch, sName))
	{
		return false;
	}
	if(pRepository->Refs.Read(sName, &Old))
	{
		if(!bForce)
		{
			return Fail("There is a branch %s already.", sBranch);
		}
		if(pRepository->CurrentBranch(sCurrent) && strcmp(sCurrent, sBranch) == 0)
		{
			return Fail("%s is checked out. \"git reset\" moves it.", sBranch);
		}
	}
	if(!pRepository->ResolveCommit(sStart, &Start) || !pRepository->Refs.Write(sName, &Start))
	{
		return false;
	}
	return !SplitTracking(pRepository, sStart, sRemote, sMerge) || SetUpstream(pRepository, sBranch, sStart);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ListBranches(Repository *pRepository, bool bOurs, bool bTheirs, bool bVerbose)
{
	RefList Refs;
	char sCurrent[REF_MAX_NAME], sSubject[128], sId[ID_TEXT_SIZE], sTarget[REF_MAX_NAME];
	OBJECTID Head;
	uint uWidth = 0;
	const bool bBranch = pRepository->CurrentBranch(sCurrent);
	pRepository->Refs.List("refs/", &Refs);
	for(uint uRef = 0; uRef < Refs.Count(); uRef++)
	{
		const uint uLength = strlen(Refs[uRef].sName);
		uWidth = (uLength > uWidth) ? uLength : uWidth;
	}
	uWidth = (uWidth > 60) ? 60 : uWidth;
	Output::StartPager();
	if(bOurs && !bBranch && pRepository->Head(&Head))
	{
		Output::Print("* (no branch, %s)\n", FormatShortId(&Head, sId));
	}
	for(uint uRef = 0; uRef < Refs.Count() && !Output::Stopped(); uRef++)
	{
		const char *sName = Refs[uRef].sName;
		const bool bLocal = strncmp(sName, REF_HEADS, sizeof(REF_HEADS) - 1) == 0;
		const bool bRemote = strncmp(sName, REF_REMOTES, sizeof(REF_REMOTES) - 1) == 0;
		if(!(bLocal && bOurs) && !(bRemote && bTheirs))
		{
			continue;
		}
		const char *sShort = sName + (bLocal ? sizeof(REF_HEADS) : sizeof(REF_REMOTES)) - 1;
		const bool bCurrent = bLocal && bBranch && strcmp(sShort, sCurrent) == 0;
		Output::Print(bCurrent ? "* " : "  ");
		Output::SetColor(bCurrent ? LIGHTGREEN : bRemote ? PINK : BLACK);
		Output::PrintText(sShort);
		Output::SetColor(BLACK);
		if(bRemote && pRepository->Refs.ReadSymbolic(sName, sTarget))
		{
			Output::Print(" -> ");
			Output::PrintText(strncmp(sTarget, REF_REMOTES, sizeof(REF_REMOTES) - 1) == 0 ? sTarget + sizeof(REF_REMOTES) - 1 : sTarget);
		}
		else if(bVerbose)
		{
			Commit Last;
			if(!Last.Load(&pRepository->Objects, &Refs[uRef].Id))
			{
				return false;
			}
			Last.GetSubject(sSubject, sizeof(sSubject));
			for(uint uSpace = strlen(sShort) + 8; uSpace < uWidth; uSpace++)
			{
				Output::Print(" ");
			}
			Output::Print("  %s ", FormatShortId(&Refs[uRef].Id, sId));
			Output::PrintText(sSubject);
		}
		Output::Print("\n");
	}
	return true;
}

static bool DeleteBranch(Repository *pRepository, const char *sBranch, bool bForce, bool bRemote)
{
	char sName[REF_MAX_NAME], sCurrent[REF_MAX_NAME], sRemote[REF_MAX_NAME], sMerge[REF_MAX_NAME], sTracking[REF_MAX_NAME], sId[ID_TEXT_SIZE];
	OBJECTID Id, Other;
	if(bRemote)
	{
		snprintf(sName, sizeof(sName), REF_REMOTES "%s", sBranch);
	}
	else if(!BranchRef(sBranch, sName))
	{
		return false;
	}
	if(!pRepository->Refs.Read(sName, &Id))
	{
		return Fail("There is no branch %s.", sBranch);
	}
	if(!bRemote)
	{
		if(pRepository->CurrentBranch(sCurrent) && strcmp(sCurrent, sBranch) == 0)
		{
			return Fail("%s is checked out. Switch to another branch first.", sBranch);
		}
		//Its commits should be somewhere else too, or they can not be found again.
		const bool bUpstream = FindUpstream(pRepository, sBranch, sRemote, sMerge, sTracking) && pRepository->Refs.Read(sTracking, &Other);
		if(!bForce && !(bUpstream && pRepository->IsAncestor(&Id, &Other)) && !(pRepository->Head(&Other) && pRepository->IsAncestor(&Id, &Other)))
		{
			return Fail("%s has commits that are not in the current branch. Use -D to delete it anyway.", sBranch);
		}
	}
	if(!pRepository->Refs.Delete(sName))
	{
		return false;
	}
	Output::Print("Deleted the branch %s, it was %s.\n", sBranch, FormatShortId(&Id, sId));
	if(!bRemote)
	{
		snprintf(sTracking, sizeof(sTracking), "branch.%s", sBranch);
		return pRepository->Config.RemoveSection(sTracking);
	}
	return true;
}

static bool RenameBranch(Repository *pRepository, const char *sOld, const char *sNew, bool bForce)
{
	char sOldName[REF_MAX_NAME], sNewName[REF_MAX_NAME], sCurrent[REF_MAX_NAME], sSetting[REF_MAX_NAME + 32];
	OBJECTID Id, Other;
	const bool bCurrent = pRepository->CurrentBranch(sCurrent) && strcmp(sCurrent, sOld) == 0;
	if(!BranchRef(sOld, sOldName) || !BranchRef(sNew, sNewName))
	{
		return false;
	}
	if(strcmp(sOld, sNew) == 0)
	{
		return true;
	}
	if(!pRepository->Refs.Read(sOldName, &Id))
	{
		//Before the first commit there is only the name in HEAD.
		return bCurrent ? pRepository->Refs.WriteSymbolic("HEAD", sNewName) : Fail("There is no branch %s.", sOld);
	}
	if(!bForce && strcmpi(sOld, sNew) != 0 && pRepository->Refs.Read(sNewName, &Other))
	{
		return Fail("There is a branch %s already.", sNew);
	}
	//Deleting first, as a disk does not know "Fix" and "fix" apart. If the writing fails, it gets its old name again.
	if(!pRepository->Refs.Delete(sOldName))
	{
		return false;
	}
	if(!pRepository->Refs.Write(sNewName, &Id))
	{
		char sReason[512];
		snprintf(sReason, sizeof(sReason), "%s", FailText());
		pRepository->Refs.Write(sOldName, &Id);
		return Fail("%s", sReason);
	}
	if(bCurrent && !pRepository->Refs.WriteSymbolic("HEAD", sNewName))
	{
		return false;
	}
	static const char *const sKeys[] = { "remote", "merge" };
	for(uint uKey = 0; uKey < 2; uKey++)
	{
		snprintf(sSetting, sizeof(sSetting), "branch.%s.%s", sOld, sKeys[uKey]);
		const char *sValue = pRepository->Config.Get(sSetting, NULL);
		if(sValue)
		{
			char *sCopy = CopyOf(sValue);
			snprintf(sSetting, sizeof(sSetting), "branch.%s.%s", sNew, sKeys[uKey]);
			const bool bOk = pRepository->Config.Set(sSetting, sCopy, false);
			free(sCopy);
			if(!bOk)
			{
				return false;
			}
		}
	}
	snprintf(sSetting, sizeof(sSetting), "branch.%s", sOld);
	return pRepository->Config.RemoveSection(sSetting);
}

int CommandBranch(Arguments *pArguments)
{
	Repository Here;
	char sCurrent[REF_MAX_NAME];
	const char *sUpstream = pArguments->Value("-u", "--set-upstream-to");
	const bool bAll = pArguments->Option("-a", "--all");
	const bool bRemote = pArguments->Option("-r", "--remotes");
	const bool bVerbose = pArguments->Option("-v", "--verbose") || pArguments->Option("-vv", NULL);
	const bool bForceDelete = pArguments->Option("-D", NULL);
	const bool bDelete = pArguments->Option("-d", "--delete") || bForceDelete;
	const bool bForceMove = pArguments->Option("-M", NULL);
	const bool bMove = pArguments->Option("-m", "--move") || bForceMove;
	const bool bForce = pArguments->Option("-f", "--force");
	const bool bShow = pArguments->Option(NULL, "--show-current");
	if(!pArguments->Check((bDelete || bMove) ? 1 : 0, bDelete ? 1000 : 2) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	const bool bBranch = Here.CurrentBranch(sCurrent);
	bool bOk = true;
	if(bShow)
	{
		Output::PrintText(sCurrent);
		Output::Print(bBranch ? "\n" : "");
	}
	else if(sUpstream)
	{
		const char *sBranch = pArguments->Count() ? (*pArguments)[0] : sCurrent;
		bOk = (sBranch[0] || Fail("No branch is checked out.")) && SetUpstream(&Here, sBranch, sUpstream);
	}
	else if(bDelete)
	{
		for(uint uBranch = 0; bOk && uBranch < pArguments->Count(); uBranch++)
		{
			bOk = DeleteBranch(&Here, (*pArguments)[uBranch], bForceDelete || bForce, bRemote);
		}
	}
	else if(bMove)
	{
		const bool bBoth = pArguments->Count() > 1;
		bOk = (bBoth || bBranch || Fail("No branch is checked out."))
			&& RenameBranch(&Here, bBoth ? (*pArguments)[0] : sCurrent, (*pArguments)[bBoth ? 1 : 0], bForceMove || bForce);
	}
	else if(pArguments->Count())
	{
		bOk = MakeBranch(&Here, (*pArguments)[0], pArguments->Count() > 1 ? (*pArguments)[1] : "HEAD", bForce);
	}
	else{
		bOk = ListBranches(&Here, !bRemote, bRemote || bAll, bVerbose);
	}
	return bOk ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Replaces the files with those of another commit. sBranch is the one to be on then, NULL for none.
static bool SwitchTo(Repository *pRepository, GitIndex *pIndex, const OBJECTID *pCommit, const char *sBranch, bool bForce)
{
	FileList Old, New;
	OBJECTID Head, Other;
	char sName[REF_MAX_NAME], sId[ID_TEXT_SIZE], sSubject[128];
	const bool bHead = pRepository->Head(&Head);
	if(!bForce && (pIndex->HasConflicts() || IsMerging(pRepository, &Other)))
	{
		return Fail("The last merge is not finished. Use \"git commit\" when it is, or \"git merge --abort\".");
	}
	WorkTree Work(pRepository, pIndex);
	if((bHead && !pRepository->ReadCommitFiles(&Head, &Old)) || !pRepository->ReadCommitFiles(pCommit, &New)
		|| ((bForce || !bHead || !SameId(&Head, pCommit)) && !Work.Checkout(&Old, &New, bForce ? CHECKOUT_FORCE : CHECKOUT_SAFE, false)))
	{
		return false;
	}
	if(sBranch)
	{
		if(!BranchRef(sBranch, sName) || !pRepository->Refs.WriteSymbolic("HEAD", sName))
		{
			return false;
		}
		Output::Print("Switched to the branch %s.\n", sBranch);
	}
	else{
		Commit Now;
		if(!pRepository->Refs.Write("HEAD", pCommit) || !Now.Load(&pRepository->Objects, pCommit))
		{
			return false;
		}
		Now.GetSubject(sSubject, sizeof(sSubject));
		Output::Print("No branch is checked out now, but the commit %s: ", FormatShortId(pCommit, sId));
		Output::PrintText(sSubject);
		Output::Print("\nTo keep commits that you make here, make a branch: git switch -c <name>\n");
	}
	return !bForce || ForgetMerge(pRepository);
}

//A branch that only a remote has: makes one here with the same name. False without a reason in *pFound if there is none.
static bool MakeFromRemote(Repository *pRepository, const char *sBranch, bool *pFound)
{
	RefList Refs;
	char sFound[REF_MAX_NAME];
	uint uCount = 0;
	pRepository->Refs.List(REF_REMOTES, &Refs);
	for(uint uRef = 0; uRef < Refs.Count(); uRef++)
	{
		const char *sName = Refs[uRef].sName + sizeof(REF_REMOTES) - 1;
		const int iSlash = IndexOf(sName, '/');
		if(iSlash > 0 && strcmp(sName + iSlash + 1, sBranch) == 0 && strcmp(sBranch, "HEAD") != 0)
		{
			strcpy(sFound, sName);
			uCount++;
		}
	}
	*pFound = (uCount != 0);
	if(uCount > 1)
	{
		return Fail("Several remotes have a branch %s. Say which one: git switch -c %s <remote>/%s", sBranch, sBranch, sBranch);
	}
	return uCount == 1 && MakeBranch(pRepository, sBranch, sFound, false);
}

//For both commands. sNew: make this branch first.
static bool SwitchBranch(Repository *pRepository, GitIndex *pIndex, const char *sNew, bool bReplace, const char *sTarget, bool bDetach, bool bForce)
{
	OBJECTID Id, Old;
	char sName[REF_MAX_NAME];
	if(sNew)
	{
		OBJECTID Head;
		if(!BranchRef(sNew, sName))
		{
			return false;
		}
		if(!sTarget && !pRepository->Head(&Head))
		{
			//Before the first commit a branch is only a name.
			return pRepository->Refs.WriteSymbolic("HEAD", sName);
		}
		//First the files: if that does not work, there should be no new branch.
		char sCurrent[REF_MAX_NAME];
		const bool bExists = pRepository->Refs.Read(sName, &Old);
		if(bExists && !bReplace)
		{
			return Fail("There is a branch %s already.", sNew);
		}
		if(!pRepository->ResolveCommit(sTarget ? sTarget : "HEAD", &Id))
		{
			return false;
		}
		if(bExists && pRepository->CurrentBranch(sCurrent) && strcmp(sCurrent, sNew) == 0)
		{
			return Fail("%s is checked out. \"git reset\" moves it.", sNew);
		}
		FileList OldFiles, NewFiles;
		if(pRepository->Head(&Head) && !SameId(&Head, &Id))
		{
			WorkTree Work(pRepository, pIndex);
			if(pIndex->HasConflicts() || IsMerging(pRepository, &Old))
			{
				return Fail("The last merge is not finished. Use \"git commit\" when it is, or \"git merge --abort\".");
			}
			if(!pRepository->ReadCommitFiles(&Head, &OldFiles) || !pRepository->ReadCommitFiles(&Id, &NewFiles)
				|| !Work.Checkout(&OldFiles, &NewFiles, bForce ? CHECKOUT_FORCE : CHECKOUT_SAFE, false))
			{
				return false;
			}
		}
		if(!MakeBranch(pRepository, sNew, sTarget ? sTarget : "HEAD", bReplace) || !pRepository->Refs.WriteSymbolic("HEAD", sName))
		{
			return false;
		}
		Output::Print("Switched to the new branch %s.\n", sNew);
		return true;
	}
	if(!bDetach && BranchRef(sTarget, sName))
	{
		bool bFound = false;
		if(!pRepository->Refs.Read(sName, &Id) && !pRepository->ResolveCommit(sTarget, &Old))
		{
			if(!MakeFromRemote(pRepository, sTarget, &bFound) || !pRepository->Refs.Read(sName, &Id))
			{
				return bFound ? false : Fail("There is no branch, tag or commit %s.", sTarget);
			}
		}
		if(pRepository->Refs.Read(sName, &Id))
		{
			return SwitchTo(pRepository, pIndex, &Id, sTarget, bForce);
		}
	}
	return pRepository->ResolveCommit(sTarget, &Id) && SwitchTo(pRepository, pIndex, &Id, NULL, bForce);
}

int CommandSwitch(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	const char *sReplace = pArguments->Value("-C", NULL);
	const char *sNew = pArguments->Value("-c", "--create");
	const bool bDetach = pArguments->Option("-d", "--detach");
	const bool bForce = pArguments->Option("-f", "--force") || pArguments->Option(NULL, "--discard-changes");
	sNew = sNew ? sNew : sReplace;
	if(!pArguments->Check(sNew ? 0 : 1, 1) || !OpenHere(&Here, &Index))
	{
		return COMMAND_FAILED;
	}
	return SwitchBranch(&Here, &Index, sNew, sReplace != NULL, pArguments->Count() ? (*pArguments)[0] : NULL, bDetach, bForce) ? COMMAND_OK : COMMAND_FAILED;
}

int CommandCheckout(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	FileList Source;
	OBJECTID Id;
	bool bFound;
	const char *sReplace = pArguments->Value("-B", NULL);
	const char *sNew = pArguments->Value("-b", NULL);
	const bool bDetach = pArguments->Option(NULL, "--detach");
	const bool bForce = pArguments->Option("-f", "--force");
	sNew = sNew ? sNew : sReplace;
	if(!pArguments->Check((sNew || pArguments->HasDashes()) ? 0 : 1, 1000) || !OpenHere(&Here, &Index))
	{
		return COMMAND_FAILED;
	}
	if(!pArguments->HasDashes() && pArguments->Count() < 2)
	{
		//One word: a branch or commit, or else a file.
		const char *sTarget = pArguments->Count() ? (*pArguments)[0] : NULL;
		if(sNew || Here.ResolveCommit(sTarget, &Id))
		{
			return SwitchBranch(&Here, &Index, sNew, sReplace != NULL, sTarget, bDetach, bForce) ? COMMAND_OK : COMMAND_FAILED;
		}
		if(MakeFromRemote(&Here, sTarget, &bFound))
		{
			return SwitchBranch(&Here, &Index, NULL, false, sTarget, false, bForce) ? COMMAND_OK : COMMAND_FAILED;
		}
		if(bFound)
		{
			return COMMAND_FAILED;
		}
		if(!AddPaths(&Here, pArguments, 0, &Filter) || !RestoreFiles(&Here, &Index, &Filter, NULL, false, true))
		{
			if(Filter.Unused())
			{
				Fail("There is no branch, commit or file %s.", sTarget);
			}
			return COMMAND_FAILED;
		}
		return COMMAND_OK;
	}
	//Files, of a commit if the first word is one.
	const bool bSource = pArguments->Count() && Here.ResolveCommit((*pArguments)[0], &Id);
	if(pArguments->HasDashes() && pArguments->Count() && !bSource)
	{
		return COMMAND_FAILED;
	}
	if((bSource && !Here.ReadCommitFiles(&Id, &Source)) || !AddPaths(&Here, pArguments, bSource ? 1 : 0, &Filter))
	{
		return COMMAND_FAILED;
	}
	if(!Filter.Count())
	{
		Fail("Say which files: git checkout -- <file>");
		return COMMAND_FAILED;
	}
	return RestoreFiles(&Here, &Index, &Filter, bSource ? &Source : NULL, bSource, true) ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool AbortMerge(Repository *pRepository)
{
	GitIndex Index;
	FileList Files;
	OBJECTID Head, Theirs;
	char sPath[APPLICATION_MAX_PATH];
	if(!IsMerging(pRepository, &Theirs))
	{
		return Fail("There is no merge to abort.");
	}
	if(!pRepository->GitPath("index", sPath) || !Index.Read(sPath) || !pRepository->Head(&Head) || !pRepository->ReadCommitFiles(&Head, &Files))
	{
		return false;
	}
	WorkTree Work(pRepository, &Index);
	return Work.Checkout(&Files, &Files, CHECKOUT_ABORT, false) && ForgetMerge(pRepository);
}

int CommandMerge(Arguments *pArguments)
{
	Repository Here;
	OBJECTID Theirs;
	char sText[REF_MAX_NAME + 32], sName[REF_MAX_NAME];
	const char *sMessage = pArguments->Value("-m", NULL);
	const bool bAbort = pArguments->Option(NULL, "--abort");
	const bool bOnlyForward = pArguments->Option(NULL, "--ff-only");
	const bool bNoCommit = pArguments->Option(NULL, "--no-commit");
	if(!pArguments->Check(bAbort ? 0 : 1, bAbort ? 0 : 1) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	if(Here.IsBare())
	{
		Fail("This repository has no files to work on.");
		return COMMAND_FAILED;
	}
	if(bAbort)
	{
		return AbortMerge(&Here) ? COMMAND_OK : COMMAND_FAILED;
	}
	if(!Here.ResolveCommit((*pArguments)[0], &Theirs))
	{
		return COMMAND_FAILED;
	}
	snprintf(sName, sizeof(sName), "%s", (*pArguments)[0]);
	snprintf(sText, sizeof(sText), "Merge branch '%s'", sName);
	const uint uResult = MergeCommit(&Here, &Theirs, sName, sMessage ? sMessage : sText, bOnlyForward, !bNoCommit);
	return (uResult == MERGE_DONE) ? COMMAND_OK : (uResult == MERGE_CONFLICT) ? COMMAND_NO : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandTag(Arguments *pArguments)
{
	Repository Here;
	char sName[REF_MAX_NAME], sId[ID_TEXT_SIZE];
	OBJECTID Id, Old;
	const char *sMessage = pArguments->Value("-m", "--message");
	const bool bDelete = pArguments->Option("-d", "--delete");
	const bool bForce = pArguments->Option("-f", "--force");
	const bool bText = pArguments->Option("-a", "--annotate");
	pArguments->Option("-l", "--list");
	if(!pArguments->Check(bDelete ? 1 : 0, bDelete ? 1000 : 2) || !OpenHere(&Here, NULL))
	{
		return COMMAND_FAILED;
	}
	if(!pArguments->Count())
	{
		RefList Tags;
		Here.Refs.List(REF_TAGS, &Tags);
		Output::StartPager();
		for(uint uTag = 0; uTag < Tags.Count() && !Output::Stopped(); uTag++)
		{
			Output::PrintText(Tags[uTag].sName + sizeof(REF_TAGS) - 1);
			Output::Print("\n");
		}
		return COMMAND_OK;
	}
	for(uint uTag = 0; bDelete && uTag < pArguments->Count(); uTag++)
	{
		snprintf(sName, sizeof(sName), REF_TAGS "%s", (*pArguments)[uTag]);
		if(!Here.Refs.Read(sName, &Old))
		{
			Fail("There is no tag %s.", (*pArguments)[uTag]);
			return COMMAND_FAILED;
		}
		if(!Here.Refs.Delete(sName))
		{
			return COMMAND_FAILED;
		}
		Output::Print("Deleted the tag %s, it was %s.\n", (*pArguments)[uTag], FormatShortId(&Old, sId));
	}
	if(bDelete)
	{
		return COMMAND_OK;
	}

	snprintf(sName, sizeof(sName), REF_TAGS "%s", (*pArguments)[0]);
	if(!RefStore::IsValidName((*pArguments)[0]) || !RefStore::IsValidName(sName))
	{
		Fail("This is not a valid name: %s", (*pArguments)[0]);
		return COMMAND_FAILED;
	}
	if(!bForce && Here.Refs.Read(sName, &Old))
	{
		Fail("There is a tag %s already. -f replaces it.", (*pArguments)[0]);
		return COMMAND_FAILED;
	}
	if(!Here.Resolve(pArguments->Count() > 1 ? (*pArguments)[1] : "HEAD", &Id))
	{
		return COMMAND_FAILED;
	}
	if(bText || sMessage)
	{
		if(!sMessage)
		{
			Fail("A tag with a text needs one: git tag -a %s -m \"text\"", (*pArguments)[0]);
			return COMMAND_FAILED;
		}
		ByteBuffer Text, Data;
		uint uType;
		if(!Here.Objects.Read(&Id, OBJECT_NONE, &Data, &uType))
		{
			return COMMAND_FAILED;
		}
		Text.AddFormat("object %s\ntype %s\ntag %s\ntagger ", FormatId(&Id, sId), TypeName(uType), (*pArguments)[0]);
		if(!Here.GetIdentity(&Text))
		{
			return COMMAND_FAILED;
		}
		Text.AddText("\n\n");
		Text.AddText(sMessage);
		Text.AddText("\n");
		if(!Here.Objects.Write(OBJECT_TAG, Text.Data(), Text.Size(), &Id))
		{
			return COMMAND_FAILED;
		}
	}
	return Here.Refs.Write(sName, &Id) ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

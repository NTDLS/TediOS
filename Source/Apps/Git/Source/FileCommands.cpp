////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_FILECOMMANDS_CPP_
#define _GIT_FILECOMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Commands for the files in the directory and in the index: status, add, rm, mv, restore, reset and ls-files.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Commands.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void PrintPath(uint uColor, const char *sBefore, const char *sPath)
{
	Output::SetColor(uColor);
	Output::Print("  %s", sBefore);
	Output::PrintText(sPath);
	Output::Print("\n");
	Output::SetColor(BLACK);
}

//Our branch and the one that "git pull" uses.
static bool PrintBranch(Repository *pRepository)
{
	char sBranch[REF_MAX_NAME], sRemote[REF_MAX_NAME], sMerge[REF_MAX_NAME], sTracking[REF_MAX_NAME], sId[ID_TEXT_SIZE];
	OBJECTID Head, Theirs;
	const bool bHead = pRepository->Head(&Head);
	if(!pRepository->CurrentBranch(sBranch))
	{
		Output::Print("No branch, the commit %s is checked out.\n", bHead ? FormatShortId(&Head, sId) : "(none)");
		return true;
	}
	Output::Print("On branch ");
	Output::PrintText(sBranch);
	Output::Print("\n");
	if(!bHead)
	{
		Output::Print("No commits yet.\n");
		return true;
	}
	if(!FindUpstream(pRepository, sBranch, sRemote, sMerge, sTracking) || !pRepository->Refs.Read(sTracking, &Theirs))
	{
		return true;
	}
	uint uOurs, uTheirs;
	if(!pRepository->CountDifference(&Head, &Theirs, &uOurs, &uTheirs))
	{
		return false;
	}
	const char *sName = sTracking + sizeof(REF_REMOTES) - 1;
	if(uOurs && uTheirs)
	{
		Output::Print("It has %u %s that %s does not have, and lacks %u of its own. (git pull)\n", uOurs, uOurs == 1 ? "commit" : "commits", sName, uTheirs);
	}
	else if(uOurs)
	{
		Output::Print("It is ahead of %s by %u %s. (git push)\n", sName, uOurs, uOurs == 1 ? "commit" : "commits");
	}
	else if(uTheirs)
	{
		Output::Print("It is behind %s by %u %s. (git pull)\n", sName, uTheirs, uTheirs == 1 ? "commit" : "commits");
	}
	else{
		Output::Print("It is the same as %s.\n", sName);
	}
	return true;
}

//One line for each file, like "git status --short": the first letter is the index, the second one the file.
static void PrintShort(const FileList *pHead, const GitIndex *pIndex, const WorkTree *pWork)
{
	uint uHead = 0;
	uint uEntry = 0;
	while(!Output::Stopped() && (uHead < pHead->Count() || uEntry < pIndex->Count()))
	{
		const int iOrder = (uHead >= pHead->Count()) ? 1 : (uEntry >= pIndex->Count()) ? -1 : ComparePaths((*pHead)[uHead].sPath, (*pIndex)[uEntry].sPath);
		const char *sPath = (iOrder < 0) ? (*pHead)[uHead].sPath : (*pIndex)[uEntry].sPath;
		char cIndex = ' ';
		char cFile = ' ';
		if(iOrder < 0)
		{
			cIndex = 'D';
		}
		else if((*pIndex)[uEntry].uStage)
		{
			cIndex = 'U';
			cFile = 'U';
			while(uEntry + 1 < pIndex->Count() && strcmp((*pIndex)[uEntry + 1].sPath, sPath) == 0)
			{
				uEntry++;
			}
		}
		else{
			const FILEENTRY *pEntry = &(*pIndex)[uEntry];
			cIndex = (iOrder > 0) ? 'A' : (!SameId(&(*pHead)[uHead].Id, &pEntry->Id) || (*pHead)[uHead].uMode != pEntry->uMode) ? 'M' : ' ';
			cFile = (pWork->State(uEntry) == FILE_CHANGED) ? 'M' : (pWork->State(uEntry) == FILE_MISSING) ? 'D' : ' ';
		}
		if(cIndex != ' ' || cFile != ' ')
		{
			Output::SetColor(cIndex == 'U' ? PINK : LIGHTGREEN);
			Output::Print("%c", cIndex);
			Output::SetColor(PINK);
			Output::Print("%c ", cFile);
			Output::SetColor(BLACK);
			Output::PrintText(sPath);
			Output::Print("\n");
		}
		uHead += (iOrder <= 0) ? 1 : 0;
		uEntry += (iOrder >= 0) ? 1 : 0;
	}
	for(uint uFile = 0; uFile < pWork->Untracked()->Count() && !Output::Stopped(); uFile++)
	{
		Output::SetColor(PINK);
		Output::Print("?? ");
		Output::SetColor(BLACK);
		Output::PrintText((*pWork->Untracked())[uFile]);
		Output::Print("\n");
	}
}

int CommandStatus(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	FileList Head;
	OBJECTID Id;
	const bool bShort = pArguments->Option("-s", "--short") || pArguments->Option(NULL, "--porcelain");
	const bool bAllFiles = pArguments->Option(NULL, "-uall");
	if(!pArguments->Check(0, 0) || !OpenHere(&Here, &Index) || (Here.Head(&Id) && !Here.ReadCommitFiles(&Id, &Head)))
	{
		return COMMAND_FAILED;
	}
	WorkTree Work(&Here, &Index);
	if(!Work.Scan(bAllFiles))
	{
		return COMMAND_FAILED;
	}
	Index.WriteIfChanged();		//Only saves time for the next command, so it does not matter if the disk is read-only.
	Output::StartPager();
	if(bShort)
	{
		PrintShort(&Head, &Index, &Work);
		return COMMAND_OK;
	}
	if(!PrintBranch(&Here))
	{
		return COMMAND_FAILED;
	}
	const bool bConflicts = Index.HasConflicts();
	if(IsMerging(&Here, &Id))
	{
		Output::Print(bConflicts ? "A merge has conflicts. Edit the files, then use \"git add\" for them and \"git commit\".\nTo go back: git merge --abort\n"
			: "A merge is ready. \"git commit\" finishes it.\n");
	}
	if(bConflicts)
	{
		Output::Print("\nFiles with a conflict:\n");
		for(uint uEntry = 0; uEntry < Index.Count(); uEntry++)
		{
			if(Index[uEntry].uStage && (!uEntry || strcmp(Index[uEntry].sPath, Index[uEntry - 1].sPath) != 0))
			{
				PrintPath(PINK, "both changed: ", Index[uEntry].sPath);
			}
		}
	}

	//HEAD and the index side by side: what the next commit will have.
	uint uStaged = 0;
	uint uHead = 0;
	uint uEntry = 0;
	while(uHead < Head.Count() || uEntry < Index.Count())
	{
		if(uEntry < Index.Count() && Index[uEntry].uStage)
		{
			uHead += (uHead < Head.Count() && strcmp(Head[uHead].sPath, Index[uEntry].sPath) == 0) ? 1 : 0;
			uEntry++;
			continue;
		}
		const int iOrder = (uHead >= Head.Count()) ? 1 : (uEntry >= Index.Count()) ? -1 : ComparePaths(Head[uHead].sPath, Index[uEntry].sPath);
		const char *sWhat = (iOrder < 0) ? "deleted:  " : (iOrder > 0) ? "new file: "
			: (!SameId(&Head[uHead].Id, &Index[uEntry].Id) || Head[uHead].uMode != Index[uEntry].uMode) ? "changed:  " : NULL;
		if(sWhat)
		{
			if(!uStaged++)
			{
				Output::Print("\nFor the next commit: (git restore --staged <file> takes one out)\n");
			}
			PrintPath(LIGHTGREEN, sWhat, (iOrder < 0) ? Head[uHead].sPath : Index[uEntry].sPath);
		}
		uHead += (iOrder <= 0) ? 1 : 0;
		uEntry += (iOrder >= 0) ? 1 : 0;
	}

	uint uChanged = 0;
	for(uEntry = 0; uEntry < Index.Count(); uEntry++)
	{
		if(Work.State(uEntry) != FILE_SAME && !Index[uEntry].uStage)
		{
			if(!uChanged++)
			{
				Output::Print("\nChanged, but not added: (git add <file>, or git restore <file> to undo it)\n");
			}
			PrintPath(PINK, Work.State(uEntry) == FILE_MISSING ? "deleted:  " : "changed:  ", Index[uEntry].sPath);
		}
	}
	const TextList *pNew = Work.Untracked();
	if(pNew->Count())
	{
		Output::Print("\nNew files that Git does not know: (git add <file>)\n");
		for(uint uFile = 0; uFile < pNew->Count(); uFile++)
		{
			PrintPath(PINK, "", (*pNew)[uFile]);
		}
	}
	if(!uStaged && !uChanged && !bConflicts)
	{
		Output::Print(pNew->Count() ? "\nNothing else has changed.\n" : "Nothing to commit, all files are as in the last commit.\n");
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool AddChanges(Repository *pRepository, GitIndex *pIndex, PathFilter *pFilter, bool bNew)
{
	WorkTree Work(pRepository, pIndex);
	TextList Changed, Missing;
	char sPath[APPLICATION_MAX_PATH];
	OBJECTID Id;
	if(!Work.Scan(true))
	{
		return false;
	}
	for(uint uEntry = 0; uEntry < pIndex->Count(); uEntry++)
	{
		const char *sEntry = (*pIndex)[uEntry].sPath;
		if((uEntry && strcmp((*pIndex)[uEntry - 1].sPath, sEntry) == 0) || (pFilter && !pFilter->Fits(sEntry)))
		{
			continue;
		}
		if(Work.State(uEntry) != FILE_SAME)
		{
			(Work.State(uEntry) == FILE_MISSING ? &Missing : &Changed)->Add(sEntry);
		}
	}
	const uint uKnown = Changed.Count();
	for(uint uFile = 0; bNew && uFile < Work.Untracked()->Count(); uFile++)
	{
		const char *sNew = (*Work.Untracked())[uFile];
		if(!pFilter || pFilter->Fits(sNew))
		{
			Changed.Add(sNew);
		}
	}
	if(pFilter && pFilter->Unused())
	{
		return Fail("There is no such file, or it is ignored: %s", pFilter->Unused());
	}
	for(uint uFile = 0; uFile < Missing.Count(); uFile++)
	{
		pIndex->Remove(Missing[uFile]);
	}
	Progress Shown;
	Shown.Start("Adding files");
	for(uint uFile = 0; uFile < Changed.Count(); uFile++)
	{
		SYSFILEINFO Info;
		uint uMode = MODE_FILE;
		const int iEntry = pIndex->Find(Changed[uFile]);
		if(uFile < uKnown && iEntry >= 0)
		{
			uMode = (*pIndex)[iEntry].uMode;
		}
		if(Cancelled() || !JoinPath(sPath, pRepository->Root(), Changed[uFile]))
		{
			return false;
		}
		//The time first: when the file changes while it is read, the next command sees another time.
		const bool bInfo = FileSystem::GetFileInfo(sPath, &Info);
		if(!pRepository->Objects.WriteFile(sPath, &Id))
		{
			return false;
		}
		FILEENTRY *pEntry = pIndex->Set(Changed[uFile], uMode, &Id);
		pEntry->uSize = bInfo ? (uint)Info.uSize : 0;
		pEntry->uTime = bInfo ? FileTimeNumber(&Info.Modified) : 0;
		Shown.Update(uFile + 1, Changed.Count());
	}
	return true;
}

int CommandAdd(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	const bool bAll = pArguments->Option("-A", "--all");
	const bool bUpdate = pArguments->Option("-u", "--update");
	const bool bForce = pArguments->Option("-f", "--force");
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, &Index) || !AddPaths(&Here, pArguments, 0, &Filter))
	{
		return COMMAND_FAILED;
	}
	if(!Filter.Count() && !bAll && !bUpdate)
	{
		Fail("Say which files: git add <file>, or \"git add .\" for all in this directory.");
		return COMMAND_FAILED;
	}
	//Files that are ignored: only those that are named, not whole directories.
	for(uint uPath = 0; bForce && uPath < Filter.Count(); uPath++)
	{
		char sPath[APPLICATION_MAX_PATH];
		OBJECTID Id;
		if(!JoinPath(sPath, Here.Root(), Filter[uPath]))
		{
			return COMMAND_FAILED;
		}
		if(FileExists(sPath) && !DirectoryExists(sPath) && Index.Find(Filter[uPath]) < 0)
		{
			if(!Here.Objects.WriteFile(sPath, &Id))
			{
				return COMMAND_FAILED;
			}
			Index.Set(Filter[uPath], MODE_FILE, &Id);
		}
	}
	return (AddChanges(&Here, &Index, &Filter, !bUpdate) && Index.WriteIfChanged()) ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandRemove(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	FileList Head;
	TextList Remove;
	OBJECTID Id;
	const bool bOnlyIndex = pArguments->Option(NULL, "--cached");
	const bool bForce = pArguments->Option("-f", "--force");
	const bool bDirectories = pArguments->Option("-r", NULL);
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, &Index) || !AddPaths(&Here, pArguments, 0, &Filter)
		|| (Here.Head(&Id) && !Here.ReadCommitFiles(&Id, &Head)))
	{
		return COMMAND_FAILED;
	}
	if(!Filter.Count())
	{
		Fail("Say which files: git rm <file>");
		return COMMAND_FAILED;
	}
	WorkTree Work(&Here, &Index);
	if(!Work.Scan(true))
	{
		return COMMAND_FAILED;
	}
	for(uint uEntry = 0; uEntry < Index.Count(); uEntry++)
	{
		const FILEENTRY *pEntry = &Index[uEntry];
		if(!Filter.Fits(pEntry->sPath) || Remove.Has(pEntry->sPath))
		{
			continue;
		}
		const int iHead = Head.Find(pEntry->sPath);
		const bool bChanged = Work.State(uEntry) == FILE_CHANGED || iHead < 0 || !SameId(&Head[iHead].Id, &pEntry->Id);
		if(bChanged && !bForce && !bOnlyIndex && !pEntry->uStage)
		{
			Fail("%s has changes that are not in a commit. Use -f to delete it, or --cached to only take it out of the index.", pEntry->sPath);
			return COMMAND_FAILED;
		}
		Remove.Add(pEntry->sPath);
	}
	if(Filter.Unused())
	{
		Fail("Git does not know this file: %s", Filter.Unused());
		return COMMAND_FAILED;
	}
	for(uint uPath = 0; !bDirectories && uPath < Filter.Count(); uPath++)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!Filter[uPath][0] || (JoinPath(sPath, Here.Root(), Filter[uPath]) && DirectoryExists(sPath)))
		{
			Fail("%s is a directory. Use -r to remove all in it.", Filter[uPath][0] ? Filter[uPath] : Here.Root());
			return COMMAND_FAILED;
		}
	}
	bool bOk = true;
	for(uint uFile = 0; bOk && uFile < Remove.Count(); uFile++)
	{
		const int iEntry = Index.Find(Remove[uFile]);
		const bool bKeep = bOnlyIndex || Index[iEntry].bSkip || IsModule(Index[iEntry].uMode);
		bOk = bKeep || Work.DeleteFile(Remove[uFile]);
		if(bOk)
		{
			Index.Remove(Remove[uFile]);
			Output::Print("Removed ");
			Output::PrintText(Remove[uFile]);
			Output::Print("\n");
		}
	}
	return (Index.WriteIfChanged() && bOk) ? COMMAND_OK : COMMAND_FAILED;
}

int CommandMove(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	char sFrom[APPLICATION_MAX_PATH], sTo[APPLICATION_MAX_PATH], sFromFull[APPLICATION_MAX_PATH], sToFull[APPLICATION_MAX_PATH];
	if(!pArguments->Check(2, 2) || !OpenHere(&Here, &Index) || !PathInRepository(&Here, (*pArguments)[0], sFrom)
		|| !PathInRepository(&Here, (*pArguments)[1], sTo) || !JoinPath(sFromFull, Here.Root(), sFrom) || !JoinPath(sToFull, Here.Root(), sTo))
	{
		return COMMAND_FAILED;
	}
	//Into a directory that exists, with the same name.
	if(DirectoryExists(sToFull) && strcmpi(sFromFull, sToFull) != 0)
	{
		char sInside[APPLICATION_MAX_PATH];
		const char *sName = sFrom + LastIndexOf(sFrom, '/') + 1;
		if((uint)snprintf(sInside, sizeof(sInside), "%s%s%s", sTo, sTo[0] ? "/" : "", sName) >= sizeof(sInside))
		{
			Fail("The path is too long.");
			return COMMAND_FAILED;
		}
		strcpy(sTo, sInside);
		if(!JoinPath(sToFull, Here.Root(), sTo))
		{
			return COMMAND_FAILED;
		}
	}
	FileList Moved;
	const uint uFrom = strlen(sFrom);
	for(uint uEntry = 0; uEntry < Index.Count(); uEntry++)
	{
		const char *sPath = Index[uEntry].sPath;
		if(uFrom && strncmp(sPath, sFrom, uFrom) == 0 && (!sPath[uFrom] || sPath[uFrom] == '/'))
		{
			if(Index[uEntry].uStage)
			{
				Fail("%s has a conflict.", sPath);
				return COMMAND_FAILED;
			}
			Moved.Append(&Index[uEntry]);
		}
	}
	if(!Moved.Count())
	{
		Fail("Git does not know this file: %s", (*pArguments)[0]);
		return COMMAND_FAILED;
	}
	if(FileExists(sToFull) && strcmpi(sFromFull, sToFull) != 0)
	{
		Fail("%s exists already.", sTo);
		return COMMAND_FAILED;
	}
	if(!MakeDirectoriesFor(sToFull) || (!FileSystem::Rename(sFromFull, sToFull) && !FailFile("Could not rename", sFromFull)))
	{
		return COMMAND_FAILED;
	}
	for(uint uEntry = 0; uEntry < Moved.Count(); uEntry++)
	{
		ByteBuffer Path;
		Path.AddText(sTo);
		Path.AddText(Moved[uEntry].sPath + uFrom);
		Index.Remove(Moved[uEntry].sPath);
		FILEENTRY *pNew = Index.Set(Path.Text(), Moved[uEntry].uMode, &Moved[uEntry].Id);
		pNew->uSize = Moved[uEntry].uSize;
		pNew->uTime = Moved[uEntry].uTime;
		pNew->bSkip = Moved[uEntry].bSkip;
	}
	return Index.Write() ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RestoreFiles(Repository *pRepository, GitIndex *pIndex, PathFilter *pFilter, const FileList *pSource, bool bIndex, bool bFiles)
{
	WorkTree Work(pRepository, pIndex);
	TextList Paths;
	for(uint uEntry = 0; uEntry < pIndex->Count(); uEntry++)
	{
		if(pFilter->Fits((*pIndex)[uEntry].sPath) && (!uEntry || strcmp((*pIndex)[uEntry - 1].sPath, (*pIndex)[uEntry].sPath) != 0))
		{
			Paths.Add((*pIndex)[uEntry].sPath);
		}
	}
	for(uint uEntry = 0; pSource && uEntry < pSource->Count(); uEntry++)
	{
		if(pIndex->Find((*pSource)[uEntry].sPath) < 0 && pFilter->Fits((*pSource)[uEntry].sPath))
		{
			Paths.Add((*pSource)[uEntry].sPath);
		}
	}
	if(pFilter->Unused())
	{
		return Fail("Git does not know this file: %s", pFilter->Unused());
	}
	if(bFiles && !pSource)
	{
		for(uint uEntry = 0; uEntry < pIndex->Count(); uEntry++)
		{
			if((*pIndex)[uEntry].uStage && pFilter->Fits((*pIndex)[uEntry].sPath))
			{
				return Fail("%s has a conflict. Edit it and use \"git add\", or go back with \"git merge --abort\".", (*pIndex)[uEntry].sPath);
			}
		}
	}
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		if(Cancelled())
		{
			return false;
		}
		if(pSource)
		{
			const int iSource = pSource->Find(Paths[uPath]);
			if(iSource < 0)
			{
				//It is not in the source: then it should not be here either. Only a file that is in the index can be found again.
				if(bFiles && !Work.DeleteFile(Paths[uPath]))
				{
					return false;
				}
				if(bIndex)
				{
					pIndex->Remove(Paths[uPath]);
				}
				continue;
			}
			const FILEENTRY *pFrom = &(*pSource)[iSource];
			if(bIndex)
			{
				const int iOld = pIndex->Find(Paths[uPath]);
				const bool bSkip = iOld >= 0 && (*pIndex)[iOld].bSkip;
				if(iOld < 0 || (*pIndex)[iOld].uStage || !SameId(&(*pIndex)[iOld].Id, &pFrom->Id) || (*pIndex)[iOld].uMode != pFrom->uMode)
				{
					pIndex->Set(Paths[uPath], pFrom->uMode, &pFrom->Id)->bSkip = bSkip;
				}
			}
			else{
				if(!Work.WriteFile(pFrom))
				{
					return false;
				}
				continue;
			}
		}
		const int iEntry = pIndex->Find(Paths[uPath]);
		if(bFiles && iEntry >= 0 && !Work.WriteEntry((uint)iEntry))
		{
			return false;
		}
	}
	return pIndex->WriteIfChanged();
}

int CommandRestore(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	FileList Source;
	OBJECTID Id;
	const char *sSource = pArguments->Value("-s", "--source");
	const bool bIndex = pArguments->Option("-S", "--staged");
	const bool bFiles = pArguments->Option("-W", "--worktree") || !bIndex;
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, &Index) || !AddPaths(&Here, pArguments, 0, &Filter))
	{
		return COMMAND_FAILED;
	}
	if(!Filter.Count())
	{
		Fail("Say which files: git restore <file>, or \"git restore .\" for all in this directory.");
		return COMMAND_FAILED;
	}
	const bool bSource = sSource || bIndex;
	if(bSource && (sSource || Here.Head(&Id)) && ((sSource && !Here.Resolve(sSource, &Id)) || !Here.ReadCommitFiles(&Id, &Source)))
	{
		return COMMAND_FAILED;
	}
	return RestoreFiles(&Here, &Index, &Filter, bSource ? &Source : NULL, bIndex, bFiles) ? COMMAND_OK : COMMAND_FAILED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandReset(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	FileList Old, New;
	OBJECTID Head, Id;
	char sId[ID_TEXT_SIZE], sPath[APPLICATION_MAX_PATH];
	const bool bHard = pArguments->Option(NULL, "--hard");
	const bool bSoft = pArguments->Option(NULL, "--soft");
	pArguments->Option(NULL, "--mixed");
	if(!pArguments->Check(0, 1000) || !Here.Find())
	{
		return COMMAND_FAILED;
	}
	//A damaged index can be made again this way.
	if(Here.IsBare() || !Here.GitPath("index", sPath))
	{
		Fail("This repository has no files to work on.");
		return COMMAND_FAILED;
	}
	if(!Index.Read(sPath))
	{
		Index.Clear();
	}
	const bool bHead = Here.Head(&Head);
	uint uFirst = 0;
	if(bHead)
	{
		Id = Head;
	}
	if(pArguments->Count() && Here.ResolveCommit((*pArguments)[0], &Id))
	{
		uFirst = 1;
	}
	else if(pArguments->Count() && !(PathInRepository(&Here, (*pArguments)[0], sPath) && Index.LowerBound(sPath) < Index.Count()
		&& strnicmp(Index[Index.LowerBound(sPath)].sPath, sPath, strlen(sPath)) == 0))
	{
		Fail("There is no commit and no file %s.", (*pArguments)[0]);
		return COMMAND_FAILED;
	}
	if(!AddPaths(&Here, pArguments, uFirst, &Filter) || ((bHead || uFirst) && !Here.ReadCommitFiles(&Id, &New)))
	{
		return COMMAND_FAILED;
	}
	if(Filter.Count())
	{
		if(bHard || bSoft)
		{
			Fail("--hard and --soft are for all files. For single ones there is \"git restore\".");
			return COMMAND_FAILED;
		}
		return RestoreFiles(&Here, &Index, &Filter, &New, true, false) ? COMMAND_OK : COMMAND_FAILED;
	}
	if(bHead && !Here.Refs.Write("ORIG_HEAD", &Head))
	{
		return COMMAND_FAILED;
	}
	if(bSoft && Index.HasConflicts())
	{
		Fail("There are files with a conflict.");
		return COMMAND_FAILED;
	}
	WorkTree Work(&Here, &Index);
	if(bHard)
	{
		if((bHead && !Here.ReadCommitFiles(&Head, &Old)) || !Work.Checkout(&Old, &New, CHECKOUT_FORCE, false))
		{
			return COMMAND_FAILED;
		}
	}
	else if(!bSoft)
	{
		//Only the index. A name that the disk can not have stays marked.
		for(uint uEntry = 0; uEntry < New.Count(); uEntry++)
		{
			const int iOld = Index.Find(New[uEntry].sPath);
			New[uEntry].bSkip = !Work.CanHave(New[uEntry].sPath);
			if(iOld >= 0)
			{
				New[uEntry].bSkip = Index[iOld].bSkip;
				if(SameId(&New[uEntry].Id, &Index[iOld].Id))
				{
					New[uEntry].uTime = Index[iOld].uTime;
					New[uEntry].uSize = Index[iOld].uSize;
				}
			}
		}
		Index.Swap(&New);
		if(!Index.Write())
		{
			return COMMAND_FAILED;
		}
	}
	if((uFirst && !Here.MoveHead(&Id)) || !ForgetMerge(&Here))
	{
		return COMMAND_FAILED;
	}
	if(bHead || uFirst)
	{
		Commit Now;
		char sSubject[128];
		if(!Now.Load(&Here.Objects, &Id))
		{
			return COMMAND_FAILED;
		}
		Now.GetSubject(sSubject, sizeof(sSubject));
		Output::Print("HEAD is %s now: ", FormatShortId(&Id, sId));
		Output::PrintText(sSubject);
		Output::Print("\n");
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CommandLsFiles(Arguments *pArguments)
{
	Repository Here;
	GitIndex Index;
	PathFilter Filter;
	char sId[ID_TEXT_SIZE], sMode[8];
	const bool bStage = pArguments->Option("-s", "--stage");
	if(!pArguments->Check(0, 1000) || !OpenHere(&Here, &Index) || !AddPaths(&Here, pArguments, 0, &Filter))
	{
		return COMMAND_FAILED;
	}
	Output::StartPager();
	for(uint uEntry = 0; uEntry < Index.Count() && !Output::Stopped(); uEntry++)
	{
		if(!Filter.Fits(Index[uEntry].sPath))
		{
			continue;
		}
		if(bStage)
		{
			Output::Print("%s %s %u\t", FormatMode(Index[uEntry].uMode, sMode), FormatId(&Index[uEntry].Id, sId), (uint)Index[uEntry].uStage);
		}
		Output::PrintText(Index[uEntry].sPath);
		Output::Print("\n");
	}
	return COMMAND_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

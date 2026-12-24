////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_WORKTREE_CPP_
#define _GIT_WORKTREE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The classes of WorkTree.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "WorkTree.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILES_PER_CALL	32
#define MAX_LISTED		20		//Files in an error.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PathInRepository(Repository *pRepository, const char *sText, char *sOut)
{
	char sPath[APPLICATION_MAX_PATH], sCopy[APPLICATION_MAX_PATH];
	const char *sRoot = pRepository->Root();
	uint uRoot = strlen(sRoot);
	snprintf(sCopy, sizeof(sCopy), "%s", sText);
	for(char *sChar = sCopy; *sChar; sChar++)
	{
		*sChar = (*sChar == '/') ? '\\' : *sChar;
	}
	if(!FullPath(sCopy, sPath))
	{
		return Fail("The path is too long: %s", sText);
	}
	uRoot -= (uRoot && sRoot[uRoot - 1] == '\\') ? 1 : 0;
	if(strnicmp(sPath, sRoot, uRoot) != 0 || (sPath[uRoot] && sPath[uRoot] != '\\'))
	{
		return Fail("%s is not in the repository %s.", sText, sRoot);
	}
	strcpy(sOut, sPath[uRoot] ? sPath + uRoot + 1 : "");
	uint uLength = strlen(sOut);
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		sOut[uChar] = (sOut[uChar] == '\\') ? '/' : sOut[uChar];
	}
	while(uLength && sOut[uLength - 1] == '/')
	{
		sOut[--uLength] = '\0';
	}
	return true;
}

bool PathFilter::Add(Repository *pRepository, const char *sText)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!PathInRepository(pRepository, sText, sPath))
	{
		return false;
	}
	this->Paths.Add(sPath);
	this->Used.Add((byte)(sPath[0] ? 0 : 1));	//"." is always right, also in an empty repository.
	return true;
}

bool PathFilter::Fits(const char *sPath)
{
	bool bFits = !this->Paths.Count();
	for(uint uIndex = 0; uIndex < this->Paths.Count(); uIndex++)
	{
		const char *sWanted = this->Paths[uIndex];
		const uint uLength = strlen(sWanted);
		if(!uLength || (strnicmp(sPath, sWanted, uLength) == 0 && (!sPath[uLength] || sPath[uLength] == '/'))
			|| (HasWildcard(sWanted) && MatchPattern(sWanted, sPath, false)))
		{
			this->Used[uIndex] = 1;
			bFits = true;
		}
	}
	return bFits;
}

const char *PathFilter::Unused(void) const
{
	for(uint uIndex = 0; uIndex < this->Paths.Count(); uIndex++)
	{
		if(!this->Used[uIndex])
		{
			return this->Paths[uIndex];
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WorkTree::WorkTree(Repository *pOwner, GitIndex *pFiles)
{
	this->pRepository = pOwner;
	this->pIndex = pFiles;
}

WorkTree::~WorkTree(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const FileList *gpSorting;	//For CompareNoCase().

static int CompareNoCase(const uint *pFirst, const uint *pSecond)
{
	const int iOrder = strcmpi((*gpSorting)[*pFirst].sPath, (*gpSorting)[*pSecond].sPath);
	return iOrder ? iOrder : (int)*pFirst - (int)*pSecond;
}

void WorkTree::SortNoCase(void)
{
	if(this->NoCase.Count() == this->pIndex->Count())
	{
		return;
	}
	this->NoCase.Cut(0);
	for(uint uEntry = 0; uEntry < this->pIndex->Count(); uEntry++)
	{
		this->NoCase.Add(uEntry);
	}
	gpSorting = this->pIndex;
	this->NoCase.Sort(CompareNoCase);
}

int WorkTree::FindNoCase(const char *sPath)
{
	const int iExact = this->pIndex->Find(sPath);
	if(iExact >= 0)
	{
		return iExact;
	}
	this->SortNoCase();
	uint uLow = 0;
	uint uHigh = this->NoCase.Count();
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(strcmpi((*this->pIndex)[this->NoCase[uMiddle]].sPath, sPath) < 0)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return (uLow < this->NoCase.Count() && strcmpi((*this->pIndex)[this->NoCase[uLow]].sPath, sPath) == 0) ? (int)this->NoCase[uLow] : -1;
}

//Does the index have something in this directory? sPath ends with "/".
bool WorkTree::HasDirectory(const char *sPath)
{
	const uint uLength = strlen(sPath);
	const uint uExact = this->pIndex->LowerBound(sPath);
	if(uExact < this->pIndex->Count() && strncmp((*this->pIndex)[uExact].sPath, sPath, uLength) == 0)
	{
		return true;
	}
	this->SortNoCase();
	uint uLow = 0;
	uint uHigh = this->NoCase.Count();
	while(uLow < uHigh)
	{
		const uint uMiddle = uLow + (uHigh - uLow) / 2;
		if(strcmpi((*this->pIndex)[this->NoCase[uMiddle]].sPath, sPath) < 0)
		{
			uLow = uMiddle + 1;
		}
		else{
			uHigh = uMiddle;
		}
	}
	return uLow < this->NoCase.Count() && strnicmp((*this->pIndex)[this->NoCase[uLow]].sPath, sPath, uLength) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint WorkTree::Check(uint uEntry, const SYSFILEINFO *pInfo)
{
	FILEENTRY *pEntry = &(*this->pIndex)[uEntry];
	if(pEntry->bSkip || IsModule(pEntry->uMode))
	{
		return FILE_SAME;
	}
	if(!pInfo || (pInfo->uAttributes & FILEATTRIB_DIRECTORY))
	{
		return FILE_MISSING;
	}
	if(pEntry->uStage)
	{
		return FILE_CHANGED;
	}
	const uint uTime = FileTimeNumber(&pInfo->Modified);
	const uint uSize = (uint)pInfo->uSize;
	//A file that was changed in the second in which the index was written can have changed again after that.
	if(pEntry->uTime && uTime == pEntry->uTime && uSize == pEntry->uSize && uTime < this->pIndex->WrittenTime())
	{
		return FILE_SAME;
	}
	if(pEntry->uTime && uSize != pEntry->uSize && pEntry->uSize)
	{
		return FILE_CHANGED;
	}
	char sPath[APPLICATION_MAX_PATH];
	OBJECTID Id;
	if(!JoinPath(sPath, this->pRepository->Root(), pEntry->sPath) || !HashFile(sPath, &Id) || !SameId(&Id, &pEntry->Id))
	{
		return FILE_CHANGED;
	}
	if(pEntry->uTime != uTime || pEntry->uSize != uSize || uTime >= this->pIndex->WrittenTime())
	{
		pEntry->uTime = uTime;
		pEntry->uSize = uSize;
		this->pIndex->Touch();
	}
	return FILE_SAME;
}

//sPath is "" or ends with "/". bInIndex: the index has files in it. *pFound: there is a new file that is not ignored.
bool WorkTree::ScanDirectory(const char *sPath, IgnoreRules *pRules, bool bInIndex, bool bAllFiles, bool *pFound)
{
	char sFull[APPLICATION_MAX_PATH], sName[APPLICATION_MAX_PATH];
	const uint uRules = pRules->Count();
	*pFound = false;
	if(Cancelled())
	{
		return false;
	}
	snprintf(sName, sizeof(sName), "%s.gitignore", sPath);
	if(!JoinPath(sFull, this->pRepository->Root(), sName))
	{
		return false;
	}
	pRules->Load(sFull, sPath);
	if(!JoinPath(sFull, this->pRepository->Root(), sPath))
	{
		return false;
	}
	const uint uFull = strlen(sFull);
	if(uFull > 3 && sFull[uFull - 1] == '\\')
	{
		sFull[uFull - 1] = '\0';
	}

	SYSFILEINFO *pInfo = (SYSFILEINFO *)Allocate(NULL, FILES_PER_CALL * sizeof(SYSFILEINFO));
	uint uPosition = 0;
	uint uCount;
	bool bOk = true;
	while(bOk && (uCount = FileSystem::ReadDirectory(sFull, &uPosition, pInfo, FILES_PER_CALL)) != 0)
	{
		if(uCount == FILE_ERROR)
		{
			bOk = FailFile("Could not read", sFull);
			break;
		}
		for(uint uFile = 0; bOk && uFile < uCount; uFile++)
		{
			const bool bDirectory = (pInfo[uFile].uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(strcmpi(pInfo[uFile].sName, ".git") == 0)
			{
				continue;
			}
			if((uint)snprintf(sName, sizeof(sName) - 1, "%s%s", sPath, pInfo[uFile].sName) >= sizeof(sName) - 1)
			{
				bOk = Fail("The path is too long: %s", pInfo[uFile].sName);
				break;
			}
			const int iEntry = this->FindNoCase(sName);
			if(iEntry >= 0 && (!bDirectory || IsModule((*this->pIndex)[iEntry].uMode)))
			{
				//All stages of a conflict have the same file.
				for(uint uEntry = (uint)iEntry; uEntry < this->pIndex->Count()
					&& strcmp((*this->pIndex)[uEntry].sPath, (*this->pIndex)[iEntry].sPath) == 0; uEntry++)
				{
					this->States[uEntry] = (byte)this->Check(uEntry, &pInfo[uFile]);
				}
				continue;
			}
			if(!bDirectory)
			{
				if(!pRules->Ignores(sName, false))
				{
					*pFound = true;
					if(bInIndex || bAllFiles)
					{
						this->NewFiles.Add(sName);
					}
				}
				continue;
			}

			const bool bIgnored = pRules->Ignores(sName, true);
			strcat(sName, "/");
			const bool bKnown = bInIndex && this->HasDirectory(sName);
			if(bIgnored && !bKnown)
			{
				continue;
			}
			//Another repository in this one is not a part of it.
			char sOther[APPLICATION_MAX_PATH], sHead[APPLICATION_MAX_PATH];
			snprintf(sHead, sizeof(sHead), "%s.git/HEAD", sName);
			if(!bKnown && JoinPath(sOther, this->pRepository->Root(), sHead) && FileExists(sOther))
			{
				if(!bAllFiles)
				{
					this->NewFiles.Add(sName);
				}
				*pFound = true;
				continue;
			}
			bool bNew;
			bOk = this->ScanDirectory(sName, pRules, bKnown, bAllFiles, &bNew);
			if(bNew)
			{
				*pFound = true;
				if(!bKnown && bInIndex && !bAllFiles)
				{
					this->NewFiles.Add(sName);
				}
			}
		}
	}
	free(pInfo);
	pRules->Cut(uRules);
	return bOk;
}

bool WorkTree::Scan(bool bAllFiles)
{
	IgnoreRules Rules;
	char sPath[APPLICATION_MAX_PATH];
	bool bFound;
	this->NewFiles.Clear();
	this->NoCase.Cut(0);
	this->States.Cut(0);
	for(uint uEntry = 0; uEntry < this->pIndex->Count(); uEntry++)
	{
		const FILEENTRY *pEntry = &(*this->pIndex)[uEntry];
		this->States.Add((byte)((pEntry->bSkip || IsModule(pEntry->uMode)) ? FILE_SAME : FILE_MISSING));
	}
	if(this->pRepository->GitPath("info\\exclude", sPath))
	{
		Rules.Load(sPath, "");
	}
	if(!this->ScanDirectory("", &Rules, true, bAllFiles, &bFound))
	{
		return false;
	}
	this->NewFiles.Sort();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Can a disk of TediOS have a file with this path? The name of a repository from another system can have more.
static bool CanHaveName(const char *sRoot, const char *sPath)
{
	uint uName = 0;
	if(strlen(sRoot) + 1 + strlen(sPath) >= APPLICATION_MAX_PATH)
	{
		return false;
	}
	for(; *sPath; sPath++)
	{
		if(*sPath == '/')
		{
			uName = 0;
			continue;
		}
		if((byte)*sPath < ' ' || *sPath == '\\' || *sPath == ':' || ++uName >= FILE_MAX_NAME)
		{
			return false;
		}
	}
	return true;
}

//Marks the files that can not be on the disk with bSkip. Also the second one of two names that only differ in capitals.
bool WorkTree::SkipBadNames(FileList *pFiles)
{
	PodList<uint> Sorted;
	uint uSkipped = 0;
	for(uint uEntry = 0; uEntry < pFiles->Count(); uEntry++)
	{
		Sorted.Add(uEntry);
		(*pFiles)[uEntry].bSkip = !CanHaveName(this->pRepository->Root(), (*pFiles)[uEntry].sPath);
	}
	gpSorting = pFiles;
	Sorted.Sort(CompareNoCase);
	for(uint uEntry = 1; uEntry < Sorted.Count(); uEntry++)
	{
		if(strcmpi((*pFiles)[Sorted[uEntry - 1]].sPath, (*pFiles)[Sorted[uEntry]].sPath) == 0)
		{
			(*pFiles)[Sorted[uEntry]].bSkip = true;
		}
	}
	for(uint uEntry = 0; uEntry < pFiles->Count(); uEntry++)
	{
		if((*pFiles)[uEntry].bSkip)
		{
			if(uSkipped++ < MAX_LISTED)
			{
				Output::Print("Left out, a disk of TediOS can not have it: ");
				Output::PrintText((*pFiles)[uEntry].sPath);
				Output::Print("\n");
			}
		}
	}
	if(uSkipped > MAX_LISTED)
	{
		Output::Print("And %u more.\n", uSkipped - MAX_LISTED);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool WorkTree::WriteBlob(const char *sPath, const OBJECTID *pId, uint *pSize, uint *pTime)
{
	char sFull[APPLICATION_MAX_PATH];
	ByteBuffer Data;
	SYSFILEINFO Info;
	if(!JoinPath(sFull, this->pRepository->Root(), sPath) || !this->pRepository->Objects.Read(pId, OBJECT_BLOB, &Data)
		|| !MakeDirectoriesFor(sFull))
	{
		return false;
	}
	File Output;
	if(!Output.Open(sFull, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) || (Data.Size() && Output.Write(Data.Data(), (uint)Data.Size()) != Data.Size()))
	{
		return FailFile("Could not write", sFull);
	}
	Output.Close();
	*pSize = (uint)Data.Size();
	*pTime = FileSystem::GetFileInfo(sFull, &Info) ? FileTimeNumber(&Info.Modified) : 0;
	return true;
}

bool WorkTree::CanHave(const char *sPath) const
{
	return CanHaveName(this->pRepository->Root(), sPath);
}

bool WorkTree::WriteEntry(uint uEntry)
{
	FILEENTRY *pEntry = &(*this->pIndex)[uEntry];
	if(pEntry->bSkip || IsModule(pEntry->uMode) || !this->CanHave(pEntry->sPath))
	{
		return true;
	}
	this->pIndex->Touch();
	return this->WriteBlob(pEntry->sPath, &pEntry->Id, &pEntry->uSize, &pEntry->uTime);
}

bool WorkTree::WriteFile(const FILEENTRY *pEntry)
{
	uint uSize, uTime;
	return IsModule(pEntry->uMode) || !this->CanHave(pEntry->sPath)
		|| this->WriteBlob(pEntry->sPath, &pEntry->Id, &uSize, &uTime);
}

bool WorkTree::DeleteFile(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(!this->CanHave(sPath))
	{
		return true;
	}
	if(!JoinPath(sFull, this->pRepository->Root(), sPath))
	{
		return false;
	}
	if(FileExists(sFull) && !DirectoryExists(sFull))
	{
		if(!FileSystem::DeleteFile(sFull))
		{
			return FailFile("Could not delete", sFull);
		}
		this->RemoveEmptyDirectories(sPath);
	}
	return true;
}

//After a file was deleted: the directories that it was in, when nothing is left in them.
void WorkTree::RemoveEmptyDirectories(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	const uint uRoot = strlen(this->pRepository->Root());
	if(!JoinPath(sFull, this->pRepository->Root(), sPath))
	{
		return;
	}
	while(true)
	{
		const int iEnd = LastIndexOf(sFull, '\\');
		if(iEnd <= (int)uRoot)
		{
			return;
		}
		sFull[iEnd] = '\0';
		//Not the one where the user is.
		if(strcmpi(sFull, GetCurrentDirectory()) == 0 || !FileSystem::DeleteDirectory(sFull))
		{
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is there something that Git does not know, where a new file has to go? The file itself, a file with the name of one of its directories, or
//	a directory with its name.
bool WorkTree::IsInTheWay(const char *sPath, const TextList *pRemove)
{
	char sFull[APPLICATION_MAX_PATH], sPart[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	snprintf(sPart, sizeof(sPart), "%s", sPath);
	for(uint uChar = 0; sPart[uChar]; uChar++)
	{
		if(sPart[uChar] != '/')
		{
			continue;
		}
		sPart[uChar] = '\0';
		if(!JoinPath(sFull, this->pRepository->Root(), sPart) || !FileSystem::GetFileInfo(sFull, &Info))
		{
			return false;		//Then nothing below it exists either.
		}
		if(!(Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return !pRemove->Has(sPart);
		}
		sPart[uChar] = '/';
	}
	if(!JoinPath(sFull, this->pRepository->Root(), sPath) || !FileSystem::GetFileInfo(sFull, &Info))
	{
		return false;
	}
	const uint uLength = strlen(sPath);
	for(uint uFile = 0; uFile < this->NewFiles.Count(); uFile++)
	{
		const char *sNew = this->NewFiles[uFile];
		if(strnicmp(sNew, sPath, uLength) == 0 && sNew[uLength] == '/')
		{
			return true;
		}
	}
	return !(Info.uAttributes & FILEATTRIB_DIRECTORY) && this->FindNoCase(sPath) < 0;
}

bool WorkTree::Checkout(const FileList *pOld, const FileList *pNew, uint uHow, bool bQuiet)
{
	const bool bSafe = (uHow == CHECKOUT_SAFE);
	FileList New;
	FileList Kept;				//Entries that only the index has.
	GitIndex *pFiles = this->pIndex;
	TextList Blocked;
	PodList<uint> Write;		//Entries of New.
	PodList<uint> Created;		//Of those in Write: where there was none.
	PodList<uint> Dropped;		//Entries of New that will not be in the index, because the user deleted them.
	TextList Remove;
	for(uint uEntry = 0; uEntry < pNew->Count(); uEntry++)
	{
		New.Append(&(*pNew)[uEntry]);
	}
	if(!this->SkipBadNames(&New) || !this->Scan(true))
	{
		return false;
	}

	//Both lists are sorted, so this goes through them side by side. Only looks, until it is sure that nothing gets lost.
	uint uHave = 0;
	uint uWant = 0;
	while(uHave < pFiles->Count() || uWant < New.Count())
	{
		const int iOrder = (uHave >= pFiles->Count()) ? 1 : (uWant >= New.Count()) ? -1 : ComparePaths((*pFiles)[uHave].sPath, New[uWant].sPath);
		FILEENTRY *pHave = (iOrder <= 0) ? &(*pFiles)[uHave] : NULL;
		FILEENTRY *pWant = (iOrder >= 0) ? &New[uWant] : NULL;
		const char *sPath = pHave ? pHave->sPath : pWant->sPath;
		const uint uState = pHave ? this->States[uHave] : FILE_SAME;
		const int iOld = pOld->Find(sPath);
		const FILEENTRY *pWas = (iOld >= 0) ? &(*pOld)[iOld] : NULL;
		const bool bSameHave = pHave && pWant && !pHave->uStage && SameId(&pHave->Id, &pWant->Id) && pHave->uMode == pWant->uMode;
		const bool bSameWas = pHave && pWas && !pHave->uStage && SameId(&pHave->Id, &pWas->Id);

		if(bSameHave && (uHow != CHECKOUT_FORCE || uState == FILE_SAME))
		{
			pWant->uSize = pHave->uSize;	//Stays as it is, with the changes in it.
			pWant->uTime = pHave->uTime;
		}
		else if(bSafe && !pWant && !pWas)
		{
			Kept.Append(pHave);				//Added by the user, and in neither of the commits.
		}
		else if(bSafe && pWant && pWas && SameId(&pWant->Id, &pWas->Id))
		{
			//The commits have the same file, so what the user did to it stays.
			if(pHave)
			{
				pWant->Id = pHave->Id;
				pWant->uMode = pHave->uMode;
				pWant->uSize = pHave->uSize;
				pWant->uTime = pHave->uTime;
			}
			else{
				Dropped.Add(uWant);
			}
		}
		else if(bSafe && ((pHave && (!bSameWas || uState == FILE_CHANGED)) || (!pHave && pWas)))
		{
			Blocked.Add(sPath);
		}
		else if(!pWant)
		{
			if(!pHave->bSkip && this->CanHave(sPath))
			{
				Remove.Add(sPath);
			}
		}
		else{
			Write.Add(uWant);
			if(!pHave)
			{
				Created.Add(uWant);
			}
		}
		//A conflict has several entries for one file.
		if(pHave)
		{
			const uint uFirst = uHave;
			while(uHave < pFiles->Count() && strcmp((*pFiles)[uHave].sPath, (*pFiles)[uFirst].sPath) == 0)
			{
				uHave++;
			}
		}
		uWant += pWant ? 1 : 0;
	}

	for(uint uIndex = 0; bSafe && uIndex < Created.Count(); uIndex++)
	{
		char sFull[APPLICATION_MAX_PATH];
		const FILEENTRY *pEntry = &New[Created[uIndex]];
		OBJECTID Id;
		if(!pEntry->bSkip && !IsModule(pEntry->uMode) && this->IsInTheWay(pEntry->sPath, &Remove)
			&& (!JoinPath(sFull, this->pRepository->Root(), pEntry->sPath) || DirectoryExists(sFull) || !FileExists(sFull) || !HashFile(sFull, &Id)
				|| !SameId(&Id, &pEntry->Id)))	//The same file is no problem.
		{
			Blocked.Add(pEntry->sPath);
		}
	}
	if(Blocked.Count())
	{
		ByteBuffer Text;
		Text.AddText("Changes in these files would be lost. Commit them, undo them with \"git restore\", or move them away:");
		for(uint uIndex = 0; uIndex < Blocked.Count() && uIndex < 10; uIndex++)
		{
			Text.AddFormat("\n  %s", Blocked[uIndex]);
		}
		if(Blocked.Count() > 10)
		{
			Text.AddFormat("\n  and %u more", Blocked.Count() - 10);
		}
		return Fail("%s", Text.Text());
	}

	//Deleting first: a directory can have the name of a file that was there.
	for(uint uIndex = 0; uIndex < Remove.Count(); uIndex++)
	{
		char sFull[APPLICATION_MAX_PATH];
		bool bOther = false;
		//Not when only the capitals of the name change.
		for(uint uFile = 0; uFile < Write.Count() && !bOther; uFile++)
		{
			bOther = strcmpi(New[Write[uFile]].sPath, Remove[uIndex]) == 0;
		}
		if(!JoinPath(sFull, this->pRepository->Root(), Remove[uIndex]))
		{
			return false;
		}
		if(!FileExists(sFull) || DirectoryExists(sFull))
		{
			continue;
		}
		if(!FileSystem::DeleteFile(sFull))
		{
			return FailFile("Could not delete", sFull);
		}
		if(!bOther)
		{
			this->RemoveEmptyDirectories(Remove[uIndex]);
		}
	}
	uint uDropped = 0;
	Progress Shown;
	Shown.SetQuiet(bQuiet);
	Shown.Start("Writing files");
	for(uint uIndex = 0; uIndex < Write.Count(); uIndex++)
	{
		FILEENTRY *pEntry = &New[Write[uIndex]];
		if(IsModule(pEntry->uMode) && !pEntry->bSkip)
		{
			char sFull[APPLICATION_MAX_PATH];
			if(!JoinPath(sFull, this->pRepository->Root(), pEntry->sPath) || !MakeDirectories(sFull))
			{
				return false;
			}
		}
		else if(!pEntry->bSkip && (Cancelled() || !this->WriteBlob(pEntry->sPath, &pEntry->Id, &pEntry->uSize, &pEntry->uTime)))
		{
			return false;
		}
		Shown.Update(uIndex + 1, Write.Count());
	}
	if(Write.Count())
	{
		Shown.Finish();
	}

	for(uint uIndex = 0; uIndex < New.Count(); uIndex++)
	{
		//Dropped has them in the same order.
		if(uDropped < Dropped.Count() && Dropped[uDropped] == uIndex)
		{
			uDropped++;
			continue;
		}
		Kept.Append(&New[uIndex]);
	}
	Kept.Sort();
	pFiles->Swap(&Kept);
	this->NoCase.Cut(0);
	return pFiles->Write();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

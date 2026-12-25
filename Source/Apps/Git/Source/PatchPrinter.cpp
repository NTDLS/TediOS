////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_PATCHPRINTER_CPP_
#define _GIT_PATCHPRINTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PatchPrinter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PatchPrinter.h"
#include "Diff.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STAT_WIDTH		78		//Characters of a line of --stat.
#define STAT_MIN_BARS	10

struct STATLINE {
	const char *sPath;
	uint uAdded;
	uint uRemoved;
	bool bBinary;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Goes to the next path that is different. The entries are NULL where it does not exist. False at the end.
static bool NextChange(const FileList *pOld, const FileList *pNew, uint *pOldAt, uint *pNewAt, const FILEENTRY **ppOld, const FILEENTRY **ppNew)
{
	while(*pOldAt < pOld->Count() || *pNewAt < pNew->Count())
	{
		const int iOrder = (*pOldAt >= pOld->Count()) ? 1 : (*pNewAt >= pNew->Count()) ? -1
			: ComparePaths((*pOld)[*pOldAt].sPath, (*pNew)[*pNewAt].sPath);
		*ppOld = (iOrder <= 0) ? &(*pOld)[(*pOldAt)++] : NULL;
		*ppNew = (iOrder >= 0) ? &(*pNew)[(*pNewAt)++] : NULL;
		if(!*ppOld || !*ppNew || !SameId(&(*ppOld)->Id, &(*ppNew)->Id) || (*ppOld)->uMode != (*ppNew)->uMode)
		{
			return true;
		}
	}
	return false;
}

bool HasChanges(const FileList *pOld, const FileList *pNew, PathFilter *pFilter)
{
	uint uOld = 0;
	uint uNew = 0;
	const FILEENTRY *pBefore, *pAfter;
	while(NextChange(pOld, pNew, &uOld, &uNew, &pBefore, &pAfter))
	{
		if(!pFilter || pFilter->Fits(pBefore ? pBefore->sPath : pAfter->sPath))
		{
			return true;
		}
	}
	return false;
}

//What is in a file. For another repository in this one it is a line with its commit.
static bool ReadContents(Repository *pRepository, const FILEENTRY *pEntry, bool bWorkTree, ByteBuffer *pOut)
{
	char sPath[APPLICATION_MAX_PATH], sId[ID_TEXT_SIZE];
	pOut->Clear();
	if(!pEntry)
	{
		return true;
	}
	if(IsModule(pEntry->uMode))
	{
		pOut->AddFormat("Subproject commit %s\n", FormatId(&pEntry->Id, sId));
		return true;
	}
	if(bWorkTree)
	{
		return JoinPath(sPath, pRepository->Root(), pEntry->sPath) && ReadFile(sPath, pOut);
	}
	return pRepository->Objects.Read(&pEntry->Id, OBJECT_BLOB, pOut);
}

//The lines "diff --git" to "+++".
static void PrintHeader(const FILEENTRY *pOld, const FILEENTRY *pNew, bool bSameContents, bool bBinary)
{
	char sOld[ID_TEXT_SIZE], sNew[ID_TEXT_SIZE], sMode[8], sNewMode[8];
	const char *sPath = pOld ? pOld->sPath : pNew->sPath;
	OBJECTID Zero;
	memset(&Zero, 0, sizeof(Zero));
	FormatShortId(pOld ? &pOld->Id : &Zero, sOld);
	FormatShortId(pNew ? &pNew->Id : &Zero, sNew);
	Output::SetColor(YELLOW);
	Output::Print("diff --git a/");
	Output::PrintText(sPath);
	Output::Print(" b/");
	Output::PrintText(sPath);
	Output::Print("\n");
	if(!pOld || !pNew)
	{
		Output::Print(pOld ? "deleted file mode %s\n" : "new file mode %s\n", FormatMode((pOld ? pOld : pNew)->uMode, sMode));
	}
	else if(pOld->uMode != pNew->uMode)
	{
		Output::Print("old mode %s\nnew mode %s\n", FormatMode(pOld->uMode, sMode), FormatMode(pNew->uMode, sNewMode));
	}
	if(!bSameContents)
	{
		Output::Print("index %s..%s", sOld, sNew);
		if(pOld && pNew && pOld->uMode == pNew->uMode)
		{
			Output::Print(" %s", FormatMode(pOld->uMode, sMode));
		}
		Output::Print("\n");
		if(bBinary)
		{
			Output::Print("Binary files differ\n");
		}
		else{
			Output::Print(pOld ? "--- a/" : "--- /dev/null");
			Output::PrintText(pOld ? sPath : "");
			Output::Print(pNew ? "\n+++ b/" : "\n+++ /dev/null");
			Output::PrintText(pNew ? sPath : "");
			Output::Print("\n");
		}
	}
	Output::SetColor(BLACK);
}

static uint Digits(uint uValue)
{
	uint uDigits = 1;
	while(uValue >= 10)
	{
		uValue /= 10;
		uDigits++;
	}
	return uDigits;
}

static void PrintRepeated(const char *sText, uint uTimes)
{
	while(uTimes-- > 0)
	{
		Output::Print("%s", sText);
	}
}

//" Source/Main.cpp | 12 +++++-----" for each file, and the sum.
static void PrintStat(PodList<STATLINE> *pLines)
{
	uint uName = 0, uMost = 0, uAdded = 0, uRemoved = 0;
	bool bBinary = false;
	const uint uCount = pLines->Count();
	for(uint uLine = 0; uLine < uCount; uLine++)
	{
		const STATLINE *pLine = &(*pLines)[uLine];
		const uint uLength = strlen(pLine->sPath);
		const uint uBoth = pLine->uAdded + pLine->uRemoved;
		uName = (uLength > uName) ? uLength : uName;
		uMost = (uBoth > uMost) ? uBoth : uMost;
		uAdded += pLine->uAdded;
		bBinary = bBinary || pLine->bBinary;
		uRemoved += pLine->uRemoved;
	}
	uint uNumber = Digits(uMost);
	uNumber = (bBinary && uNumber < 3) ? 3 : uNumber;	//"Bin"
	const uint uMaxName = STAT_WIDTH - STAT_MIN_BARS - uNumber - 5;
	uName = (uName > uMaxName) ? uMaxName : uName;
	const uint uBars = STAT_WIDTH - uName - uNumber - 5;
	for(uint uLine = 0; uLine < uCount && !Output::Stopped(); uLine++)
	{
		const STATLINE *pLine = &(*pLines)[uLine];
		const uint uLength = strlen(pLine->sPath);
		const uint uBoth = pLine->uAdded + pLine->uRemoved;
		Output::Print(" ");
		if(uLength > uName)
		{
			Output::Print("...");
			Output::PrintText(pLine->sPath + uLength - uName + 3);
		}
		else{
			Output::PrintText(pLine->sPath);
			PrintRepeated(" ", uName - uLength);
		}
		Output::Print(" | ");
		if(pLine->bBinary)
		{
			Output::Print("Bin\n");
			continue;
		}
		PrintRepeated(" ", uNumber - Digits(uBoth));
		Output::Print("%u ", uBoth);
		uint uPlus = pLine->uAdded;
		uint uMinus = pLine->uRemoved;
		if(uMost > uBars)
		{
			uPlus = uPlus ? (uint)((ui64)uPlus * (uBars - 1) / uMost) + (uPlus * 2 >= uBoth ? 1 : 0) : 0;
			uMinus = uMinus ? (uint)((ui64)uMinus * (uBars - 1) / uMost) + (uMinus * 2 > uBoth ? 1 : 0) : 0;
			uPlus = (pLine->uAdded && !uPlus) ? 1 : uPlus;
			uMinus = (pLine->uRemoved && !uMinus) ? 1 : uMinus;
		}
		Output::SetColor(LIGHTGREEN);
		PrintRepeated("+", uPlus);
		Output::SetColor(PINK);
		PrintRepeated("-", uMinus);
		Output::SetColor(BLACK);
		Output::Print("\n");
	}
	if(uCount)
	{
		Output::Print(" %u %s changed", uCount, uCount == 1 ? "file" : "files");
		if(uAdded || !uRemoved)
		{
			Output::Print(", %u %s(+)", uAdded, uAdded == 1 ? "insertion" : "insertions");
		}
		if(uRemoved || !uAdded)
		{
			Output::Print(", %u %s(-)", uRemoved, uRemoved == 1 ? "deletion" : "deletions");
		}
		Output::Print("\n");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PrintChanges(Repository *pRepository, const FileList *pOld, const FileList *pNew, const CHANGEVIEW *pView, uint *pCount)
{
	uint uOld = 0, uNew = 0, uFiles = 0;
	const FILEENTRY *pBefore, *pAfter;
	//First the numbers of all files, then the lines.
	for(uint uStep = 0; uStep < 2; uStep++)
	{
		const uint uStyle = pView->uStyle & (uStep ? CHANGES_PATCH : ~CHANGES_PATCH);
		PodList<STATLINE> Lines;
		uOld = 0;
		uNew = 0;
		uFiles = 0;
		while(!Output::Stopped() && NextChange(pOld, pNew, &uOld, &uNew, &pBefore, &pAfter))
		{
			const char *sPath = pBefore ? pBefore->sPath : pAfter->sPath;
			if(pView->pFilter && !pView->pFilter->Fits(sPath))
			{
				continue;
			}
			uFiles++;
			if(uStyle & (CHANGES_NAMES | CHANGES_STATUS))
			{
				if(uStyle & CHANGES_STATUS)
				{
					Output::Print("%c\t", !pBefore ? 'A' : !pAfter ? 'D' : 'M');
				}
				Output::PrintText(sPath);
				Output::Print("\n");
			}
			if(!(uStyle & (CHANGES_PATCH | CHANGES_STAT)))
			{
				continue;
			}
			ByteBuffer Old, New;
			if(!ReadContents(pRepository, pBefore, false, &Old) || !ReadContents(pRepository, pAfter, pView->bWorkTree, &New))
			{
				return false;
			}
			const bool bBinary = IsBinary(&Old) || IsBinary(&New);
			const bool bSame = pBefore && pAfter && SameId(&pBefore->Id, &pAfter->Id);
			if(uStyle & CHANGES_PATCH)
			{
				PrintHeader(pBefore, pAfter, bSame, bBinary);
				if(!bBinary && !bSame)
				{
					PrintPatch(&Old, &New);
				}
			}
			else{
				STATLINE Line;
				memset(&Line, 0, sizeof(Line));
				Line.sPath = sPath;
				Line.bBinary = bBinary;
				if(!bBinary)
				{
					LineDiff Diff;
					Diff.Compare(&Old, &New);
					Line.uAdded = Diff.Added();
					Line.uRemoved = Diff.Removed();
				}
				Lines.Add(Line);
			}
		}
		if(uStyle & CHANGES_STAT)
		{
			PrintStat(&Lines);
			if((pView->uStyle & CHANGES_PATCH) && Lines.Count())
			{
				Output::Print("\n");
			}
		}
	}
	if(pCount)
	{
		*pCount = uFiles;
	}
	return true;
}

void PrintChangeSummary(Repository *pRepository, const FileList *pOld, const FileList *pNew)
{
	CHANGEVIEW View;
	memset(&View, 0, sizeof(View));
	View.uStyle = CHANGES_STAT;
	PrintChanges(pRepository, pOld, pNew, &View, NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_DIFF_CPP_
#define _GIT_DIFF_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The class and the functions of Diff.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Diff.h"
#include "Output.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONTEXT			3		//Lines around a change.
#define BINARY_CHECK	8000	//A 0 in these first bytes means that it is no text.
#define MAX_COST		1500	//After so many steps a good result is enough, instead of the best one.
#define FAR_AWAY		0x7FFFFFFF

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LineDiff::LineDiff(void)
{
	this->pOldChanged = NULL;
	this->pNewChanged = NULL;
	this->pForward = NULL;
	this->pBackward = NULL;
}

LineDiff::~LineDiff(void)
{
	free(this->pOldChanged);
	free(this->pNewChanged);
}

void LineDiff::Split(const ByteBuffer *pText, PodList<LINE> *pOut)
{
	const char *pAt = pText->Text();
	const char *pEnd = pAt + pText->Size();
	pOut->Cut(0);
	while(pAt < pEnd)
	{
		LINE Line;
		Line.pText = pAt;
		Line.uKind = 0;
		while(pAt < pEnd && *pAt++ != '\n');
		Line.uLength = (uint)(pAt - Line.pText);
		pOut->Add(Line);
	}
}

//Gives lines that are the same the same number, so that comparing two of them is quick.
void LineDiff::Classify(void)
{
	const uint uTotal = this->Old.Count() + this->New.Count();
	uint uSlots = 64;
	while(uSlots < uTotal * 2)
	{
		uSlots *= 2;
	}
	const LINE **ppSlots = (const LINE **)Allocate(NULL, (size_t)uSlots * sizeof(LINE *));
	memset(ppSlots, 0, (size_t)uSlots * sizeof(LINE *));
	uint uKinds = 0;
	for(uint uIndex = 0; uIndex < uTotal; uIndex++)
	{
		LINE *pLine = (uIndex < this->Old.Count()) ? &this->Old[uIndex] : &this->New[uIndex - this->Old.Count()];
		uint uHash = 2166136261u;
		for(uint uChar = 0; uChar < pLine->uLength; uChar++)
		{
			uHash = (uHash ^ (byte)pLine->pText[uChar]) * 16777619u;
		}
		uint uSlot = (uHash ^ (uHash >> 15)) & (uSlots - 1);
		while(ppSlots[uSlot] && (ppSlots[uSlot]->uLength != pLine->uLength || CompareBytes(ppSlots[uSlot]->pText, pLine->pText, pLine->uLength) != 0))
		{
			uSlot = (uSlot + 1) & (uSlots - 1);
		}
		if(!ppSlots[uSlot])
		{
			pLine->uKind = ++uKinds;
			ppSlots[uSlot] = pLine;
		}
		pLine->uKind = ppSlots[uSlot]->uKind;
	}
	free(ppSlots);
}

void LineDiff::Compare(const ByteBuffer *pOld, const ByteBuffer *pNew)
{
	this->Split(pOld, &this->Old);
	this->Split(pNew, &this->New);
	this->Classify();
	const uint uOld = this->Old.Count();
	const uint uNew = this->New.Count();
	this->pOldChanged = (byte *)Allocate(this->pOldChanged, (size_t)uOld + 2);
	this->pNewChanged = (byte *)Allocate(this->pNewChanged, (size_t)uNew + 2);
	memset(this->pOldChanged, 0, (size_t)uOld + 2);
	memset(this->pNewChanged, 0, (size_t)uNew + 2);

	//Diagonals go from -uNew to uOld, with one more at both ends.
	const size_t uDiagonals = (size_t)uOld + uNew + 3;
	int *pMemory = (int *)Allocate(NULL, uDiagonals * 2 * sizeof(int));
	this->pForward = pMemory + uNew + 1;
	this->pBackward = this->pForward + uDiagonals;
	this->Search(0, (int)uOld, 0, (int)uNew);
	free(pMemory);
	Shift(&this->Old, this->pOldChanged);
	Shift(&this->New, this->pNewChanged);
}

//Marks what is different between these lines. Finds a point in the middle that a best way goes through, and then does both halves.
void LineDiff::Search(int iOldStart, int iOldEnd, int iNewStart, int iNewEnd)
{
	while(true)
	{
		while(iOldStart < iOldEnd && iNewStart < iNewEnd && this->Old[iOldStart].uKind == this->New[iNewStart].uKind)
		{
			iOldStart++;
			iNewStart++;
		}
		while(iOldStart < iOldEnd && iNewStart < iNewEnd && this->Old[iOldEnd - 1].uKind == this->New[iNewEnd - 1].uKind)
		{
			iOldEnd--;
			iNewEnd--;
		}
		if(iOldStart == iOldEnd)
		{
			memset(this->pNewChanged + 1 + iNewStart, 1, iNewEnd - iNewStart);
			return;
		}
		if(iNewStart == iNewEnd)
		{
			memset(this->pOldChanged + 1 + iOldStart, 1, iOldEnd - iOldStart);
			return;
		}
		int iOld, iNew;
		this->FindMiddle(iOldStart, iOldEnd, iNewStart, iNewEnd, &iOld, &iNew);
		this->Search(iOldStart, iOld, iNewStart, iNew);
		iOldStart = iOld;
		iNewStart = iNew;
	}
}

//Goes from both ends at the same time, with one more change in each step, until they meet. A diagonal is the old line minus the new one.
void LineDiff::FindMiddle(int iOldStart, int iOldEnd, int iNewStart, int iNewEnd, int *pOut, int *pOutNew)
{
	int *pF = this->pForward;
	int *pB = this->pBackward;
	const int iLowest = iOldStart - iNewEnd;
	const int iHighest = iOldEnd - iNewStart;
	const int iForward = iOldStart - iNewStart;
	const int iBackward = iOldEnd - iNewEnd;
	const bool bOdd = ((iForward - iBackward) & 1) != 0;
	int iForwardLow = iForward, iForwardHigh = iForward;
	int iBackwardLow = iBackward, iBackwardHigh = iBackward;
	pF[iForward] = iOldStart;
	pB[iBackward] = iOldEnd;

	for(uint uCost = 1; ; uCost++)
	{
		if(iForwardLow > iLowest)
		{
			pF[--iForwardLow - 1] = -1;
		}
		else{
			iForwardLow++;
		}
		if(iForwardHigh < iHighest)
		{
			pF[++iForwardHigh + 1] = -1;
		}
		else{
			iForwardHigh--;
		}
		for(int iDiagonal = iForwardHigh; iDiagonal >= iForwardLow; iDiagonal -= 2)
		{
			int iOld = (pF[iDiagonal - 1] < pF[iDiagonal + 1]) ? pF[iDiagonal + 1] : pF[iDiagonal - 1] + 1;
			int iNew = iOld - iDiagonal;
			while(iOld < iOldEnd && iNew < iNewEnd && this->Old[iOld].uKind == this->New[iNew].uKind)
			{
				iOld++;
				iNew++;
			}
			pF[iDiagonal] = iOld;
			if(bOdd && iBackwardLow <= iDiagonal && iDiagonal <= iBackwardHigh && pB[iDiagonal] <= iOld)
			{
				*pOut = iOld;
				*pOutNew = iNew;
				return;
			}
		}

		if(iBackwardLow > iLowest)
		{
			pB[--iBackwardLow - 1] = FAR_AWAY;
		}
		else{
			iBackwardLow++;
		}
		if(iBackwardHigh < iHighest)
		{
			pB[++iBackwardHigh + 1] = FAR_AWAY;
		}
		else{
			iBackwardHigh--;
		}
		for(int iDiagonal = iBackwardHigh; iDiagonal >= iBackwardLow; iDiagonal -= 2)
		{
			int iOld = (pB[iDiagonal - 1] < pB[iDiagonal + 1]) ? pB[iDiagonal - 1] : pB[iDiagonal + 1] - 1;
			int iNew = iOld - iDiagonal;
			while(iOldStart < iOld && iNewStart < iNew && this->Old[iOld - 1].uKind == this->New[iNew - 1].uKind)
			{
				iOld--;
				iNew--;
			}
			pB[iDiagonal] = iOld;
			if(!bOdd && iForwardLow <= iDiagonal && iDiagonal <= iForwardHigh && iOld <= pF[iDiagonal])
			{
				*pOut = iOld;
				*pOutNew = iNew;
				return;
			}
		}

		if(uCost < MAX_COST)
		{
			continue;
		}
		//They are very different. The one that has come furthest is good enough.
		int iBestForward = -1, iForwardOld = iOldStart;
		for(int iDiagonal = iForwardHigh; iDiagonal >= iForwardLow; iDiagonal -= 2)
		{
			int iOld = (pF[iDiagonal] < iOldEnd) ? pF[iDiagonal] : iOldEnd;
			int iNew = iOld - iDiagonal;
			if(iNew > iNewEnd)
			{
				iOld = iNewEnd + iDiagonal;
				iNew = iNewEnd;
			}
			if(iOld + iNew > iBestForward)
			{
				iBestForward = iOld + iNew;
				iForwardOld = iOld;
			}
		}
		int iBestBackward = FAR_AWAY, iBackwardOld = iOldEnd;
		for(int iDiagonal = iBackwardHigh; iDiagonal >= iBackwardLow; iDiagonal -= 2)
		{
			int iOld = (pB[iDiagonal] > iOldStart) ? pB[iDiagonal] : iOldStart;
			int iNew = iOld - iDiagonal;
			if(iNew < iNewStart)
			{
				iOld = iNewStart + iDiagonal;
				iNew = iNewStart;
			}
			if(iOld + iNew < iBestBackward)
			{
				iBestBackward = iOld + iNew;
				iBackwardOld = iOld;
			}
		}
		if(iOldEnd + iNewEnd - iBestBackward < iBestForward - (iOldStart + iNewStart))
		{
			*pOut = iForwardOld;
			*pOutNew = iBestForward - iForwardOld;
		}
		else{
			*pOut = iBackwardOld;
			*pOutNew = iBestBackward - iBackwardOld;
		}
		return;
	}
}

//When the line after some changed ones is the same as the first of them, the change can also be one line further. As far down as possible
//	is what people expect: a new function then ends with its own "}", and not with that of the one before it.
void LineDiff::Shift(PodList<LINE> *pLines, byte *pChanged)
{
	const uint uCount = pLines->Count();
	uint uLine = 0;
	pChanged++;
	while(uLine < uCount)
	{
		if(!pChanged[uLine])
		{
			uLine++;
			continue;
		}
		uint uStart = uLine;
		while(uLine < uCount && pChanged[uLine])
		{
			uLine++;
		}
		while(uLine < uCount && (*pLines)[uStart].uKind == (*pLines)[uLine].uKind)
		{
			pChanged[uStart++] = 0;
			pChanged[uLine++] = 1;
			while(uLine < uCount && pChanged[uLine])	//Now it touches the next one.
			{
				uLine++;
			}
		}
	}
}

static uint CountOnes(const byte *pChanged, uint uCount)
{
	uint uTotal = 0;
	for(uint uLine = 0; uLine < uCount; uLine++)
	{
		uTotal += pChanged[uLine + 1];
	}
	return uTotal;
}

uint LineDiff::Removed(void) const
{
	return CountOnes(this->pOldChanged, this->Old.Count());
}

uint LineDiff::Added(void) const
{
	return CountOnes(this->pNewChanged, this->New.Count());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsBinary(const ByteBuffer *pData)
{
	const size_t uCheck = (pData->Size() < BINARY_CHECK) ? pData->Size() : BINARY_CHECK;
	for(size_t uByte = 0; uByte < uCheck; uByte++)
	{
		if(!pData->Data()[uByte])
		{
			return true;
		}
	}
	return false;
}

static void PrintLine(char cKind, const LineDiff::LINE *pLine)
{
	const bool bEnds = (pLine->uLength && pLine->pText[pLine->uLength - 1] == '\n');
	Output::SetColor(cKind == '+' ? LIGHTGREEN : cKind == '-' ? PINK : BLACK);
	Output::Print("%c", cKind);
	Output::PrintText(pLine->pText, pLine->uLength - (bEnds ? 1 : 0));
	Output::SetColor(BLACK);
	Output::Print(bEnds ? "\n" : "\n\\ No newline at end of file\n");
}

//"@@ -5,7 +5,8 @@" and the last line before it that starts at the left, which is often the name of a function.
static void PrintPlace(const LineDiff *pDiff, uint uOld, uint uOldCount, uint uNew, uint uNewCount)
{
	char sOld[32], sNew[32];
	snprintf(sOld, sizeof(sOld), uOldCount == 1 ? "%u" : "%u,%u", uOldCount ? uOld + 1 : uOld, uOldCount);
	snprintf(sNew, sizeof(sNew), uNewCount == 1 ? "%u" : "%u,%u", uNewCount ? uNew + 1 : uNew, uNewCount);
	Output::SetColor(LIGHTCYAN);
	Output::Print("@@ -%s +%s @@", sOld, sNew);
	Output::SetColor(BLACK);
	for(uint uLine = uOld; uLine-- > 0; )
	{
		const LineDiff::LINE *pLine = &pDiff->Old[uLine];
		const char cFirst = pLine->pText[0];
		if(IsLower(ToLower(cFirst)) || cFirst == '_' || cFirst == '$')
		{
			uint uLength = 0;
			while(uLength < pLine->uLength && uLength < 60 && pLine->pText[uLength] != '\n' && pLine->pText[uLength] != '\r')
			{
				uLength++;
			}
			Output::Print(" ");
			Output::PrintText(pLine->pText, uLength);
			break;
		}
	}
	Output::Print("\n");
}

void PrintPatch(const ByteBuffer *pOld, const ByteBuffer *pNew)
{
	ByteBuffer Empty;
	LineDiff Diff;
	Diff.Compare(pOld ? pOld : &Empty, pNew ? pNew : &Empty);
	const uint uOldCount = Diff.Old.Count();
	const uint uNewCount = Diff.New.Count();
	uint uOld = 0;
	uint uNew = 0;
	while(!Output::Stopped())
	{
		//To the next change.
		while(uOld < uOldCount && uNew < uNewCount && !Diff.OldChanged(uOld) && !Diff.NewChanged(uNew))
		{
			uOld++;
			uNew++;
		}
		if(uOld >= uOldCount && uNew >= uNewCount)
		{
			return;
		}
		//To where there are enough lines without a change, or the end.
		const uint uBefore = (uOld < CONTEXT) ? uOld : CONTEXT;
		uint uOldEnd = uOld;
		uint uNewEnd = uNew;
		uint uSame = 0;
		while((uOldEnd < uOldCount || uNewEnd < uNewCount) && uSame <= CONTEXT * 2)
		{
			if(uOldEnd < uOldCount && Diff.OldChanged(uOldEnd))
			{
				uOldEnd++;
				uSame = 0;
			}
			else if(uNewEnd < uNewCount && Diff.NewChanged(uNewEnd))
			{
				uNewEnd++;
				uSame = 0;
			}
			else{
				uOldEnd++;
				uNewEnd++;
				uSame++;
			}
		}
		const uint uCut = (uSame > CONTEXT) ? uSame - CONTEXT : 0;
		uOldEnd -= uCut;
		uNewEnd -= uCut;
		uOld -= uBefore;
		uNew -= uBefore;
		PrintPlace(&Diff, uOld, uOldEnd - uOld, uNew, uNewEnd - uNew);
		while((uOld < uOldEnd || uNew < uNewEnd) && !Output::Stopped())
		{
			if(uOld < uOldEnd && Diff.OldChanged(uOld))
			{
				PrintLine('-', &Diff.Old[uOld++]);
			}
			else if(uNew < uNewEnd && Diff.NewChanged(uNew))
			{
				PrintLine('+', &Diff.New[uNew++]);
			}
			else{
				PrintLine(' ', &Diff.Old[uOld++]);
				uNew++;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For each line of the base the line that it is in the other text, or -1. One more at the end, for the end of both.
static int *MakeMatches(const LineDiff *pDiff)
{
	const uint uOldCount = pDiff->Old.Count();
	const uint uNewCount = pDiff->New.Count();
	int *pMatches = (int *)Allocate(NULL, ((size_t)uOldCount + 1) * sizeof(int));
	uint uNew = 0;
	for(uint uOld = 0; uOld < uOldCount; uOld++)
	{
		if(pDiff->OldChanged(uOld))
		{
			pMatches[uOld] = -1;
			continue;
		}
		while(uNew < uNewCount && pDiff->NewChanged(uNew))
		{
			uNew++;
		}
		pMatches[uOld] = (int)uNew++;
	}
	pMatches[uOldCount] = (int)uNewCount;
	return pMatches;
}

static bool SameLines(const PodList<LineDiff::LINE> *pFirst, uint uFirst, uint uFirstCount, const PodList<LineDiff::LINE> *pSecond, uint uSecond,
	uint uSecondCount)
{
	if(uFirstCount != uSecondCount)
	{
		return false;
	}
	for(uint uLine = 0; uLine < uFirstCount; uLine++)
	{
		const LineDiff::LINE *p1 = &(*pFirst)[uFirst + uLine];
		const LineDiff::LINE *p2 = &(*pSecond)[uSecond + uLine];
		if(p1->uLength != p2->uLength || CompareBytes(p1->pText, p2->pText, p1->uLength) != 0)
		{
			return false;
		}
	}
	return true;
}

static void AddLines(ByteBuffer *pOut, const PodList<LineDiff::LINE> *pLines, uint uFirst, uint uCount)
{
	for(uint uLine = uFirst; uLine < uFirst + uCount; uLine++)
	{
		pOut->Add((*pLines)[uLine].pText, (*pLines)[uLine].uLength);
	}
}

//The lines around a conflict start on a line of their own, and have the line breaks of the file.
static void AddMark(ByteBuffer *pOut, const char *sMark, const char *sName, bool bReturn)
{
	if(pOut->Size() && pOut->Data()[pOut->Size() - 1] != '\n')
	{
		pOut->AddText(bReturn ? "\r\n" : "\n");
	}
	pOut->AddText(sMark);
	pOut->AddText(sName);
	pOut->AddText(bReturn ? "\r\n" : "\n");
}

uint MergeTexts(const ByteBuffer *pBase, const ByteBuffer *pOurs, const ByteBuffer *pTheirs, const char *sTheirs, ByteBuffer *pOut)
{
	LineDiff Ours;
	LineDiff Theirs;
	Ours.Compare(pBase, pOurs);
	Theirs.Compare(pBase, pTheirs);
	int *pInOurs = MakeMatches(&Ours);
	int *pInTheirs = MakeMatches(&Theirs);
	const uint uBaseCount = Ours.Old.Count();
	const bool bReturn = Ours.New.Count() && Ours.New[0].uLength > 1 && Ours.New[0].pText[Ours.New[0].uLength - 2] == '\r';
	uint uBase = 0;
	uint uOurs = 0;
	uint uTheirs = 0;
	uint uConflicts = 0;
	pOut->Clear();
	while(true)
	{
		//What nobody changed.
		while(uBase < uBaseCount && pInOurs[uBase] == (int)uOurs && pInTheirs[uBase] == (int)uTheirs)
		{
			AddLines(pOut, &Ours.Old, uBase++, 1);
			uOurs++;
			uTheirs++;
		}
		//To the next line that all three have. The end of the texts counts as one.
		uint uNext = uBase;
		while(uNext < uBaseCount && (pInOurs[uNext] < 0 || pInTheirs[uNext] < 0))
		{
			uNext++;
		}
		const uint uOursCount = (uint)pInOurs[uNext] - uOurs;
		const uint uTheirsCount = (uint)pInTheirs[uNext] - uTheirs;
		const uint uCount = uNext - uBase;
		if(uNext == uBaseCount && !uOursCount && !uTheirsCount)
		{
			break;
		}
		if(SameLines(&Ours.Old, uBase, uCount, &Theirs.New, uTheirs, uTheirsCount)
			|| SameLines(&Ours.New, uOurs, uOursCount, &Theirs.New, uTheirs, uTheirsCount))
		{
			AddLines(pOut, &Ours.New, uOurs, uOursCount);
		}
		else if(SameLines(&Ours.Old, uBase, uCount, &Ours.New, uOurs, uOursCount))
		{
			AddLines(pOut, &Theirs.New, uTheirs, uTheirsCount);
		}
		else{
			uConflicts++;
			AddMark(pOut, "<<<<<<< ", "HEAD", bReturn);
			AddLines(pOut, &Ours.New, uOurs, uOursCount);
			AddMark(pOut, "=======", "", bReturn);
			AddLines(pOut, &Theirs.New, uTheirs, uTheirsCount);
			AddMark(pOut, ">>>>>>> ", sTheirs, bReturn);
		}
		uBase = uNext;
		uOurs += uOursCount;
		uTheirs += uTheirsCount;
		if(uBase == uBaseCount)
		{
			break;
		}
	}
	free(pInOurs);
	free(pInTheirs);
	return uConflicts;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

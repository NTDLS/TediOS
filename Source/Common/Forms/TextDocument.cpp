////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTDOCUMENT_CPP_
#define _FORMS_TEXTDOCUMENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The lines of the text, and undo and redo. See TextDocument.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"

#include "TextDocument.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NO_SAVED_STATE	0xFFFFFFFFu	//The saved text can not be reached with undo and redo anymore.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::Initialize(void)
{
	this->pLines = NULL;
	this->iLineCount = 0;
	this->iLineCapacity = 0;
	this->bCRLF = true;
	this->iFirstChanged = 0;
	this->pUndo = (UNDOSTEP *)calloc(MAX_UNDO_STEPS, sizeof(UNDOSTEP));
	this->pRedo = (UNDOSTEP *)calloc(MAX_UNDO_STEPS, sizeof(UNDOSTEP));
	this->iUndoCount = 0;
	this->iRedoCount = 0;
	this->uGroup = 0;
	this->uNextId = 1;
	this->uSavedId = 0;
	this->LastMerge = MERGE_NONE;

	return this->pUndo && this->pRedo && this->SetText("", 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextDocument::Destroy(void)
{
	this->FreeLines();
	if(this->pUndo)
	{
		this->FreeSteps(this->pUndo, &this->iUndoCount);
		free(this->pUndo);
		this->pUndo = NULL;
	}
	if(this->pRedo)
	{
		this->FreeSteps(this->pRedo, &this->iRedoCount);
		free(this->pRedo);
		this->pRedo = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextDocument::FreeLines(void)
{
	for(int iLine = 0; iLine < this->iLineCount; iLine++)
	{
		if(this->pLines[iLine].pText)
		{
			free(this->pLines[iLine].pText);
		}
	}
	if(this->pLines)
	{
		free(this->pLines);
	}
	this->pLines = NULL;
	this->iLineCount = 0;
	this->iLineCapacity = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextDocument::FreeSteps(UNDOSTEP *pSteps, int *pCount)
{
	for(int iStep = 0; iStep < *pCount; iStep++)
	{
		if(pSteps[iStep].pText)
		{
			free(pSteps[iStep].pText);
			pSteps[iStep].pText = NULL;
		}
	}
	*pCount = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::SetText(const char *pText, int iLength)
{
	this->LineChanged(0);
	this->FreeLines();
	this->FreeSteps(this->pUndo, &this->iUndoCount);
	this->FreeSteps(this->pRedo, &this->iRedoCount);
	this->uSavedId = 0;
	this->LastMerge = MERGE_NONE;

	//Count the lines first, so that the list is allocated once.
	int iLines = 1;
	int iCRLF = 0;
	for(int iPos = 0; iPos < iLength; iPos++)
	{
		if(pText[iPos] == '\n')
		{
			iLines++;
			iCRLF += (iPos > 0 && pText[iPos - 1] == '\r') ? 1 : 0;
		}
	}
	this->bCRLF = (iLines == 1) || iCRLF * 2 >= iLines - 1; //New files get CRLF, like the other files of TediOS.

	this->pLines = (TEXTLINE *)calloc(iLines, sizeof(TEXTLINE));
	if(!this->pLines)
	{
		return false;
	}
	this->iLineCapacity = iLines;
	this->iLineCount = iLines;

	int iLine = 0;
	int iStart = 0;
	for(int iPos = 0; iPos <= iLength; iPos++)
	{
		if(iPos == iLength || pText[iPos] == '\n')
		{
			int iEnd = iPos;
			if(iPos < iLength && iEnd > iStart && pText[iEnd - 1] == '\r')
			{
				iEnd--;
			}
			if(!this->Reserve(&this->pLines[iLine], iEnd - iStart))
			{
				return false;
			}
			memcpy(this->pLines[iLine].pText, pText + iStart, iEnd - iStart);
			this->pLines[iLine].iLength = iEnd - iStart;
			iLine++;
			iStart = iPos + 1;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Makes room for iCapacity bytes in the line, with some to spare for typing.
bool TextDocument::Reserve(TEXTLINE *pLine, int iCapacity)
{
	if(pLine->pText && iCapacity <= pLine->iCapacity)
	{
		return true;
	}

	const int iNew = iCapacity + 16 + iCapacity / 4;
	char *pNew = (char *)(pLine->pText ? realloc(pLine->pText, iNew) : malloc(iNew));
	if(!pNew)
	{
		return false;
	}
	pLine->pText = pNew;
	pLine->iCapacity = iNew;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::InsertLines(int iAt, int iCount)
{
	if(this->iLineCount + iCount > this->iLineCapacity)
	{
		const int iNew = this->iLineCount + iCount + 64 + this->iLineCount / 2;
		TEXTLINE *pNew = (TEXTLINE *)realloc(this->pLines, iNew * sizeof(TEXTLINE));
		if(!pNew)
		{
			return false;
		}
		this->pLines = pNew;
		this->iLineCapacity = iNew;
	}

	memmove(&this->pLines[iAt + iCount], &this->pLines[iAt], (this->iLineCount - iAt) * sizeof(TEXTLINE));
	memset(&this->pLines[iAt], 0, iCount * sizeof(TEXTLINE));
	this->iLineCount += iCount;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TEXTPOS TextDocument::Clamp(TEXTPOS Pos)
{
	Pos.iLine = (Pos.iLine < 0) ? 0 : (Pos.iLine >= this->iLineCount) ? this->iLineCount - 1 : Pos.iLine;
	const int iLength = this->pLines[Pos.iLine].iLength;
	Pos.iColumn = (Pos.iColumn < 0) ? 0 : (Pos.iColumn > iLength) ? iLength : Pos.iColumn;
	return Pos;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int TextDocument::Compare(TEXTPOS A, TEXTPOS B)
{
	return (A.iLine != B.iLine) ? A.iLine - B.iLine : A.iColumn - B.iColumn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Inserts text that can have '\n' in it. The first part goes into the line at At, each next part becomes a new line,
		and the rest of the line at At goes after the last part.
*/
bool TextDocument::RawInsert(TEXTPOS At, const char *pText, int iLength, TEXTPOS *pEnd)
{
	this->LineChanged(At.iLine);
	int iBreaks = 0;
	for(int iPos = 0; iPos < iLength; iPos++)
	{
		iBreaks += (pText[iPos] == '\n') ? 1 : 0;
	}

	TEXTLINE *pLine = &this->pLines[At.iLine];
	if(iBreaks == 0)
	{
		if(!this->Reserve(pLine, pLine->iLength + iLength))
		{
			return false;
		}
		memmove(pLine->pText + At.iColumn + iLength, pLine->pText + At.iColumn, pLine->iLength - At.iColumn);
		memcpy(pLine->pText + At.iColumn, pText, iLength);
		pLine->iLength += iLength;
		pEnd->iLine = At.iLine;
		pEnd->iColumn = At.iColumn + iLength;
		return true;
	}

	//The part of the line after At moves to the end of the last new line.
	const int iTailLength = pLine->iLength - At.iColumn;
	char *pTail = (char *)malloc(iTailLength + 1);
	if(!pTail || !this->InsertLines(At.iLine + 1, iBreaks))
	{
		if(pTail)
		{
			free(pTail);
		}
		return false;
	}
	pLine = &this->pLines[At.iLine]; //The list can have moved.
	memcpy(pTail, pLine->pText + At.iColumn, iTailLength);
	pLine->iLength = At.iColumn;

	int iLine = At.iLine;
	int iStart = 0;
	bool bOK = true;
	for(int iPos = 0; iPos <= iLength; iPos++)
	{
		if(iPos < iLength && pText[iPos] != '\n')
		{
			continue;
		}

		TEXTLINE *pPart = &this->pLines[iLine];
		const int iPartLength = iPos - iStart;
		const bool bLast = (iPos == iLength);
		if(this->Reserve(pPart, pPart->iLength + iPartLength + (bLast ? iTailLength : 0)))
		{
			memcpy(pPart->pText + pPart->iLength, pText + iStart, iPartLength);
			pPart->iLength += iPartLength;
			if(bLast)
			{
				pEnd->iLine = iLine;
				pEnd->iColumn = pPart->iLength;
				memcpy(pPart->pText + pPart->iLength, pTail, iTailLength);
				pPart->iLength += iTailLength;
			}
		}
		else{
			bOK = false; //Out of memory halfway: the lines stay, but some text is missing.
		}
		iLine++;
		iStart = iPos + 1;
	}

	free(pTail);
	if(At.iColumn == 0)
	{
		//The whole line moved down, with its mark.
		this->pLines[At.iLine + iBreaks].uMark = this->pLines[At.iLine].uMark;
		this->pLines[At.iLine].uMark = 0;
	}
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextDocument::RawDelete(TEXTPOS Start, TEXTPOS End)
{
	this->LineChanged(Start.iLine);
	TEXTLINE *pFirst = &this->pLines[Start.iLine];
	if(Start.iLine == End.iLine)
	{
		memmove(pFirst->pText + Start.iColumn, pFirst->pText + End.iColumn, pFirst->iLength - End.iColumn);
		pFirst->iLength -= End.iColumn - Start.iColumn;
		return;
	}

	//The rest of the last line is joined to the start of the first. It is never longer than both were.
	TEXTLINE *pLast = &this->pLines[End.iLine];
	const int iTail = pLast->iLength - End.iColumn;
	if(this->Reserve(pFirst, Start.iColumn + iTail))
	{
		memcpy(pFirst->pText + Start.iColumn, pLast->pText + End.iColumn, iTail);
		pFirst->iLength = Start.iColumn + iTail;
	}
	pFirst->uMark = (Start.iColumn == 0) ? pLast->uMark : pFirst->uMark;	//Whole lines went: what is left is the last one.

	for(int iLine = Start.iLine + 1; iLine <= End.iLine; iLine++)
	{
		if(this->pLines[iLine].pText)
		{
			free(this->pLines[iLine].pText);
		}
	}
	memmove(&this->pLines[Start.iLine + 1], &this->pLines[End.iLine + 1], (this->iLineCount - End.iLine - 1) * sizeof(TEXTLINE));
	this->iLineCount -= End.iLine - Start.iLine;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *TextDocument::GetText(TEXTPOS Start, TEXTPOS End, int *pLength)
{
	Start = this->Clamp(Start);
	End = this->Clamp(End);
	if(Compare(Start, End) > 0)
	{
		TEXTPOS Swap = Start;
		Start = End;
		End = Swap;
	}

	int iLength = 0;
	for(int iLine = Start.iLine; iLine <= End.iLine; iLine++)
	{
		const int iFrom = (iLine == Start.iLine) ? Start.iColumn : 0;
		const int iTo = (iLine == End.iLine) ? End.iColumn : this->pLines[iLine].iLength;
		iLength += iTo - iFrom + ((iLine < End.iLine) ? 1 : 0);
	}

	char *pText = (char *)malloc(iLength + 1);
	if(!pText)
	{
		return NULL;
	}

	int iPos = 0;
	for(int iLine = Start.iLine; iLine <= End.iLine; iLine++)
	{
		const int iFrom = (iLine == Start.iLine) ? Start.iColumn : 0;
		const int iTo = (iLine == End.iLine) ? End.iColumn : this->pLines[iLine].iLength;
		memcpy(pText + iPos, this->pLines[iLine].pText + iFrom, iTo - iFrom);
		iPos += iTo - iFrom;
		if(iLine < End.iLine)
		{
			pText[iPos++] = '\n';
		}
	}
	pText[iPos] = '\0';
	*pLength = iLength;
	return pText;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Undo and redo:

void TextDocument::BeginGroup(void)
{
	this->uGroup++;
	this->LastMerge = MERGE_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::AddStep(bool bInsert, TEXTPOS Start, TEXTPOS End, const char *pText, int iLength, MERGEKIND Merge)
{
	//Any change makes the steps to redo meaningless.
	this->FreeSteps(this->pRedo, &this->iRedoCount);

	UNDOSTEP *pTop = (this->iUndoCount > 0) ? &this->pUndo[this->iUndoCount - 1] : NULL;
	const bool bCanMerge = pTop && Merge != MERGE_NONE && Merge == this->LastMerge && pTop->uId != this->uSavedId
		&& pTop->uGroup == this->uGroup;

	if(bCanMerge && Merge == MERGE_TYPING && pTop->bInsert && Compare(pTop->End, Start) == 0)
	{
		char *pNew = (char *)realloc(pTop->pText, pTop->iLength + iLength);
		if(pNew)
		{
			memcpy(pNew + pTop->iLength, pText, iLength);
			pTop->pText = pNew;
			pTop->iLength += iLength;
			pTop->End = End;
			return true;
		}
	}
	else if(bCanMerge && Merge == MERGE_BACKSPACE && !pTop->bInsert && Compare(End, pTop->Start) == 0)
	{
		char *pNew = (char *)realloc(pTop->pText, pTop->iLength + iLength);
		if(pNew)
		{
			memmove(pNew + iLength, pNew, pTop->iLength);
			memcpy(pNew, pText, iLength);
			pTop->pText = pNew;
			pTop->iLength += iLength;
			pTop->Start = Start;
			return true;
		}
	}
	else if(bCanMerge && Merge == MERGE_DELETE && !pTop->bInsert && Compare(Start, pTop->Start) == 0)
	{
		char *pNew = (char *)realloc(pTop->pText, pTop->iLength + iLength);
		if(pNew)
		{
			memcpy(pNew + pTop->iLength, pText, iLength);
			pTop->pText = pNew;
			pTop->iLength += iLength;
			//The deleted text was after the earlier deleted text, so its end moves by the earlier length.
			pTop->End = Start;
			for(int iPos = 0; iPos < pTop->iLength; iPos++)
			{
				if(pTop->pText[iPos] == '\n')
				{
					pTop->End.iLine++;
					pTop->End.iColumn = 0;
				}
				else{
					pTop->End.iColumn++;
				}
			}
			return true;
		}
	}

	if(this->iUndoCount == MAX_UNDO_STEPS)
	{
		//Forget the oldest step.
		if(this->pUndo[0].uId == this->uSavedId || this->uSavedId == 0)
		{
			this->uSavedId = NO_SAVED_STATE;
		}
		if(this->pUndo[0].pText)
		{
			free(this->pUndo[0].pText);
		}
		memmove(&this->pUndo[0], &this->pUndo[1], (MAX_UNDO_STEPS - 1) * sizeof(UNDOSTEP));
		this->iUndoCount--;
	}

	char *pCopy = (char *)malloc(iLength + 1);
	if(!pCopy)
	{
		return false;
	}
	memcpy(pCopy, pText, iLength);

	UNDOSTEP *pStep = &this->pUndo[this->iUndoCount++];
	pStep->bInsert = bInsert;
	pStep->Start = Start;
	pStep->End = End;
	pStep->pText = pCopy;
	pStep->iLength = iLength;
	pStep->uGroup = this->uGroup;
	pStep->uId = this->uNextId++;
	this->LastMerge = Merge;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::Insert(TEXTPOS At, const char *pText, int iLength, TEXTPOS *pEnd, MERGEKIND Merge)
{
	At = this->Clamp(At);
	*pEnd = At;
	if(iLength <= 0)
	{
		return true;
	}
	if(!this->RawInsert(At, pText, iLength, pEnd))
	{
		return false;
	}
	if(!this->AddStep(true, At, *pEnd, pText, iLength, Merge))
	{
		//It can not be undone, so it is not done.
		this->RawDelete(At, *pEnd);
		*pEnd = At;
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::Delete(TEXTPOS Start, TEXTPOS End, MERGEKIND Merge)
{
	Start = this->Clamp(Start);
	End = this->Clamp(End);
	if(Compare(Start, End) > 0)
	{
		TEXTPOS Swap = Start;
		Start = End;
		End = Swap;
	}
	if(Compare(Start, End) == 0)
	{
		return true;
	}

	int iLength;
	char *pText = this->GetText(Start, End, &iLength);
	if(!pText)
	{
		return false;
	}
	const bool bOK = this->AddStep(false, Start, End, pText, iLength, Merge);
	free(pText);
	if(bOK)
	{
		this->RawDelete(Start, End);
	}
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::Undo(TEXTPOS *pCursor)
{
	if(this->iUndoCount == 0)
	{
		return false;
	}

	const uint uGroup = this->pUndo[this->iUndoCount - 1].uGroup;
	while(this->iUndoCount > 0 && this->pUndo[this->iUndoCount - 1].uGroup == uGroup)
	{
		UNDOSTEP Step = this->pUndo[--this->iUndoCount];
		if(Step.bInsert)
		{
			this->RawDelete(Step.Start, Step.End);
			*pCursor = Step.Start;
		}
		else{
			TEXTPOS End;
			this->RawInsert(Step.Start, Step.pText, Step.iLength, &End);
			*pCursor = End;
		}
		this->pRedo[this->iRedoCount++] = Step; //Undo moves it, so there is always room.
	}

	this->LastMerge = MERGE_NONE;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::Redo(TEXTPOS *pCursor)
{
	if(this->iRedoCount == 0)
	{
		return false;
	}

	const uint uGroup = this->pRedo[this->iRedoCount - 1].uGroup;
	while(this->iRedoCount > 0 && this->pRedo[this->iRedoCount - 1].uGroup == uGroup)
	{
		UNDOSTEP Step = this->pRedo[--this->iRedoCount];
		if(Step.bInsert)
		{
			this->RawInsert(Step.Start, Step.pText, Step.iLength, &Step.End);
			*pCursor = Step.End;
		}
		else{
			this->RawDelete(Step.Start, Step.End);
			*pCursor = Step.Start;
		}
		this->pUndo[this->iUndoCount++] = Step;
	}

	this->LastMerge = MERGE_NONE;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int TextDocument::TakeFirstChanged(void)
{
	const int iFirst = this->iFirstChanged;
	this->iFirstChanged = 0x7FFFFFFF;
	return iFirst;
}

bool TextDocument::IsModified(void)
{
	return this->TopId() != this->uSavedId;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextDocument::SetSaved(void)
{
	this->uSavedId = this->TopId();
	this->LastMerge = MERGE_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Search:

//Compares iLength bytes, ignoring upper and lower case.
static bool SameText(const char *pA, const char *pB, int iLength)
{
	for(int iPos = 0; iPos < iLength; iPos++)
	{
		if(ToUpper(pA[iPos]) != ToUpper(pB[iPos]))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextDocument::IsWordChar(char cChar)
{
	return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z') || (cChar >= '0' && cChar <= '9') || cChar == '_'
		|| (unsigned char)cChar >= 128;
}

bool TextDocument::Matches(int iLine, int iColumn, const char *sText, int iLength, uint uFlags)
{
	const TEXTLINE *pLine = &this->pLines[iLine];
	const char *pText = pLine->pText + iColumn;
	if((uFlags & FIND_CASE) ? strncmp(pText, sText, iLength) != 0 : !SameText(pText, sText, iLength))
	{
		return false;
	}
	return !(uFlags & FIND_WORD) || ((iColumn == 0 || !IsWordChar(pText[-1])) && (iColumn + iLength == pLine->iLength || !IsWordChar(pText[iLength])));
}

bool TextDocument::Find(const char *sText, TEXTPOS From, TEXTPOS *pStart, TEXTPOS *pEnd, bool *pWrapped, uint uFlags)
{
	const int iFind = strlen(sText);
	const bool bUp = (uFlags & FIND_UP) != 0;
	*pWrapped = false;
	if(iFind == 0)
	{
		return false;
	}

	From = this->Clamp(From);
	//Every line once, and the first line a second time for the part at the other side of From.
	for(int iStep = 0; iStep <= this->iLineCount; iStep++)
	{
		const int iLine = (From.iLine + (bUp ? this->iLineCount - iStep : iStep)) % this->iLineCount;
		const int iEnd = this->pLines[iLine].iLength - iFind;	//The last place where it fits.
		int iFirst = 0;
		int iLast = iEnd;
		if(iStep == 0 || iStep == this->iLineCount)
		{
			const bool bBefore = bUp == (iStep == 0);
			const int iSplit = bUp ? From.iColumn - iFind + 1 : From.iColumn;
			iFirst = bBefore ? 0 : (iSplit > 0) ? iSplit : 0;
			iLast = (bBefore && iSplit - 1 < iEnd) ? iSplit - 1 : iEnd;
		}

		for(int iCount = 0; iCount <= iLast - iFirst; iCount++)
		{
			const int iColumn = bUp ? iLast - iCount : iFirst + iCount;
			if(this->Matches(iLine, iColumn, sText, iFind, uFlags))
			{
				pStart->iLine = iLine;
				pStart->iColumn = iColumn;
				pEnd->iLine = iLine;
				pEnd->iColumn = iColumn + iFind;
				*pWrapped = iStep > 0 && (bUp ? iLine >= From.iLine : iLine <= From.iLine);
				return true;
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

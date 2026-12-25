////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SYNTAXEDITOR_CPP_
#define _FORMS_SYNTAXEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SyntaxEditor.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "SyntaxEditor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MIN_KINDS	256		//Bytes of a line that there is room for at first.

static const uint gSyntaxColors[SYNTAX_KINDS] = {
	COLOR_TEXT,				//SYNTAX_TEXT
	COLOR_SYNTAX_KEYWORD,	//SYNTAX_KEYWORD
	COLOR_SYNTAX_STRING,	//SYNTAX_STRING
	COLOR_SYNTAX_NUMBER,	//SYNTAX_NUMBER
	COLOR_SYNTAX_COMMENT,	//SYNTAX_COMMENT
	COLOR_SYNTAX_NAME		//SYNTAX_NAME
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SyntaxEditor::SyntaxEditor(void)
{
	this->pHighlighter = NULL;
	this->pStates = NULL;
	this->iStates = 0;
	this->iStateCapacity = 0;
	this->pKinds = NULL;
	this->iKindCapacity = 0;
}

SyntaxEditor::~SyntaxEditor(void)
{
	free(this->pStates);
	free(this->pKinds);
}

void SyntaxEditor::SetHighlighter(Highlighter *pHighlighter)
{
	this->pHighlighter = pHighlighter;
	this->iStates = 0;
	this->Invalidate();
}

//The highlighter needs to know how the line before it ended, so the lines above that it has not seen since they were changed go first.
const byte *SyntaxEditor::Highlight(int iLine)
{
	if(!this->pHighlighter)
	{
		return NULL;
	}
	TextDocument *pDoc = this->Document();
	const int iChanged = pDoc->TakeFirstChanged();
	this->iStates = (iChanged < this->iStates) ? iChanged + 1 : this->iStates; //How the changed line starts is still right.
	if(iLine >= this->iStateCapacity)
	{
		const int iNew = pDoc->LineCount() + pDoc->LineCount() / 2 + 1;
		int *pNew = (int *)realloc(this->pStates, iNew * sizeof(int));
		if(!pNew)
		{
			return NULL;
		}
		this->pStates = pNew;
		this->iStateCapacity = iNew;
	}
	if(this->iStates == 0)
	{
		this->pStates[0] = 0;
		this->iStates = 1;
	}

	for(int iNext = (this->iStates - 1 < iLine) ? this->iStates - 1 : iLine; iNext <= iLine; iNext++)
	{
		const int iLength = pDoc->LineLength(iNext);
		if(iLength > this->iKindCapacity || !this->pKinds)
		{
			const int iNew = (iLength > MIN_KINDS) ? iLength + iLength / 2 : MIN_KINDS;
			byte *pNew = (byte *)realloc(this->pKinds, iNew);
			if(!pNew)
			{
				return NULL;
			}
			this->pKinds = pNew;
			this->iKindCapacity = iNew;
		}
		memset(this->pKinds, SYNTAX_TEXT, iLength);
		const int iState = this->pHighlighter->HighlightLine(pDoc->LineText(iNext), iLength, this->pStates[iNext], this->pKinds);
		if(iNext == this->iStates - 1 && iNext + 1 < this->iStateCapacity)
		{
			this->pStates[iNext + 1] = iState;
			this->iStates++;
		}
	}
	return this->pKinds;
}

void SyntaxEditor::PaintText(Painter *pPainter, int iX, int iY, const char *pText, int iLength, int iLine, int iScreenColumn)
{
	const byte *pLineKinds = this->Enabled() ? this->Highlight(iLine) : NULL;
	if(!pLineKinds)
	{
		TextEditor::PaintText(pPainter, iX, iY, pText, iLength, iLine, iScreenColumn);
		return;
	}

	//Characters next to each other of the same kind are drawn at once.
	const char *pLine = this->Document()->LineText(iLine);
	const int iBytes = this->Document()->LineLength(iLine);
	const int iEnd = iScreenColumn + iLength;
	int iStart = iScreenColumn;
	int iKind = SYNTAX_TEXT;
	int iScreen = 0;
	for(int iByte = 0; iByte < iBytes && iScreen < iEnd; iByte++)
	{
		if(pLineKinds[iByte] != iKind)
		{
			if(iScreen > iStart)
			{
				pPainter->DrawText(this->DrawFont(), iX + (iStart - iScreenColumn) * this->CharWidth(), iY, pText + iStart - iScreenColumn, gSyntaxColors[iKind], iScreen - iStart);
				iStart = iScreen;
			}
			iKind = pLineKinds[iByte];
		}
		iScreen += (pLine[iByte] == '\t') ? TEXTEDITOR_TAB_SIZE - iScreen % TEXTEDITOR_TAB_SIZE : 1;
	}
	if(iEnd > iStart)
	{
		pPainter->DrawText(this->DrawFont(), iX + (iStart - iScreenColumn) * this->CharWidth(), iY, pText + iStart - iScreenColumn, gSyntaxColors[iKind], iEnd - iStart);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

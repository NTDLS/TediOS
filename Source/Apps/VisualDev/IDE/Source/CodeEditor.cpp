////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_CODEEDITOR_CPP_
#define _VISUALDEV_CODEEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeEditor, see CodeEditor.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/Application/API.h"

#include "CodeEditor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsBlank(char cChar)
{
	return cChar == ' ' || cChar == '\t';
}

CodeEditor::CodeEditor(void)
{
	this->SetMarks(true);
}

String CodeEditor::LineText(ScintillaEditor *pEditor, int iLine)
{
	const long iStart = pEditor->Send(SCI_POSITIONFROMLINE, iLine);
	const long iLength = pEditor->Send(SCI_GETLINEENDPOSITION, iLine) - iStart;
	const char *pText = (iLength > 0) ? (const char *)pEditor->Send(SCI_GETRANGEPOINTER, iStart, iLength) : NULL;
	return pText ? String(pText, (uint)iLength) : String();
}

void CodeEditor::GoToPlace(int iLine, int iColumn)
{
	const long iPosition = this->Send(SCI_POSITIONFROMLINE, iLine) + iColumn;
	const long iEnd = this->Send(SCI_GETLINEENDPOSITION, iLine);
	this->GoToLine(iLine);
	this->Send(SCI_GOTOPOS, (iPosition < iEnd) ? iPosition : iEnd);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Blocks.

//Braces in strings and comments do not count: Scintilla only looks at those with the same style.
long CodeEditor::FindMatchingBrace(long iBrace)
{
	const long iStyled = this->Send(SCI_GETENDSTYLED);
	if(iStyled <= iBrace || iStyled < this->Length())
	{
		//What was not displayed yet has no styles. The other one of a "}" is before it.
		const bool bBefore = IndexOf(")}]", (char)this->Send(SCI_GETCHARAT, iBrace)) >= 0;
		this->Send(SCI_COLOURISE, iStyled, bBefore ? iBrace + 1 : -1L);
	}
	return this->Send(SCI_BRACEMATCH, iBrace, 0);
}

bool CodeEditor::GoToMatchingBrace(void)
{
	const long iCursor = this->CursorPosition();
	long iOther = this->FindMatchingBrace(iCursor);
	if(iOther < 0 && iCursor > 0)
	{
		iOther = this->FindMatchingBrace(iCursor - 1);
	}
	if(iOther >= 0)
	{
		this->Select(iOther, iOther);
	}
	return iOther >= 0;
}

//One tab more after a "{".
void CodeEditor::IndentLine(long iPosition, char *sText, int *pLength, int iSize)
{
	do
	{
		iPosition--;
	} while(iPosition >= 0 && IsBlank((char)this->Send(SCI_GETCHARAT, iPosition)));
	if(iPosition >= 0 && this->Send(SCI_GETCHARAT, iPosition) == '{' && *pLength < iSize)
	{
		sText[(*pLength)++] = '\t';
	}
}

//The first one in its line gets the indentation of the line with its "{".
bool CodeEditor::TypeClosingBrace(void)
{
	if(this->HasSelection() || this->ReadOnly() || this->Overwrite() || this->Send(SCI_GETSELECTIONS) > 1)
	{
		return false;
	}
	const int iLine = this->CursorLine();
	const long iStart = this->Send(SCI_POSITIONFROMLINE, iLine);
	const long iCursor = this->CursorPosition();
	const String Before = LineText(this, iLine).Start((uint)(iCursor - iStart));
	for(uint uChar = 0; uChar < Before.Length(); uChar++)
	{
		if(!IsBlank(Before.Text()[uChar]))
		{
			return false;
		}
	}
	this->Send(SCI_BEGINUNDOACTION);
	this->InsertText("}"); //It must be there to look for the other one.
	const long iOpen = this->FindMatchingBrace(iCursor);
	const int iOpenLine = (iOpen >= 0) ? (int)this->Send(SCI_LINEFROMPOSITION, iOpen) : iLine;
	if(iOpenLine < iLine)
	{
		const String Open = LineText(this, iOpenLine);
		uint uIndent = 0;
		while(IsBlank(Open.Text()[uIndent]))
		{
			uIndent++;
		}
		const String Indent = Open.Start(uIndent);
		if(!Before.Is(Indent.Text()))
		{
			this->Send(SCI_SETSEL, iStart, iCursor + 1);
			this->InsertText((Indent + "}").Text());
		}
	}
	this->Send(SCI_ENDUNDOACTION);
	return true;
}

bool CodeEditor::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->cCharacter == '}' && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) && this->TypeClosingBrace())
	{
		return true;
	}
	return ScintillaEditor::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Words.

//The word that ends or starts at the column, or goes through it.
static void FindWord(const char *pText, int iColumn, int *pStart, int *pEnd)
{
	*pStart = *pEnd = iColumn;
	while(*pStart > 0 && TextDocument::IsWordChar(pText[*pStart - 1]))
	{
		(*pStart)--;
	}
	while(pText[*pEnd] && TextDocument::IsWordChar(pText[*pEnd]))
	{
		(*pEnd)++;
	}
}

String CodeEditor::WordAtCursor(void)
{
	if(this->HasSelection())
	{
		char *sSelected = this->SelectedText();
		const String Selected(sSelected ? sSelected : "");
		free(sSelected);
		return (IndexOf(Selected.Text(), '\n') < 0) ? Selected : String();
	}
	const int iLine = this->CursorLine();
	const String Line = LineText(this, iLine);
	int iStart;
	int iEnd;
	FindWord(Line.Text(), (int)(this->CursorPosition() - this->Send(SCI_POSITIONFROMLINE, iLine)), &iStart, &iEnd);
	return String(Line.Text() + iStart, (uint)(iEnd - iStart));
}

bool CodeEditor::IncludeAtCursor(String *pName, bool *pSystem)
{
	const String Line = LineText(this, this->CursorLine());
	const char *sText = Line.Text();
	while(IsBlank(*sText))
	{
		sText++;
	}
	if(*sText++ != '#')
	{
		return false;
	}
	while(IsBlank(*sText))
	{
		sText++;
	}
	if(strncmp(sText, "include", 7) != 0)
	{
		return false;
	}
	for(sText += 7; IsBlank(*sText); sText++)
	{
	}
	*pSystem = *sText == '<';
	if(*sText != '<' && *sText != '"')
	{
		return false;
	}
	const int iEnd = IndexOf(sText + 1, (*sText == '<') ? '>' : '"');
	if(iEnd <= 0)
	{
		return false;
	}
	*pName = String();
	for(int iChar = 1; iChar <= iEnd; iChar++)
	{
		*pName += (sText[iChar] == '/') ? '\\' : sText[iChar];
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String CodeEditor::ExpressionAtCursor(void)
{
	const String Word = this->WordAtCursor();
	if(Word.IsEmpty() || this->HasSelection())
	{
		return Word;
	}
	const int iLine = this->CursorLine();
	const String Line = LineText(this, iLine);
	const char *pText = Line.Text();
	int iStart;
	int iEnd;
	FindWord(pText, (int)(this->CursorPosition() - this->Send(SCI_POSITIONFROMLINE, iLine)), &iStart, &iEnd);
	for(;;)
	{
		int iAt = iStart;
		if(iAt >= 2 && ((pText[iAt - 2] == '-' && pText[iAt - 1] == '>') || (pText[iAt - 2] == ':' && pText[iAt - 1] == ':')))
		{
			iAt -= 2;
		}
		else if(iAt >= 1 && pText[iAt - 1] == '.')
		{
			iAt--;
		}
		else{
			break;
		}
		//An index belongs to the word before it.
		if(iAt > 0 && pText[iAt - 1] == ']')
		{
			int iOpen = 0;
			do
			{
				iAt--;
				iOpen += (pText[iAt] == ']') ? 1 : (pText[iAt] == '[') ? -1 : 0;
			} while(iAt > 0 && iOpen > 0);
		}
		int iWord = iAt;
		while(iWord > 0 && TextDocument::IsWordChar(pText[iWord - 1]))
		{
			iWord--;
		}
		if(iWord == iAt)
		{
			break; //Something else, like the result of a function.
		}
		iStart = iWord;
	}
	return String(pText + iStart, iEnd - iStart);
}

void CodeEditor::ToggleBookmark(void)
{
	const int iLine = this->CursorLine();
	this->SetMark(iLine, this->Mark(iLine) ^ LINEMARK_BOOKMARK);
}

bool CodeEditor::GoToBookmark(bool bForward)
{
	const int iLine = this->CursorLine();
	int iFound = (bForward || iLine > 0) ? this->FindMark(iLine + (bForward ? 1 : -1), LINEMARK_BOOKMARK, bForward) : -1;
	if(iFound < 0)
	{
		iFound = this->FindMark(bForward ? 0 : this->LineCount() - 1, LINEMARK_BOOKMARK, bForward);
	}
	if(iFound >= 0)
	{
		this->GoToLine(iFound);
	}
	return iFound >= 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

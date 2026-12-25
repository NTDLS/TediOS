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

static TEXTPOS PositionOf(int iLine, int iColumn)
{
	TEXTPOS Pos;
	Pos.iLine = iLine;
	Pos.iColumn = iColumn;
	return Pos;
}

CodeEditor::CodeEditor(void)
{
	this->SetMarks(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Blocks.

//Braces in strings and comments do not count.
bool CodeEditor::FindMatchingBrace(TEXTPOS From, TEXTPOS *pOut)
{
	static const char sPairs[] = "(){}[]";
	TextDocument *pDoc = this->Document();
	if(From.iColumn >= pDoc->LineLength(From.iLine))
	{
		return false;
	}
	const char cFrom = pDoc->LineText(From.iLine)[From.iColumn];
	const int iPair = cFrom ? IndexOf(sPairs, cFrom) : -1;
	if(iPair < 0)
	{
		return false;
	}
	const int iStep = (iPair % 2 == 0) ? 1 : -1;
	const char cTo = sPairs[iPair + iStep];
	int iDepth = 0;
	int iColumn = From.iColumn;
	for(int iLine = From.iLine; iLine >= 0 && iLine < pDoc->LineCount(); )
	{
		const char *pText = pDoc->LineText(iLine);
		const int iLength = pDoc->LineLength(iLine);
		const byte *pKinds = iLength ? this->Highlight(iLine) : NULL;
		for(; iColumn >= 0 && iColumn < iLength; iColumn += iStep)
		{
			if((pText[iColumn] != cFrom && pText[iColumn] != cTo) || (pKinds && (pKinds[iColumn] == SYNTAX_STRING || pKinds[iColumn] == SYNTAX_COMMENT)))
			{
				continue;
			}
			iDepth += (pText[iColumn] == cFrom) ? 1 : -1;
			if(iDepth <= 0)
			{
				*pOut = PositionOf(iLine, iColumn);
				return iDepth == 0 && pText[iColumn] == cTo;
			}
		}
		iLine += iStep;
		iColumn = (iStep > 0 || iLine < 0) ? 0 : pDoc->LineLength(iLine) - 1;
	}
	return false;
}

bool CodeEditor::GoToMatchingBrace(void)
{
	TEXTPOS From = this->CursorPosition();
	TEXTPOS To;
	bool bFound = this->FindMatchingBrace(From, &To);
	if(!bFound && From.iColumn > 0)
	{
		From.iColumn--;
		bFound = this->FindMatchingBrace(From, &To);
	}
	if(bFound)
	{
		this->Select(To, To);
	}
	return bFound;
}

//One tab more after a "{".
void CodeEditor::IndentLine(char *sText, int *pLength, int iSize)
{
	const TEXTPOS Cursor = this->CursorPosition();
	const char *pText = this->Document()->LineText(Cursor.iLine);
	int iLast = Cursor.iColumn - 1;
	while(iLast >= 0 && IsBlank(pText[iLast]))
	{
		iLast--;
	}
	if(iLast >= 0 && pText[iLast] == '{' && *pLength < iSize)
	{
		sText[(*pLength)++] = '\t';
	}
}

//The first one in its line gets the indentation of the line with its "{".
bool CodeEditor::TypeClosingBrace(void)
{
	const TEXTPOS Cursor = this->CursorPosition();
	TextDocument *pDoc = this->Document();
	const char *pText = pDoc->LineText(Cursor.iLine);
	for(int iChar = 0; iChar < Cursor.iColumn; iChar++)
	{
		if(!IsBlank(pText[iChar]))
		{
			return false;
		}
	}
	if(this->HasSelection() || this->ReadOnly() || this->Overwrite())
	{
		return false;
	}
	this->InsertText("}"); //It must be there to look for the other one.
	TEXTPOS Open;
	if(this->FindMatchingBrace(Cursor, &Open) && Open.iLine < Cursor.iLine)
	{
		pText = pDoc->LineText(Open.iLine);
		int iIndent = 0;
		while(iIndent < Open.iColumn && IsBlank(pText[iIndent]))
		{
			iIndent++;
		}
		const String Text = String(pText, iIndent) + "}";
		if(iIndent != Cursor.iColumn || strncmp(pText, pDoc->LineText(Cursor.iLine), iIndent) != 0)
		{
			this->Select(PositionOf(Cursor.iLine, 0), PositionOf(Cursor.iLine, Cursor.iColumn + 1));
			this->InsertText(Text.Text());
		}
	}
	return true;
}

bool CodeEditor::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->cCharacter == '}' && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) && this->TypeClosingBrace())
	{
		return true;
	}
	return SyntaxEditor::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Lines and words.

void CodeEditor::SelectLine(void)
{
	const int iLine = this->CursorPosition().iLine;
	TextDocument *pDoc = this->Document();
	if(iLine + 1 < pDoc->LineCount())
	{
		this->Select(PositionOf(iLine, 0), PositionOf(iLine + 1, 0));
	}
	else{
		this->Select(PositionOf(iLine, 0), PositionOf(iLine, pDoc->LineLength(iLine)));
	}
}

void CodeEditor::CutLine(void)
{
	this->SelectLine();
	this->Cut();
}

void CodeEditor::DeleteLine(void)
{
	this->SelectLine();
	if(this->HasSelection())
	{
		this->Delete();
	}
}

void CodeEditor::ChangeCase(bool bUpper)
{
	int iLength;
	char *sText = this->ReadOnly() ? NULL : this->SelectedText(&iLength);
	if(!sText)
	{
		return;
	}
	for(int iChar = 0; iChar < iLength; iChar++)
	{
		const char cChar = sText[iChar];
		sText[iChar] = (bUpper && cChar >= 'a' && cChar <= 'z') ? cChar - 32 : (!bUpper && cChar >= 'A' && cChar <= 'Z') ? cChar + 32 : cChar;
	}
	const TEXTPOS Start = this->SelectionStart();
	this->InsertText(sText);
	this->Select(Start, this->CursorPosition());
	free(sText);
}

String CodeEditor::WordAtCursor(void)
{
	int iLength;
	char *sSelected = this->SelectedText(&iLength);
	if(sSelected)
	{
		const String Selected(sSelected);
		free(sSelected);
		return (IndexOf(Selected.Text(), '\n') < 0) ? Selected : String();
	}
	const TEXTPOS Cursor = this->CursorPosition();
	const char *pText = this->Document()->LineText(Cursor.iLine);
	int iStart = Cursor.iColumn;
	int iEnd = Cursor.iColumn;
	while(iStart > 0 && TextDocument::IsWordChar(pText[iStart - 1]))
	{
		iStart--;
	}
	while(iEnd < this->Document()->LineLength(Cursor.iLine) && TextDocument::IsWordChar(pText[iEnd]))
	{
		iEnd++;
	}
	return (iEnd > iStart) ? String(pText + iStart, iEnd - iStart) : String();
}

bool CodeEditor::IncludeAtCursor(String *pName, bool *pSystem)
{
	const int iLine = this->CursorPosition().iLine;
	const String Line(this->Document()->LineText(iLine), this->Document()->LineLength(iLine));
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
	const TEXTPOS Cursor = this->CursorPosition();
	const char *pText = this->Document()->LineText(Cursor.iLine);
	int iStart = Cursor.iColumn;
	int iEnd = Cursor.iColumn;
	while(iStart > 0 && TextDocument::IsWordChar(pText[iStart - 1]))
	{
		iStart--;
	}
	while(iEnd < this->Document()->LineLength(Cursor.iLine) && TextDocument::IsWordChar(pText[iEnd]))
	{
		iEnd++;
	}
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
	const int iLine = this->CursorPosition().iLine;
	this->SetMark(iLine, this->Mark(iLine) ^ TEXTMARK_BOOKMARK);
}

bool CodeEditor::GoToBookmark(bool bForward)
{
	const int iCount = this->Document()->LineCount();
	const int iFrom = this->CursorPosition().iLine;
	for(int iStep = 1; iStep <= iCount; iStep++)
	{
		const int iLine = (iFrom + (bForward ? iStep : iCount - iStep)) % iCount;
		if(this->Mark(iLine) & TEXTMARK_BOOKMARK)
		{
			this->GoToLine(iLine + 1);
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

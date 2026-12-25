////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTEDITOR_CPP_
#define _FORMS_TEXTEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextEditor, see TextEditor.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API/Clipboard.h"
#include "TextEditor.h"
#include "Form.h"
#include "MessageBox.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXT_MARGIN			4		//Pixels between the gutter or the left edge and the text.
#define MARKS_WIDTH			18		//Of the marks, in the gutter.
#define BAR_WIDTH			4		//Of a bookmark, an error or a warning. The others are at the right of it.
#define MAX_VISIBLE			512		//Screen columns drawn on one line.
#define COLOR_GUTTER		COLOR_FACE

//What the last key did.
#define LASTEDIT_OTHER		0
#define LASTEDIT_TYPE		1
#define LASTEDIT_BACKSPACE	2
#define LASTEDIT_DELETE		3

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsSpace(char cChar)
{
	return cChar == ' ' || cChar == '\t';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextEditor::TextEditor(void)
	: VBar(true), HBar(false)
{
	this->Doc.Initialize();
	this->bMarks = false;
	this->iClickedLine = 0;
	this->iGutterWidth = 0;
	this->iRows = 1;
	this->iColumns = 1;
	this->iTopLine = 0;
	this->iLeftColumn = 0;
	this->iLongest = 0;
	this->bRecount = true;
	this->Cursor.iLine = this->Cursor.iColumn = 0;
	this->Anchor = this->Cursor;
	this->iWantedColumn = 0;
	this->iLastEdit = LASTEDIT_OTHER;
	this->pFont = NULL;
	this->UseFont();
	this->bReadOnly = false;
	this->bOverwrite = false;
	this->bLineNumbers = false;
	this->bDragging = false;
	this->pEditMenu = NULL;
	this->iWidth = 320;
	this->iHeight = 200;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
	this->VBar.Scroll.Add(this, &TextEditor::OnScroll);
	this->HBar.Scroll.Add(this, &TextEditor::OnScroll);
	Control::Add(&this->VBar);
	Control::Add(&this->HBar);
	this->Layout();
}

TextEditor::~TextEditor(void)
{
	this->Doc.Destroy();
	delete this->pEditMenu;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextEditor::LoadText(const char *pText, int iLength)
{
	const bool bOK = this->Doc.SetText(pText, iLength);
	if(!bOK)
	{
		this->Doc.SetText("", 0);
	}
	this->iTopLine = 0;
	this->iLeftColumn = 0;
	this->bRecount = true;
	TEXTPOS Start;
	Start.iLine = Start.iColumn = 0;
	this->MoveCursor(Start, false);
	this->AfterChange(true);
	return bOK;
}

void TextEditor::SetSaved(void)
{
	this->Doc.SetSaved();
	this->Changed.Raise(this);
}

void TextEditor::SelectAll(void)
{
	TEXTPOS Start;
	TEXTPOS End;
	Start.iLine = Start.iColumn = 0;
	End.iLine = this->Doc.LineCount() - 1;
	End.iColumn = this->Doc.LineLength(End.iLine);
	this->MoveCursor(Start, false);
	this->MoveCursor(End, true);
}

TEXTPOS TextEditor::SelectionStart(void)
{
	TEXTPOS Start;
	TEXTPOS End;
	this->GetSelection(&Start, &End);
	return Start;
}

void TextEditor::Select(TEXTPOS Start, TEXTPOS End)
{
	this->MoveCursor(Start, false);
	this->MoveCursor(End, true);
}

char *TextEditor::SelectedText(int *pLength)
{
	TEXTPOS Start;
	TEXTPOS End;
	this->GetSelection(&Start, &End);
	char *pText = this->HasSelection() ? this->Doc.GetText(Start, End, pLength) : NULL;
	char *pEnded = pText ? (char *)realloc(pText, *pLength + 1) : NULL;
	if(!pEnded)
	{
		free(pText);
		return NULL;
	}
	pEnded[*pLength] = '\0';
	return pEnded;
}

void TextEditor::GoToLine(int iLine)
{
	TEXTPOS Pos;
	Pos.iLine = iLine - 1;
	Pos.iColumn = 0;
	this->MoveCursor(Pos, false);
	this->ScrollTo(this->Cursor.iLine - this->iRows / 2, 0); //In the middle, where it is easy to find.
}

void TextEditor::SetOverwrite(bool bOverwrite)
{
	this->bOverwrite = bOverwrite;
	this->Invalidate();
	this->CursorMoved.Raise(this);
}

bool TextEditor::SetFont(const Font *pFont)
{
	if(pFont && !pFont->IsFixedWidth())
	{
		return false;
	}
	this->pFont = pFont;
	this->OnFontChanged();
	return true;
}

//Its own font, or the one of the user.
void TextEditor::UseFont(void)
{
	this->pDrawFont = this->pFont ? this->pFont : Painter::FixedFont();
	this->iCharWidth = this->pDrawFont ? this->pDrawFont->CharWidth(' ') : CHAR_WIDTH;
	this->iLineHeight = this->pDrawFont ? this->pDrawFont->Height() : LINE_HEIGHT;
}

void TextEditor::OnFontChanged(void)
{
	this->UseFont();
	this->Layout();
	this->ScrollToCursor();
	Control::OnFontChanged();
}

void TextEditor::SetLineNumbers(bool bShow)
{
	this->bLineNumbers = bShow;
	this->Layout();
	this->ScrollToCursor();
	this->Invalidate();
}

void TextEditor::SetMarks(bool bShow)
{
	this->bMarks = bShow;
	this->Layout();
	this->ScrollToCursor();
	this->Invalidate();
}

void TextEditor::SetMark(int iLine, uint uMark)
{
	if(iLine >= 0 && iLine < this->Doc.LineCount())
	{
		this->Doc.SetLineMark(iLine, uMark);
		this->Invalidate();
	}
}

void TextEditor::ClearMarks(uint uMarks)
{
	for(int iLine = 0; iLine < this->Doc.LineCount(); iLine++)
	{
		this->Doc.SetLineMark(iLine, this->Doc.LineMark(iLine) & ~uMarks);
	}
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The layout: the gutter, the text and the scroll bars, which are always there.

void TextEditor::Layout(void)
{
	if(this->bRecount)
	{
		this->iLongest = 0;
		for(int iLine = 0; iLine < this->Doc.LineCount(); iLine++)
		{
			this->iLongest = (this->Doc.LineLength(iLine) > this->iLongest) ? this->Doc.LineLength(iLine) : this->iLongest;
		}
		this->bRecount = false;
	}
	else if(this->Doc.LineLength(this->Cursor.iLine) > this->iLongest)
	{
		this->iLongest = this->Doc.LineLength(this->Cursor.iLine);
	}

	this->iGutterWidth = this->bMarks ? MARKS_WIDTH : 0;
	if(this->bLineNumbers)
	{
		int iDigits = 1;
		for(int iCount = this->Doc.LineCount(); iCount >= 10; iCount /= 10)
		{
			iDigits++;
		}
		this->iGutterWidth += ((iDigits < 3) ? 3 : iDigits) * this->iCharWidth + 2 * TEXT_MARGIN;
	}

	const int iInsideWidth = this->iWidth - 2 - SCROLLBAR_SIZE;
	const int iInsideHeight = this->iHeight - 2 - SCROLLBAR_SIZE;
	this->rText = Rect(1 + this->iGutterWidth + TEXT_MARGIN, 1, iInsideWidth - this->iGutterWidth - TEXT_MARGIN, iInsideHeight);
	this->iRows = (this->rText.iHeight > this->iLineHeight) ? this->rText.iHeight / this->iLineHeight : 1;
	this->iColumns = (this->rText.iWidth > this->iCharWidth) ? this->rText.iWidth / this->iCharWidth : 1;

	this->VBar.SetBounds(this->iWidth - 1 - SCROLLBAR_SIZE, 1, SCROLLBAR_SIZE, iInsideHeight);
	this->VBar.SetRange(this->Doc.LineCount(), this->iRows);
	this->VBar.SetValue(this->iTopLine);
	this->HBar.SetBounds(1, this->iHeight - 1 - SCROLLBAR_SIZE, iInsideWidth, SCROLLBAR_SIZE);
	this->HBar.SetRange(this->iLongest + 1, this->iColumns);
	this->HBar.SetValue(this->iLeftColumn);
}

void TextEditor::OnResize(void)
{
	this->Layout();
	this->ScrollTo(this->iTopLine, this->iLeftColumn);
	Control::OnResize();
}

void TextEditor::OnScroll(Component *pSender)
{
	this->iTopLine = this->VBar.Value();
	this->iLeftColumn = this->HBar.Value();
	this->Invalidate();
}

void TextEditor::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void TextEditor::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing:

void TextEditor::OnPaint(Painter *pPainter)
{
	const bool bFocused = this->ShowsFocus();
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->Enabled() ? COLOR_CONTENT : COLOR_FACE);
	if(this->iGutterWidth)
	{
		pPainter->FillRect(1, 1, this->iGutterWidth, this->rText.iHeight, COLOR_GUTTER);
	}
	//The corner between the scroll bars.
	pPainter->FillRect(this->iWidth - 1 - SCROLLBAR_SIZE, this->iHeight - 1 - SCROLLBAR_SIZE, SCROLLBAR_SIZE, SCROLLBAR_SIZE,
		COLOR_FACE);

	TEXTPOS SelStart;
	TEXTPOS SelEnd;
	this->GetSelection(&SelStart, &SelEnd);
	for(int iRow = 0; iRow < this->iRows && this->iTopLine + iRow < this->Doc.LineCount(); iRow++)
	{
		this->PaintLine(pPainter, iRow, this->iTopLine + iRow, SelStart, SelEnd);
	}

	//The cursor: a bar between characters, or a block in overwrite mode.
	const int iRow = this->Cursor.iLine - this->iTopLine;
	const int iColumn = this->ScreenColumn(this->Cursor.iLine, this->Cursor.iColumn) - this->iLeftColumn;
	if(bFocused && iRow >= 0 && iRow < this->iRows && iColumn >= 0 && iColumn < this->iColumns)
	{
		const int iX = this->rText.iX + iColumn * this->iCharWidth;
		const int iY = this->rText.iY + iRow * this->iLineHeight;
		if(this->bOverwrite)
		{
			pPainter->DrawRect(iX, iY, this->iCharWidth, this->iLineHeight, COLOR_TEXT);
		}
		else{
			pPainter->FillRect(iX, iY, 2, this->iLineHeight, COLOR_TEXT);
		}
	}

	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
}

void TextEditor::PaintLine(Painter *pPainter, int iRow, int iLine, TEXTPOS SelStart, TEXTPOS SelEnd)
{
	const int iY = this->rText.iY + iRow * this->iLineHeight;
	const bool bSelection = this->HasSelection();
	if(!bSelection && iLine == this->Cursor.iLine && this->ShowsFocus())
	{
		pPainter->FillRect(this->rText.iX - TEXT_MARGIN, iY, this->rText.iWidth + TEXT_MARGIN, this->iLineHeight, COLOR_CURRENT_LINE);
	}

	const uint uMark = this->bMarks ? this->Doc.LineMark(iLine) : 0;
	if(uMark & (TEXTMARK_CURRENT | TEXTMARK_CALLER))
	{
		pPainter->FillRect(this->rText.iX - TEXT_MARGIN, iY, this->rText.iWidth + TEXT_MARGIN, this->iLineHeight,
			(uMark & TEXTMARK_CURRENT) ? COLOR_STOPPED_LINE : COLOR_CALLER_LINE);
	}
	const uint uBars = uMark & (TEXTMARK_BOOKMARK | TEXTMARK_ERROR | TEXTMARK_WARNING);
	if(uBars)
	{
		const uint uColor = (uMark & TEXTMARK_ERROR) ? COLOR_MARK_ERROR : (uMark & TEXTMARK_WARNING) ? COLOR_MARK_WARNING : COLOR_MARK_BOOKMARK;
		pPainter->FillRect(2, iY + 1, BAR_WIDTH, this->iLineHeight - 2, uColor);
		if((uBars & TEXTMARK_BOOKMARK) && uBars != TEXTMARK_BOOKMARK)
		{
			pPainter->FillRect(2, iY + 1, BAR_WIDTH, this->iLineHeight / 2 - 1, COLOR_MARK_BOOKMARK); //Both.
		}
	}
	const int iMarkX = 1 + BAR_WIDTH + (MARKS_WIDTH - BAR_WIDTH) / 2;
	const int iMarkY = iY + this->iLineHeight / 2;
	if(uMark & TEXTMARK_BREAKPOINT)
	{
		pPainter->FillCircle(iMarkX, iMarkY, 6, COLOR_MARK_BREAKPOINT);
	}
	if(uMark & (TEXTMARK_CURRENT | TEXTMARK_CALLER))
	{
		pPainter->FillTriangle(iMarkX - 3, iMarkY - 4, iMarkX - 3, iMarkY + 4, iMarkX + 4, iMarkY,
			(uMark & TEXTMARK_CURRENT) ? COLOR_MARK_CURRENT : COLOR_MARK_CALLER);
	}
	if(this->bLineNumbers)
	{
		char sNumber[16];
		snprintf(sNumber, sizeof(sNumber), "%d", iLine + 1);
		const int iX = 1 + this->iGutterWidth - TEXT_MARGIN - (int)strlen(sNumber) * this->iCharWidth;
		pPainter->DrawText(this->pDrawFont, iX, iY, sNumber, (iLine == this->Cursor.iLine) ? COLOR_TEXT : COLOR_GRAY_TEXT);
	}

	//The visible part of the line, with the tabs as spaces.
	char sVisible[MAX_VISIBLE + 1];
	const int iVisible = (this->iColumns < MAX_VISIBLE) ? this->iColumns : MAX_VISIBLE;
	const char *pText = this->Doc.LineText(iLine);
	const int iLength = this->Doc.LineLength(iLine);
	int iCount = 0;
	int iScreen = 0;
	for(int iByte = 0; iByte < iLength && iScreen < this->iLeftColumn + iVisible; iByte++)
	{
		const char cChar = pText[iByte];
		const int iCells = (cChar == '\t') ? TEXTEDITOR_TAB_SIZE - iScreen % TEXTEDITOR_TAB_SIZE : 1;
		for(int iCell = 0; iCell < iCells; iCell++, iScreen++)
		{
			if(iScreen >= this->iLeftColumn && iScreen < this->iLeftColumn + iVisible)
			{
				sVisible[iCount++] = (cChar == '\t' || (unsigned char)cChar < 32) ? ' ' : cChar;
			}
		}
	}
	sVisible[iCount] = '\0';

	//The selected screen columns of this line. A selected line break is one more column.
	int iSelFrom = 0;
	int iSelTo = 0;
	if(bSelection && iLine >= SelStart.iLine && iLine <= SelEnd.iLine)
	{
		iSelFrom = (iLine == SelStart.iLine) ? this->ScreenColumn(iLine, SelStart.iColumn) : 0;
		iSelTo = (iLine == SelEnd.iLine) ? this->ScreenColumn(iLine, SelEnd.iColumn) : this->ScreenColumn(iLine, iLength) + 1;
		iSelFrom -= this->iLeftColumn;
		iSelTo -= this->iLeftColumn;
		iSelFrom = (iSelFrom < 0) ? 0 : (iSelFrom > iVisible) ? iVisible : iSelFrom;
		iSelTo = (iSelTo < 0) ? 0 : (iSelTo > iVisible) ? iVisible : iSelTo;
	}

	if(iSelTo <= iSelFrom)
	{
		this->PaintText(pPainter, this->rText.iX, iY, sVisible, iCount, iLine, this->iLeftColumn);
		return;
	}
	const bool bFocused = this->ShowsFocus();
	pPainter->FillRect(this->rText.iX + iSelFrom * this->iCharWidth, iY, (iSelTo - iSelFrom) * this->iCharWidth, this->iLineHeight,
		bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
	const int iBefore = (iSelFrom < iCount) ? iSelFrom : iCount;
	const int iSelected = ((iSelTo < iCount) ? iSelTo : iCount) - iBefore;
	if(iBefore > 0)
	{
		this->PaintText(pPainter, this->rText.iX, iY, sVisible, iBefore, iLine, this->iLeftColumn);
	}
	if(iSelected > 0 && bFocused)
	{
		pPainter->DrawText(this->pDrawFont, this->rText.iX + iBefore * this->iCharWidth, iY, sVisible + iBefore, COLOR_SELECT_TEXT, iSelected);
	}
	else if(iSelected > 0)
	{
		this->PaintText(pPainter, this->rText.iX + iBefore * this->iCharWidth, iY, sVisible + iBefore, iSelected, iLine, this->iLeftColumn + iBefore);
	}
	if(iBefore + iSelected < iCount)
	{
		const int iAfter = iBefore + iSelected;
		this->PaintText(pPainter, this->rText.iX + iAfter * this->iCharWidth, iY, sVisible + iAfter, iCount - iAfter, iLine, this->iLeftColumn + iAfter);
	}
}

void TextEditor::PaintText(Painter *pPainter, int iX, int iY, const char *pText, int iLength, int iLine, int iScreenColumn)
{
	pPainter->DrawText(this->pDrawFont, iX, iY, pText, this->Enabled() ? COLOR_TEXT : COLOR_GRAY_TEXT, iLength);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Positions:

int TextEditor::ScreenColumn(int iLine, int iColumn)
{
	const char *pText = this->Doc.LineText(iLine);
	int iScreen = 0;
	for(int iByte = 0; iByte < iColumn && iByte < this->Doc.LineLength(iLine); iByte++)
	{
		iScreen += (pText[iByte] == '\t') ? TEXTEDITOR_TAB_SIZE - iScreen % TEXTEDITOR_TAB_SIZE : 1;
	}
	return iScreen;
}

int TextEditor::ColumnAt(int iLine, int iScreenColumn)
{
	const char *pText = this->Doc.LineText(iLine);
	const int iLength = this->Doc.LineLength(iLine);
	int iScreen = 0;
	for(int iByte = 0; iByte < iLength; iByte++)
	{
		const int iCells = (pText[iByte] == '\t') ? TEXTEDITOR_TAB_SIZE - iScreen % TEXTEDITOR_TAB_SIZE : 1;
		if(iScreen + iCells > iScreenColumn)
		{
			//In the second half of a tab, the position after it is closer.
			return (iCells > 1 && (iScreenColumn - iScreen) * 2 >= iCells) ? iByte + 1 : iByte;
		}
		iScreen += iCells;
	}
	return iLength;
}

TEXTPOS TextEditor::PositionAt(int iX, int iY)
{
	TEXTPOS Pos;
	const int iOffset = iY - this->rText.iY;
	//Rounds down for pixels above the text too, so that dragging above it scrolls up.
	Pos.iLine = this->iTopLine + ((iOffset >= 0) ? iOffset / this->iLineHeight : -1 - (-iOffset - 1) / this->iLineHeight);
	Pos.iColumn = 0;
	Pos = this->Doc.Clamp(Pos);

	const int iPixels = iX - this->rText.iX + this->iCharWidth / 2; //To the closest point between two characters.
	const int iScreen = this->iLeftColumn + ((iPixels > 0) ? iPixels / this->iCharWidth : -1);
	Pos.iColumn = (iScreen < 0) ? 0 : this->ColumnAt(Pos.iLine, iScreen);
	return Pos;
}

void TextEditor::GetSelection(TEXTPOS *pStart, TEXTPOS *pEnd)
{
	const bool bForward = TextDocument::Compare(this->Anchor, this->Cursor) <= 0;
	*pStart = bForward ? this->Anchor : this->Cursor;
	*pEnd = bForward ? this->Cursor : this->Anchor;
}

void TextEditor::MoveCursor(TEXTPOS To, bool bExtend, bool bKeepWanted)
{
	this->Cursor = this->Doc.Clamp(To);
	if(!bExtend)
	{
		this->Anchor = this->Cursor;
	}
	if(!bKeepWanted)
	{
		this->iWantedColumn = this->ScreenColumn(this->Cursor.iLine, this->Cursor.iColumn);
	}
	this->iLastEdit = LASTEDIT_OTHER;
	this->ScrollToCursor();
	this->Invalidate();
	this->CursorMoved.Raise(this);
}

void TextEditor::ScrollToCursor(void)
{
	this->Layout(); //The gutter can have become wider.

	int iTop = this->iTopLine;
	if(this->Cursor.iLine < iTop)
	{
		iTop = this->Cursor.iLine;
	}
	else if(this->Cursor.iLine >= iTop + this->iRows)
	{
		iTop = this->Cursor.iLine - this->iRows + 1;
	}

	//Sideways it jumps a bit further, so that typing at the edge does not scroll at every key.
	const int iJump = this->iColumns / 4;
	const int iScreen = this->ScreenColumn(this->Cursor.iLine, this->Cursor.iColumn);
	int iLeft = this->iLeftColumn;
	if(iScreen < iLeft)
	{
		iLeft = iScreen - iJump;
	}
	else if(iScreen >= iLeft + this->iColumns)
	{
		iLeft = iScreen - this->iColumns + 1 + iJump;
	}
	this->ScrollTo(iTop, iLeft);
}

void TextEditor::ScrollTo(int iTopLine, int iLeftColumn)
{
	const int iMaxTop = this->Doc.LineCount() - this->iRows;
	iTopLine = (iTopLine > iMaxTop) ? iMaxTop : iTopLine;
	iTopLine = (iTopLine < 0) ? 0 : iTopLine;
	iLeftColumn = (iLeftColumn < 0) ? 0 : iLeftColumn;
	if(iTopLine != this->iTopLine || iLeftColumn != this->iLeftColumn)
	{
		this->iTopLine = iTopLine;
		this->iLeftColumn = iLeftColumn;
		this->Invalidate();
	}
	if(this->iLeftColumn > this->HBar.Maximum())
	{
		this->HBar.SetRange(this->iLeftColumn + this->iColumns, this->iColumns); //Typing past the longest line.
	}
	this->VBar.SetValue(this->iTopLine);
	this->HBar.SetValue(this->iLeftColumn);
}

TEXTPOS TextEditor::WordLeft(TEXTPOS Pos)
{
	if(Pos.iColumn == 0)
	{
		if(Pos.iLine > 0)
		{
			Pos.iLine--;
			Pos.iColumn = this->Doc.LineLength(Pos.iLine);
		}
		return Pos;
	}
	const char *pText = this->Doc.LineText(Pos.iLine);
	while(Pos.iColumn > 0 && IsSpace(pText[Pos.iColumn - 1]))
	{
		Pos.iColumn--;
	}
	const bool bWord = Pos.iColumn > 0 && TextDocument::IsWordChar(pText[Pos.iColumn - 1]);
	while(Pos.iColumn > 0 && !IsSpace(pText[Pos.iColumn - 1]) && TextDocument::IsWordChar(pText[Pos.iColumn - 1]) == bWord)
	{
		Pos.iColumn--;
	}
	return Pos;
}

TEXTPOS TextEditor::WordRight(TEXTPOS Pos)
{
	const int iLength = this->Doc.LineLength(Pos.iLine);
	if(Pos.iColumn >= iLength)
	{
		if(Pos.iLine < this->Doc.LineCount() - 1)
		{
			Pos.iLine++;
			Pos.iColumn = 0;
		}
		return Pos;
	}
	const char *pText = this->Doc.LineText(Pos.iLine);
	if(!IsSpace(pText[Pos.iColumn]))
	{
		const bool bWord = TextDocument::IsWordChar(pText[Pos.iColumn]);
		while(Pos.iColumn < iLength && !IsSpace(pText[Pos.iColumn]) && TextDocument::IsWordChar(pText[Pos.iColumn]) == bWord)
		{
			Pos.iColumn++;
		}
	}
	while(Pos.iColumn < iLength && IsSpace(pText[Pos.iColumn]))
	{
		Pos.iColumn++;
	}
	return Pos;
}

void TextEditor::SelectWord(TEXTPOS Pos)
{
	const char *pText = this->Doc.LineText(Pos.iLine);
	const int iLength = this->Doc.LineLength(Pos.iLine);
	TEXTPOS Start = Pos;
	TEXTPOS End = Pos;
	if(Pos.iColumn < iLength && TextDocument::IsWordChar(pText[Pos.iColumn]))
	{
		while(Start.iColumn > 0 && TextDocument::IsWordChar(pText[Start.iColumn - 1]))
		{
			Start.iColumn--;
		}
		while(End.iColumn < iLength && TextDocument::IsWordChar(pText[End.iColumn]))
		{
			End.iColumn++;
		}
	}
	else if(Pos.iColumn < iLength)
	{
		End.iColumn++; //Not a word: only that character.
	}
	this->MoveCursor(Start, false);
	this->MoveCursor(End, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Changing the text:

void TextEditor::AfterChange(bool bRecount)
{
	this->bRecount = this->bRecount || bRecount;
	this->Layout();
	this->ScrollTo(this->iTopLine, this->iLeftColumn);
	this->Invalidate();
	this->Changed.Raise(this);
}

void TextEditor::OutOfMemory(void)
{
	Form *pForm = this->FindForm();
	MessageBox::Show(pForm, "There is not enough memory for this change.", pForm ? pForm->Text() : "", MB_OK, ICON_ERROR);
}

bool TextEditor::DeleteSelection(void)
{
	if(!this->HasSelection())
	{
		return true;
	}
	TEXTPOS Start;
	TEXTPOS End;
	this->GetSelection(&Start, &End);
	if(!this->Doc.Delete(Start, End))
	{
		this->OutOfMemory();
		return false;
	}
	this->bRecount = true;
	this->MoveCursor(Start, false);
	return true;
}

void TextEditor::TypeText(const char *pText, int iLength, bool bTyping)
{
	if(this->bReadOnly)
	{
		return;
	}
	//A word typed after another is its own step to undo.
	if(!bTyping || this->iLastEdit != LASTEDIT_TYPE || this->HasSelection() || pText[0] == ' ')
	{
		this->Doc.BeginGroup();
	}
	if(!this->DeleteSelection())
	{
		return;
	}
	if(this->bOverwrite && bTyping && this->Cursor.iColumn < this->Doc.LineLength(this->Cursor.iLine))
	{
		TEXTPOS Next = this->Cursor;
		Next.iColumn++;
		if(!this->Doc.Delete(this->Cursor, Next))
		{
			this->OutOfMemory();
			return;
		}
	}
	TEXTPOS End;
	if(!this->Doc.Insert(this->Cursor, pText, iLength, &End, bTyping ? MERGE_TYPING : MERGE_NONE))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(End, false);
	this->iLastEdit = bTyping ? LASTEDIT_TYPE : LASTEDIT_OTHER;
	this->AfterChange(!bTyping);
}

void TextEditor::Backspace(void)
{
	if(this->bReadOnly)
	{
		return;
	}
	if(this->HasSelection())
	{
		this->Doc.BeginGroup();
		this->DeleteSelection();
		this->AfterChange(true);
		return;
	}
	TEXTPOS Start = this->Cursor;
	if(Start.iColumn > 0)
	{
		Start.iColumn--;
	}
	else if(Start.iLine > 0)
	{
		Start.iLine--;
		Start.iColumn = this->Doc.LineLength(Start.iLine);
	}
	else{
		return;
	}
	if(this->iLastEdit != LASTEDIT_BACKSPACE)
	{
		this->Doc.BeginGroup();
	}
	if(!this->Doc.Delete(Start, this->Cursor, MERGE_BACKSPACE))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(Start, false);
	this->iLastEdit = LASTEDIT_BACKSPACE;
	this->AfterChange(true);
}

void TextEditor::DeleteForward(void)
{
	if(this->bReadOnly)
	{
		return;
	}
	if(this->HasSelection())
	{
		this->Doc.BeginGroup();
		this->DeleteSelection();
		this->AfterChange(true);
		return;
	}
	TEXTPOS End = this->Cursor;
	if(End.iColumn < this->Doc.LineLength(End.iLine))
	{
		End.iColumn++;
	}
	else if(End.iLine < this->Doc.LineCount() - 1)
	{
		End.iLine++;
		End.iColumn = 0;
	}
	else{
		return;
	}
	if(this->iLastEdit != LASTEDIT_DELETE)
	{
		this->Doc.BeginGroup();
	}
	if(!this->Doc.Delete(this->Cursor, End, MERGE_DELETE))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(this->Cursor, false);
	this->iLastEdit = LASTEDIT_DELETE;
	this->AfterChange(true);
}

//A new line starts with the same indentation as the line before it.
void TextEditor::NewLine(void)
{
	if(this->bReadOnly)
	{
		return;
	}
	this->Doc.BeginGroup();
	if(!this->DeleteSelection())
	{
		return;
	}
	char sText[1 + 128];
	int iLength = 0;
	sText[iLength++] = '\n';
	const char *pText = this->Doc.LineText(this->Cursor.iLine);
	for(int iByte = 0; iByte < this->Cursor.iColumn && IsSpace(pText[iByte]) && iLength < (int)sizeof(sText); iByte++)
	{
		sText[iLength++] = pText[iByte];
	}
	int iIndent = iLength - 1;
	this->IndentLine(sText + 1, &iIndent, sizeof(sText) - 1);
	TEXTPOS End;
	if(!this->Doc.Insert(this->Cursor, sText, iIndent + 1, &End))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(End, false);
	this->AfterChange(true);
}

//Tab and Shift+Tab with lines selected: a tab more or less at the start of each line.
void TextEditor::Indent(bool bOut)
{
	if(this->bReadOnly)
	{
		return;
	}
	TEXTPOS Start;
	TEXTPOS End;
	this->GetSelection(&Start, &End);
	const bool bSelection = this->HasSelection();
	int iLast = End.iLine;
	if(bSelection && End.iColumn == 0 && End.iLine > Start.iLine)
	{
		iLast--; //The selection ends at the start of that line, so it is not part of it.
	}

	this->Doc.BeginGroup();
	int iCursorShift = 0;
	for(int iLine = Start.iLine; iLine <= iLast; iLine++)
	{
		TEXTPOS LineStart;
		LineStart.iLine = iLine;
		LineStart.iColumn = 0;
		if(!bOut)
		{
			TEXTPOS After;
			if(!this->Doc.Insert(LineStart, "\t", 1, &After))
			{
				this->OutOfMemory();
				break;
			}
			iCursorShift = 1;
			continue;
		}

		const char *pText = this->Doc.LineText(iLine);
		const int iLength = this->Doc.LineLength(iLine);
		int iRemove = 0;
		if(iLength > 0 && pText[0] == '\t')
		{
			iRemove = 1;
		}
		else{
			while(iRemove < iLength && iRemove < TEXTEDITOR_TAB_SIZE && pText[iRemove] == ' ')
			{
				iRemove++;
			}
		}
		TEXTPOS RemoveEnd = LineStart;
		RemoveEnd.iColumn = iRemove;
		if(iRemove > 0 && !this->Doc.Delete(LineStart, RemoveEnd))
		{
			this->OutOfMemory();
			break;
		}
		iCursorShift = -iRemove;
	}

	if(bSelection)
	{
		//Whole lines stay selected.
		Start.iColumn = 0;
		End.iLine = iLast;
		End.iColumn = this->Doc.LineLength(iLast);
		this->MoveCursor(Start, false);
		this->MoveCursor(End, true);
	}
	else{
		TEXTPOS Pos = this->Cursor;
		Pos.iColumn += iCursorShift;
		this->MoveCursor(Pos, false);
	}
	this->AfterChange(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The commands:

void TextEditor::Undo(void)
{
	if(this->bReadOnly)
	{
		return;
	}
	TEXTPOS Pos;
	if(this->Doc.Undo(&Pos))
	{
		this->MoveCursor(Pos, false);
		this->AfterChange(true);
	}
}

void TextEditor::Redo(void)
{
	if(this->bReadOnly)
	{
		return;
	}
	TEXTPOS Pos;
	if(this->Doc.Redo(&Pos))
	{
		this->MoveCursor(Pos, false);
		this->AfterChange(true);
	}
}

void TextEditor::Copy(void)
{
	if(!this->HasSelection())
	{
		return;
	}
	TEXTPOS Start;
	TEXTPOS End;
	int iLength;
	this->GetSelection(&Start, &End);
	char *pText = this->Doc.GetText(Start, End, &iLength);
	if(!pText)
	{
		this->OutOfMemory();
		return;
	}
	if(!Clipboard::SetText(pText, iLength))
	{
		this->OutOfMemory();
	}
	free(pText);
}

void TextEditor::Cut(void)
{
	if(this->HasSelection() && !this->bReadOnly)
	{
		this->Copy();
		this->Doc.BeginGroup();
		this->DeleteSelection();
		this->AfterChange(true);
	}
}

void TextEditor::Paste(void)
{
	uint uLength;
	char *pText = this->bReadOnly ? NULL : Clipboard::GetText(&uLength);
	if(pText)
	{
		this->Replace(pText, uLength);
		free(pText);
	}
}

void TextEditor::InsertText(const char *sText)
{
	this->Replace(sText, strlen(sText));
}

//Puts the text in place of the selection, as one step to undo.
void TextEditor::Replace(const char *pText, int iLength)
{
	this->Doc.BeginGroup();
	if(!this->DeleteSelection())
	{
		return;
	}
	TEXTPOS End;
	if(!this->Doc.Insert(this->Cursor, pText, iLength, &End))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(End, false);
	this->AfterChange(true);
}

void TextEditor::Delete(void)
{
	this->DeleteForward();
}

bool TextEditor::CanPaste(void)
{
	return !this->bReadOnly && Clipboard::HasText();
}

ContextMenu *TextEditor::ClickMenu(void)
{
	if(this->GetContextMenu() || !this->Focus())
	{
		return this->GetContextMenu();
	}
	if(!this->pEditMenu)
	{
		this->pEditMenu = new EditMenu(this);
	}
	return this->pEditMenu;
}

bool TextEditor::Find(const char *sText, bool *pWrapped, uint uFlags)
{
	bool bWrapped = false;
	if(pWrapped)
	{
		*pWrapped = false;
	}
	if(!sText || !sText[0])
	{
		return false;
	}
	//From the end of the selection, so that the next search does not find the same text.
	TEXTPOS Start;
	TEXTPOS End;
	this->GetSelection(&Start, &End);
	if(!this->Doc.Find(sText, (uFlags & FIND_UP) ? Start : End, &Start, &End, &bWrapped, uFlags))
	{
		return false;
	}
	this->MoveCursor(Start, false);
	this->MoveCursor(End, true);
	if(pWrapped)
	{
		*pWrapped = bWrapped;
	}
	return true;
}

int TextEditor::ReplaceAll(const char *sFind, const char *sReplace, uint uFlags)
{
	if(!sFind || !sFind[0] || this->bReadOnly)
	{
		return 0;
	}
	const int iReplace = strlen(sReplace);
	TEXTPOS From;
	From.iLine = From.iColumn = 0;
	int iCount = 0;
	this->Doc.BeginGroup();
	while(true)
	{
		TEXTPOS Start;
		TEXTPOS End;
		bool bWrapped;
		if(!this->Doc.Find(sFind, From, &Start, &End, &bWrapped, uFlags & ~FIND_UP) || bWrapped)
		{
			break;
		}
		TEXTPOS After;
		if(!this->Doc.Delete(Start, End) || !this->Doc.Insert(Start, sReplace, iReplace, &After))
		{
			this->OutOfMemory();
			break;
		}
		From = After;
		iCount++;
	}
	if(iCount)
	{
		this->MoveCursor(From, false);
		this->AfterChange(true);
	}
	return iCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The mouse:

void TextEditor::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const TEXTPOS Pos = this->PositionAt(pMouse->iX, pMouse->iY);
	if(this->bMarks && pMouse->iX <= MARKS_WIDTH && !this->MarkClicked.IsEmpty())
	{
		this->iClickedLine = Pos.iLine;
		this->MarkClicked.Raise(this);
		return;
	}
	this->MoveCursor(Pos, (pMouse->uModifiers & KEYMOD_SHIFT) != 0);
	this->bDragging = true;
}

void TextEditor::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(!this->bDragging || !(pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		this->bDragging = false;
		return;
	}
	this->MoveCursor(this->PositionAt(pMouse->iX, pMouse->iY), true);
}

void TextEditor::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bDragging = false;
	}
}

bool TextEditor::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->ScrollTo(this->iTopLine + pMouse->iWheel * Application::Prefs()->WheelLines(), this->iLeftColumn);
	return true;
}

void TextEditor::OnDoubleClick(void)
{
	this->SelectWord(this->Cursor);
	Control::OnDoubleClick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The keys:

bool TextEditor::OnKeyDown(const KEYPRESS *pKey)
{
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	if(pKey->uModifiers & KEYMOD_ALT)
	{
		return false;
	}

	TEXTPOS Pos = this->Cursor;
	if(bCtrl)
	{
		switch(pKey->uKey)
		{
			case KEY_Z:			this->Undo(); return true;
			case KEY_Y:			this->Redo(); return true;
			case KEY_X:			this->Cut(); return true;
			case KEY_C:
			case KEY_INSERT:	this->Copy(); return true;
			case KEY_V:			this->Paste(); return true;
			case KEY_A:			this->SelectAll(); return true;
			case KEY_HOME:
				Pos.iLine = 0;
				Pos.iColumn = 0;
				this->MoveCursor(Pos, bShift);
				return true;
			case KEY_END:
				Pos.iLine = this->Doc.LineCount() - 1;
				Pos.iColumn = this->Doc.LineLength(Pos.iLine);
				this->MoveCursor(Pos, bShift);
				return true;
			case KEY_ARROWLEFT:		this->MoveCursor(this->WordLeft(Pos), bShift); return true;
			case KEY_ARROWRIGHT:	this->MoveCursor(this->WordRight(Pos), bShift); return true;
			case KEY_ARROWUP:		this->ScrollTo(this->iTopLine - 1, this->iLeftColumn); return true;
			case KEY_ARROWDOWN:		this->ScrollTo(this->iTopLine + 1, this->iLeftColumn); return true;
		}
		return false;
	}

	switch(pKey->uKey)
	{
		case KEY_ESCAPE:
			if(!this->HasSelection())
			{
				return false; //For the form.
			}
			this->MoveCursor(this->Cursor, false);
			return true;
		case KEY_ARROWLEFT:
			if(this->HasSelection() && !bShift)
			{
				TEXTPOS End;
				this->GetSelection(&Pos, &End);
			}
			else if(Pos.iColumn > 0)
			{
				Pos.iColumn--;
			}
			else if(Pos.iLine > 0)
			{
				Pos.iLine--;
				Pos.iColumn = this->Doc.LineLength(Pos.iLine);
			}
			this->MoveCursor(Pos, bShift);
			return true;
		case KEY_ARROWRIGHT:
			if(this->HasSelection() && !bShift)
			{
				TEXTPOS Start;
				this->GetSelection(&Start, &Pos);
			}
			else if(Pos.iColumn < this->Doc.LineLength(Pos.iLine))
			{
				Pos.iColumn++;
			}
			else if(Pos.iLine < this->Doc.LineCount() - 1)
			{
				Pos.iLine++;
				Pos.iColumn = 0;
			}
			this->MoveCursor(Pos, bShift);
			return true;
		case KEY_ARROWUP:
		case KEY_ARROWDOWN:
		case KEY_PAGEUP:
		case KEY_PAGEDOWN:
		{
			const int iPage = (this->iRows > 1) ? this->iRows - 1 : 1;
			const int iMove = (pKey->uKey == KEY_ARROWUP) ? -1 : (pKey->uKey == KEY_ARROWDOWN) ? 1
				: (pKey->uKey == KEY_PAGEUP) ? -iPage : iPage;
			if(pKey->uKey == KEY_PAGEUP || pKey->uKey == KEY_PAGEDOWN)
			{
				this->ScrollTo(this->iTopLine + iMove, this->iLeftColumn); //The text moves with the cursor.
			}
			Pos.iLine += iMove;
			Pos = this->Doc.Clamp(Pos);
			Pos.iColumn = this->ColumnAt(Pos.iLine, this->iWantedColumn);
			this->MoveCursor(Pos, bShift, true);
			return true;
		}
		case KEY_HOME:
		{
			//To the first character after the indentation, and then to the start of the line.
			const char *pText = this->Doc.LineText(Pos.iLine);
			int iIndent = 0;
			while(iIndent < this->Doc.LineLength(Pos.iLine) && IsSpace(pText[iIndent]))
			{
				iIndent++;
			}
			Pos.iColumn = (Pos.iColumn == iIndent) ? 0 : iIndent;
			this->MoveCursor(Pos, bShift);
			return true;
		}
		case KEY_END:
			Pos.iColumn = this->Doc.LineLength(Pos.iLine);
			this->MoveCursor(Pos, bShift);
			return true;
		case KEY_INSERT:
			if(bShift)
			{
				this->Paste();
			}
			else{
				this->SetOverwrite(!this->bOverwrite);
			}
			return true;
		case KEY_DELETE:
			if(bShift)
			{
				this->Cut();
			}
			else{
				this->DeleteForward();
			}
			return true;
		case KEY_BACKSPACE:
			this->Backspace();
			return true;
		case KEY_RETURN:
			this->NewLine();
			return true;
		case KEY_TAB:
		{
			if(this->bReadOnly)
			{
				return false; //To the next control.
			}
			TEXTPOS Start;
			TEXTPOS End;
			this->GetSelection(&Start, &End);
			if(bShift || Start.iLine != End.iLine)
			{
				this->Indent(bShift);
			}
			else{
				this->TypeText("\t", 1, true);
			}
			return true;
		}
	}

	if(pKey->cCharacter >= 32 && pKey->cCharacter != 127)
	{
		const char cChar = (char)pKey->cCharacter;
		this->TypeText(&cChar, 1, true);
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

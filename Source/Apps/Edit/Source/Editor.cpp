////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDITOR_CPP_
#define _EDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of Edit: the layout, the drawing, the keyboard and the mouse. See Editor.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "Editor.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MIN_THUMB		20

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsWordChar(char cChar)
{
	return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z') || (cChar >= '0' && cChar <= '9') || cChar == '_'
		|| (unsigned char)cChar >= 128;
}

static bool IsSpace(char cChar)
{
	return cChar == ' ' || cChar == '\t';
}

//iValue * iTimes / iDivide without overflowing, for scroll bars: the values lose some precision when they are very large.
static int MulDiv(int iValue, int iTimes, int iDivide)
{
	if(iValue <= 0 || iTimes <= 0 || iDivide <= 0)
	{
		return 0;
	}
	uint uTimes = iTimes;
	uint uDivide = iDivide;
	while(uTimes > 0xFFFFFFFFu / (uint)iValue)
	{
		uTimes >>= 1;
		uDivide = (uDivide >> 1) ? (uDivide >> 1) : 1;
	}
	return (int)((uint)iValue * uTimes / uDivide);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Editor::Initialize(int iWidth, int iHeight)
{
	this->pPrefs = new Preferences();
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->bDirty = true;
	this->bExit = false;
	this->iTopLine = 0;
	this->iLeftColumn = 0;
	this->Cursor.iLine = 0;
	this->Cursor.iColumn = 0;
	this->Anchor = this->Cursor;
	this->iWantedColumn = 0;
	this->bOverwrite = false;
	this->bLineNumbers = true;
	this->LastEdit = EDIT_OTHER;
	this->sPath[0] = '\0';
	this->sStatus[0] = '\0';
	this->sFind[0] = '\0';
	this->sReplace[0] = '\0';
	this->pClipboard = NULL;
	this->iClipboardLength = 0;
	this->Drag = DRAG_NONE;
	this->iDragOffset = 0;
	this->uLastClickTicks = 0;
	this->LastClick = this->Cursor;
	this->iOpenMenu = -1;

	if(!this->Doc.Initialize() || !this->Screen.Initialize(iWidth, iHeight))
	{
		return false;
	}
	this->UI.Initialize(&this->Screen);
	this->Layout();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Destroy(void)
{
	delete this->pPrefs;
	this->pPrefs = NULL;
	this->Doc.Destroy();
	this->Screen.Destroy();
	if(this->pClipboard)
	{
		free(this->pClipboard);
		this->pClipboard = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sPath[0] != '\0' && FullPath(sPath, sFull))
	{
		this->LoadFile(sFull, true);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Run(void)
{
	Keyboard::KillCommand(false);
	Mouse::ShowPointer();
	this->Draw();

	while(!this->bExit)
	{
		WaitForInput();

		//CTRL+C is not a key in TediOS, it only sets this.
		if(Keyboard::KillCommand())
		{
			Keyboard::KillCommand(false);
			this->Execute(CMD_COPY);
		}

		KEYPRESS Key;
		while(!this->bExit && Keyboard::TryGetKey(&Key))
		{
			this->HandleKey(&Key);
		}

		MOUSEEVENT Event;
		while(!this->bExit && Mouse::TryGetEvent(&Event))
		{
			this->HandleMouse(&Event);
		}

		if(this->bDirty && !this->bExit)
		{
			this->Draw();
		}
	}

	Mouse::HidePointer();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Layout and drawing:

void Editor::Layout(void)
{
	int iDigits = 1;
	for(int iCount = this->Doc.LineCount(); iCount >= 10; iCount /= 10)
	{
		iDigits++;
	}
	iDigits = (iDigits < 3) ? 3 : iDigits;

	this->iGutterWidth = this->bLineNumbers ? (iDigits + 2) * GRAPHICS_FONT_WIDTH : 0;
	this->iTextX = this->iGutterWidth + TEXT_MARGIN;
	this->iTextY = MENUBAR_HEIGHT + TITLE_HEIGHT;
	this->iTextWidth = this->iWidth - SCROLLBAR_SIZE;
	this->iTextHeight = this->iHeight - this->iTextY - STATUS_HEIGHT - SCROLLBAR_SIZE;
	this->iRows = this->iTextHeight / GRAPHICS_FONT_HEIGHT;
	this->iColumns = (this->iTextWidth - this->iTextX) / GRAPHICS_FONT_WIDTH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Draw(void)
{
	this->Layout();
	this->DrawMenuBar(this->iOpenMenu);
	this->DrawTitle();
	this->DrawText();
	this->DrawScrollBars();
	this->DrawStatus();
	this->Screen.Show();
	this->bDirty = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Editor::MenuTitleX(int iMenu)
{
	int iX = 8;
	for(int iTitle = 0; iTitle < iMenu; iTitle++)
	{
		iX += ((int)strlen(gMenuTitles[iTitle]) + 2) * GRAPHICS_FONT_WIDTH;
	}
	return iX;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Editor::MenuAt(int iX)
{
	for(int iMenu = 0; iMenu < MENU_COUNT; iMenu++)
	{
		const int iStart = this->MenuTitleX(iMenu);
		if(iX >= iStart && iX < iStart + ((int)strlen(gMenuTitles[iMenu]) + 2) * GRAPHICS_FONT_WIDTH)
		{
			return iMenu;
		}
	}
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::DrawMenuBar(int iOpenMenu)
{
	this->Screen.FillRect(0, 0, this->iWidth, MENUBAR_HEIGHT, COLOR_FACE);
	this->Screen.FillRect(0, MENUBAR_HEIGHT - 1, this->iWidth, 1, COLOR_BORDER);

	const int iTextY = (MENUBAR_HEIGHT - GRAPHICS_FONT_HEIGHT) / 2;
	for(int iMenu = 0; iMenu < MENU_COUNT; iMenu++)
	{
		const int iX = this->MenuTitleX(iMenu);
		const int iTitleWidth = ((int)strlen(gMenuTitles[iMenu]) + 2) * GRAPHICS_FONT_WIDTH;
		const bool bOpen = (iMenu == iOpenMenu);
		if(bOpen)
		{
			this->Screen.FillRect(iX, 0, iTitleWidth, MENUBAR_HEIGHT - 1, COLOR_SELECT);
		}
		const uint uColor = bOpen ? COLOR_SELECT_TEXT : COLOR_TEXT;
		this->Screen.DrawText(iX + GRAPHICS_FONT_WIDTH, iTextY, gMenuTitles[iMenu], uColor, 1);
		//The first letter opens it with Alt.
		this->Screen.FillRect(iX + GRAPHICS_FONT_WIDTH, iTextY + GRAPHICS_FONT_HEIGHT - 2, GRAPHICS_FONT_WIDTH, 1, uColor);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The name of the file, in the line at the top of the text, like the window of the old Edit.
void Editor::DrawTitle(void)
{
	const int iY = MENUBAR_HEIGHT;
	this->Screen.FillRect(0, iY, this->iWidth, TITLE_HEIGHT, COLOR_EDIT_BACK);
	this->Screen.FillRect(0, iY + TITLE_HEIGHT / 2 - 2, this->iWidth, 1, COLOR_GUTTER_TEXT);
	this->Screen.FillRect(0, iY + TITLE_HEIGHT / 2 + 1, this->iWidth, 1, COLOR_GUTTER_TEXT);

	char sTitle[FILE_MAX_NAME + 8];
	snprintf(sTitle, sizeof(sTitle), " %s%s ", this->FileName(), this->Doc.IsModified() ? " *" : "");

	const int iTitleWidth = strlen(sTitle) * GRAPHICS_FONT_WIDTH;
	const int iX = (this->iWidth - iTitleWidth) / 2;
	this->Screen.FillRect(iX, iY + 1, iTitleWidth, GRAPHICS_FONT_HEIGHT, COLOR_EDIT_SELECT);
	this->Screen.DrawText(iX, iY + 1, sTitle, COLOR_EDIT_SELTEXT, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::DrawText(void)
{
	this->Screen.FillRect(0, this->iTextY, this->iTextWidth, this->iTextHeight, COLOR_EDIT_BACK);
	if(this->iGutterWidth)
	{
		this->Screen.FillRect(0, this->iTextY, this->iGutterWidth, this->iTextHeight, COLOR_GUTTER);
	}

	TEXTPOS SelStart;
	TEXTPOS SelEnd;
	this->GetSelection(&SelStart, &SelEnd);
	const bool bSelection = this->HasSelection();

	for(int iRow = 0; iRow < this->iRows && this->iTopLine + iRow < this->Doc.LineCount(); iRow++)
	{
		this->DrawLine(iRow, this->iTopLine + iRow, SelStart, SelEnd, bSelection);
	}

	//The cursor: a bar between characters, or a block in overwrite mode.
	const int iRow = this->Cursor.iLine - this->iTopLine;
	const int iColumn = this->ScreenColumn(this->Cursor.iLine, this->Cursor.iColumn) - this->iLeftColumn;
	if(iRow >= 0 && iRow < this->iRows && iColumn >= 0 && iColumn < this->iColumns)
	{
		const int iX = this->iTextX + iColumn * GRAPHICS_FONT_WIDTH;
		const int iY = this->iTextY + iRow * GRAPHICS_FONT_HEIGHT;
		if(this->bOverwrite)
		{
			const char *pText = this->Doc.LineText(this->Cursor.iLine);
			const bool bOnChar = this->Cursor.iColumn < this->Doc.LineLength(this->Cursor.iLine)
				&& pText[this->Cursor.iColumn] != '\t';
			this->Screen.DrawCell(iX, iY, bOnChar ? pText[this->Cursor.iColumn] : ' ', COLOR_EDIT_BACK, COLOR_EDIT_CURSOR);
		}
		else{
			this->Screen.FillRect(iX, iY, 2, GRAPHICS_FONT_HEIGHT, COLOR_EDIT_CURSOR);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::DrawLine(int iRow, int iLine, TEXTPOS SelStart, TEXTPOS SelEnd, bool bSelection)
{
	const int iY = this->iTextY + iRow * GRAPHICS_FONT_HEIGHT;
	const bool bCurrent = !bSelection && iLine == this->Cursor.iLine;
	if(bCurrent)
	{
		this->Screen.FillRect(this->iGutterWidth, iY, this->iTextWidth - this->iGutterWidth, GRAPHICS_FONT_HEIGHT, COLOR_EDIT_LINE);
	}

	if(this->iGutterWidth)
	{
		char sNumber[16];
		snprintf(sNumber, sizeof(sNumber), "%d", iLine + 1);
		const int iX = this->iGutterWidth - GRAPHICS_FONT_WIDTH - (int)strlen(sNumber) * GRAPHICS_FONT_WIDTH;
		this->Screen.DrawText(iX, iY, sNumber, (iLine == this->Cursor.iLine) ? COLOR_EDIT_TEXT : COLOR_GUTTER_TEXT, 1);
	}

	const uint uBack = bCurrent ? COLOR_EDIT_LINE : COLOR_EDIT_BACK;
	const char *pText = this->Doc.LineText(iLine);
	const int iLength = this->Doc.LineLength(iLine);
	const int iLastColumn = this->iLeftColumn + this->iColumns;

	int iScreenColumn = 0;
	for(int iByte = 0; iByte < iLength && iScreenColumn < iLastColumn; iByte++)
	{
		const char cChar = pText[iByte];
		const int iCells = (cChar == '\t') ? TAB_SIZE - iScreenColumn % TAB_SIZE : 1;

		bool bSelected = false;
		if(bSelection)
		{
			TEXTPOS Pos;
			Pos.iLine = iLine;
			Pos.iColumn = iByte;
			bSelected = Document::Compare(Pos, SelStart) >= 0 && Document::Compare(Pos, SelEnd) < 0;
		}

		for(int iCell = 0; iCell < iCells; iCell++)
		{
			const int iColumn = iScreenColumn + iCell - this->iLeftColumn;
			if(iColumn >= 0 && iColumn < this->iColumns)
			{
				this->Screen.DrawCell(this->iTextX + iColumn * GRAPHICS_FONT_WIDTH, iY, (cChar == '\t') ? ' ' : cChar,
					bSelected ? COLOR_EDIT_SELTEXT : COLOR_EDIT_TEXT, bSelected ? COLOR_EDIT_SELECT : uBack);
			}
		}
		iScreenColumn += iCells;
	}

	//A selected line break displays as one selected space at the end of the line.
	if(bSelection && iLine >= SelStart.iLine && iLine < SelEnd.iLine)
	{
		const int iColumn = iScreenColumn - this->iLeftColumn;
		if(iColumn >= 0 && iColumn < this->iColumns)
		{
			this->Screen.FillRect(this->iTextX + iColumn * GRAPHICS_FONT_WIDTH, iY, GRAPHICS_FONT_WIDTH, GRAPHICS_FONT_HEIGHT,
				COLOR_EDIT_SELECT);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::GetThumb(bool bVertical, int *pPosition, int *pLength, int *pMaxScroll)
{
	const int iTrack = bVertical ? this->iTextHeight : this->iTextWidth;
	const int iVisible = bVertical ? this->iRows : this->iColumns;
	const int iScroll = bVertical ? this->iTopLine : this->iLeftColumn;

	int iMax = bVertical ? this->Doc.LineCount() - this->iRows : this->LongestLine() + 1 - this->iColumns;
	iMax = (iMax < iScroll) ? iScroll : iMax;
	iMax = (iMax < 0) ? 0 : iMax;

	int iLength = MulDiv(iTrack, iVisible, iVisible + iMax);
	iLength = (iLength < MIN_THUMB) ? MIN_THUMB : (iLength > iTrack) ? iTrack : iLength;

	*pLength = iLength;
	*pPosition = (iMax > 0) ? MulDiv(iTrack - iLength, iScroll, iMax) : 0;
	*pMaxScroll = iMax;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::DrawScrollBars(void)
{
	int iPosition;
	int iLength;
	int iMax;

	//Vertical, at the right.
	this->Screen.FillRect(this->iTextWidth, this->iTextY, SCROLLBAR_SIZE, this->iTextHeight, COLOR_SCROLL);
	this->GetThumb(true, &iPosition, &iLength, &iMax);
	this->Screen.FillRect(this->iTextWidth + 3, this->iTextY + iPosition + 1, SCROLLBAR_SIZE - 6, iLength - 2,
		(this->Drag == DRAG_VTHUMB) ? COLOR_GRAY_TEXT : COLOR_THUMB);

	//Horizontal, below the text.
	const int iBarY = this->iTextY + this->iTextHeight;
	this->Screen.FillRect(0, iBarY, this->iTextWidth, SCROLLBAR_SIZE, COLOR_SCROLL);
	this->GetThumb(false, &iPosition, &iLength, &iMax);
	this->Screen.FillRect(iPosition + 1, iBarY + 3, iLength - 2, SCROLLBAR_SIZE - 6,
		(this->Drag == DRAG_HTHUMB) ? COLOR_GRAY_TEXT : COLOR_THUMB);

	this->Screen.FillRect(this->iTextWidth, iBarY, SCROLLBAR_SIZE, SCROLLBAR_SIZE, COLOR_FACE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::DrawStatus(void)
{
	const int iY = this->iHeight - STATUS_HEIGHT;
	const int iTextY = iY + (STATUS_HEIGHT - GRAPHICS_FONT_HEIGHT) / 2;
	this->Screen.FillRect(0, iY, this->iWidth, STATUS_HEIGHT, COLOR_STATUS);

	char sRight[96];
	snprintf(sRight, sizeof(sRight), "Line %d of %d   Col %d   %s   %s ", this->Cursor.iLine + 1, this->Doc.LineCount(),
		this->ScreenColumn(this->Cursor.iLine, this->Cursor.iColumn) + 1, this->bOverwrite ? "OVR" : "INS",
		this->Doc.UsesCRLF() ? "CRLF" : "LF");
	const int iRightX = this->iWidth - (int)strlen(sRight) * GRAPHICS_FONT_WIDTH;
	this->Screen.DrawText(iRightX, iTextY, sRight, COLOR_STATUS_TEXT, 1);

	const char *sLeft = this->sStatus[0] ? this->sStatus : "F1 Keys   Alt Menus   Ctrl+S Save   Alt+X Exit";
	this->Screen.DrawTextFit(8, iTextY, sLeft, COLOR_STATUS_TEXT, iRightX - 24);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Positions:

int Editor::ScreenColumn(int iLine, int iColumn)
{
	const char *pText = this->Doc.LineText(iLine);
	int iScreen = 0;
	for(int iByte = 0; iByte < iColumn && iByte < this->Doc.LineLength(iLine); iByte++)
	{
		iScreen += (pText[iByte] == '\t') ? TAB_SIZE - iScreen % TAB_SIZE : 1;
	}
	return iScreen;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Editor::ColumnAt(int iLine, int iScreenColumn)
{
	const char *pText = this->Doc.LineText(iLine);
	const int iLength = this->Doc.LineLength(iLine);
	int iScreen = 0;
	for(int iByte = 0; iByte < iLength; iByte++)
	{
		const int iCells = (pText[iByte] == '\t') ? TAB_SIZE - iScreen % TAB_SIZE : 1;
		if(iScreen + iCells > iScreenColumn)
		{
			//In the second half of a tab, the position after it is closer.
			return (iCells > 1 && (iScreenColumn - iScreen) * 2 >= iCells) ? iByte + 1 : iByte;
		}
		iScreen += iCells;
	}
	return iLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The longest line in bytes. Tabs make some lines wider, but counting them would read the whole text for each drawing.
int Editor::LongestLine(void)
{
	int iLongest = 0;
	for(int iLine = 0; iLine < this->Doc.LineCount(); iLine++)
	{
		iLongest = (this->Doc.LineLength(iLine) > iLongest) ? this->Doc.LineLength(iLine) : iLongest;
	}
	return iLongest;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TEXTPOS Editor::PositionAt(int iX, int iY)
{
	TEXTPOS Pos;
	const int iOffset = iY - this->iTextY;
	//Rounds down for pixels above the text too, so that dragging above it scrolls up.
	Pos.iLine = this->iTopLine + ((iOffset >= 0) ? iOffset / GRAPHICS_FONT_HEIGHT : -1 - (-iOffset - 1) / GRAPHICS_FONT_HEIGHT);
	Pos.iColumn = 0;
	Pos = this->Doc.Clamp(Pos);

	const int iPixels = iX - this->iTextX + GRAPHICS_FONT_WIDTH / 2; //To the closest point between two characters.
	const int iScreen = this->iLeftColumn + ((iPixels > 0) ? iPixels / GRAPHICS_FONT_WIDTH : -1);
	Pos.iColumn = (iScreen < 0) ? 0 : this->ColumnAt(Pos.iLine, iScreen);
	return Pos;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::GetSelection(TEXTPOS *pStart, TEXTPOS *pEnd)
{
	const bool bForward = Document::Compare(this->Anchor, this->Cursor) <= 0;
	*pStart = bForward ? this->Anchor : this->Cursor;
	*pEnd = bForward ? this->Cursor : this->Anchor;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::MoveCursor(TEXTPOS To, bool bExtend, bool bKeepWanted)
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
	this->LastEdit = EDIT_OTHER;
	this->ScrollToCursor();
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::ScrollToCursor(void)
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::ScrollTo(int iTopLine, int iLeftColumn)
{
	const int iMaxTop = this->Doc.LineCount() - this->iRows;
	iTopLine = (iTopLine > iMaxTop) ? iMaxTop : iTopLine;
	this->iTopLine = (iTopLine < 0) ? 0 : iTopLine;
	this->iLeftColumn = (iLeftColumn < 0) ? 0 : iLeftColumn;
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TEXTPOS Editor::WordLeft(TEXTPOS Pos)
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
	const bool bWord = Pos.iColumn > 0 && IsWordChar(pText[Pos.iColumn - 1]);
	while(Pos.iColumn > 0 && !IsSpace(pText[Pos.iColumn - 1]) && IsWordChar(pText[Pos.iColumn - 1]) == bWord)
	{
		Pos.iColumn--;
	}
	return Pos;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TEXTPOS Editor::WordRight(TEXTPOS Pos)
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
		const bool bWord = IsWordChar(pText[Pos.iColumn]);
		while(Pos.iColumn < iLength && !IsSpace(pText[Pos.iColumn]) && IsWordChar(pText[Pos.iColumn]) == bWord)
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::SelectWord(TEXTPOS Pos)
{
	const char *pText = this->Doc.LineText(Pos.iLine);
	const int iLength = this->Doc.LineLength(Pos.iLine);
	TEXTPOS Start = Pos;
	TEXTPOS End = Pos;

	if(Pos.iColumn < iLength && IsWordChar(pText[Pos.iColumn]))
	{
		while(Start.iColumn > 0 && IsWordChar(pText[Start.iColumn - 1]))
		{
			Start.iColumn--;
		}
		while(End.iColumn < iLength && IsWordChar(pText[End.iColumn]))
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
//The keyboard:

void Editor::HandleKey(KEYPRESS *pKey)
{
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bAlt = (pKey->uModifiers & KEYMOD_ALT) != 0;

	if(this->sStatus[0])
	{
		this->sStatus[0] = '\0';
		this->bDirty = true;
	}

	if(bAlt)
	{
		switch(pKey->uKey)
		{
			case KEY_F:	this->OpenMenu(0); break;
			case KEY_E:	this->OpenMenu(1); break;
			case KEY_S:	this->OpenMenu(2); break;
			case KEY_V:	this->OpenMenu(3); break;
			case KEY_H:	this->OpenMenu(4); break;
			case KEY_X:	this->Execute(CMD_EXIT); break;
		}
		return;
	}

	TEXTPOS Pos = this->Cursor;
	if(bCtrl)
	{
		switch(pKey->uKey)
		{
			case KEY_N:			this->Execute(CMD_NEW); break;
			case KEY_O:			this->Execute(CMD_OPEN); break;
			case KEY_S:			this->Execute(CMD_SAVE); break;
			case KEY_Q:			this->Execute(CMD_EXIT); break;
			case KEY_Z:			this->Execute(CMD_UNDO); break;
			case KEY_Y:			this->Execute(CMD_REDO); break;
			case KEY_X:			this->Execute(CMD_CUT); break;
			case KEY_V:			this->Execute(CMD_PASTE); break;
			case KEY_A:			this->Execute(CMD_SELECTALL); break;
			case KEY_F:			this->Execute(CMD_FIND); break;
			case KEY_H:			this->Execute(CMD_REPLACE); break;
			case KEY_G:			this->Execute(CMD_GOTO); break;
			case KEY_L:			this->Execute(CMD_LINENUMBERS); break;
			case KEY_INSERT:	this->Execute(CMD_COPY); break; //The keys of the old Edit.
			case KEY_HOME:
				Pos.iLine = 0;
				Pos.iColumn = 0;
				this->MoveCursor(Pos, bShift);
				break;
			case KEY_END:
				Pos.iLine = this->Doc.LineCount() - 1;
				Pos.iColumn = this->Doc.LineLength(Pos.iLine);
				this->MoveCursor(Pos, bShift);
				break;
			case KEY_ARROWLEFT:		this->MoveCursor(this->WordLeft(Pos), bShift); break;
			case KEY_ARROWRIGHT:	this->MoveCursor(this->WordRight(Pos), bShift); break;
			case KEY_ARROWUP:		this->ScrollTo(this->iTopLine - 1, this->iLeftColumn); break;
			case KEY_ARROWDOWN:		this->ScrollTo(this->iTopLine + 1, this->iLeftColumn); break;
		}
		return;
	}

	switch(pKey->uKey)
	{
		case KEY_F1:	this->Execute(CMD_KEYS); return;
		case KEY_F3:	this->Execute(CMD_FINDNEXT); return;
		case KEY_F10:	this->OpenMenu(0); return;
		case KEY_ESCAPE:
			this->MoveCursor(this->Cursor, false);
			return;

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
			return;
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
			return;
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
			return;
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
			return;
		}
		case KEY_END:
			Pos.iColumn = this->Doc.LineLength(Pos.iLine);
			this->MoveCursor(Pos, bShift);
			return;

		case KEY_INSERT:
			if(bShift)
			{
				this->Execute(CMD_PASTE);
			}
			else{
				this->Execute(CMD_OVERWRITE);
			}
			return;
		case KEY_DELETE:
			if(bShift)
			{
				this->Execute(CMD_CUT);
			}
			else{
				this->Execute(CMD_DELETE);
			}
			return;
		case KEY_BACKSPACE:
			this->Backspace();
			return;
		case KEY_RETURN:
			this->NewLine();
			return;
		case KEY_TAB:
		{
			TEXTPOS Start;
			TEXTPOS End;
			this->GetSelection(&Start, &End);
			if(bShift || Start.iLine != End.iLine)
			{
				this->Indent(bShift);
			}
			else{
				this->TypeText("\t", 1, EDIT_TYPE);
			}
			return;
		}
	}

	if(pKey->cCharacter >= 32 && pKey->cCharacter != 127)
	{
		const char cChar = (char)pKey->cCharacter;
		this->TypeText(&cChar, 1, EDIT_TYPE);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Changing the text:

void Editor::OutOfMemory(void)
{
	this->UI.Message("Edit", "There is not enough memory for this change.");
	this->bDirty = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Deletes the selected text. The caller starts the group to undo.
bool Editor::DeleteSelection(void)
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
	this->MoveCursor(Start, false);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::TypeText(const char *pText, int iLength, EDITKIND Kind)
{
	//A word typed after another is its own step to undo.
	const bool bNewGroup = Kind != EDIT_TYPE || this->LastEdit != EDIT_TYPE || this->HasSelection() || pText[0] == ' ';
	if(bNewGroup)
	{
		this->Doc.BeginGroup();
	}
	if(!this->DeleteSelection())
	{
		return;
	}

	if(this->bOverwrite && Kind == EDIT_TYPE && this->Cursor.iColumn < this->Doc.LineLength(this->Cursor.iLine))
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
	if(!this->Doc.Insert(this->Cursor, pText, iLength, &End, (Kind == EDIT_TYPE) ? MERGE_TYPING : MERGE_NONE))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(End, false);
	this->LastEdit = Kind;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::Backspace(void)
{
	if(this->HasSelection())
	{
		this->Doc.BeginGroup();
		this->DeleteSelection();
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

	if(this->LastEdit != EDIT_BACKSPACE)
	{
		this->Doc.BeginGroup();
	}
	if(!this->Doc.Delete(Start, this->Cursor, MERGE_BACKSPACE))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(Start, false);
	this->LastEdit = EDIT_BACKSPACE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::DeleteForward(void)
{
	if(this->HasSelection())
	{
		this->Doc.BeginGroup();
		this->DeleteSelection();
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

	if(this->LastEdit != EDIT_DELETE)
	{
		this->Doc.BeginGroup();
	}
	if(!this->Doc.Delete(this->Cursor, End, MERGE_DELETE))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(this->Cursor, false);
	this->LastEdit = EDIT_DELETE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A new line starts with the same indentation as the line before it.
void Editor::NewLine(void)
{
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

	TEXTPOS End;
	if(!this->Doc.Insert(this->Cursor, sText, iLength, &End))
	{
		this->OutOfMemory();
		return;
	}
	this->MoveCursor(End, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Tab and Shift+Tab with lines selected: a tab more or less at the start of each line.
void Editor::Indent(bool bOut)
{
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
			while(iRemove < iLength && iRemove < TAB_SIZE && pText[iRemove] == ' ')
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
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The mouse:

void Editor::HandleMouse(MOUSEEVENT *pEvent)
{
	if(this->Drag != DRAG_NONE)
	{
		if(!(pEvent->uButtons & MOUSEBUTTON_LEFT))
		{
			this->Drag = DRAG_NONE;
			this->bDirty = true;
		}
		else{
			this->HandleDrag(pEvent);
		}
		return;
	}

	if(pEvent->iWheel)
	{
		this->ScrollTo(this->iTopLine + pEvent->iWheel * this->pPrefs->WheelLines(), this->iLeftColumn);
	}

	const ushort uPressed = pEvent->uChanged & pEvent->uButtons;
	if(!uPressed)
	{
		return;
	}

	if(this->sStatus[0])
	{
		this->sStatus[0] = '\0';
		this->bDirty = true;
	}

	const int iX = pEvent->iX;
	const int iY = pEvent->iY;
	if(iY < MENUBAR_HEIGHT)
	{
		const int iMenu = this->MenuAt(iX);
		if(iMenu >= 0)
		{
			this->OpenMenu(iMenu);
		}
		return;
	}

	const bool bInText = iY >= this->iTextY && iY < this->iTextY + this->iTextHeight && iX < this->iTextWidth;
	if(bInText && (uPressed & MOUSEBUTTON_LEFT))
	{
		this->HandleTextPress(pEvent);
	}
	else if(bInText && (uPressed & MOUSEBUTTON_RIGHT))
	{
		//The menu works on the selection if the click was in it, otherwise the cursor moves there first.
		const TEXTPOS Pos = this->PositionAt(iX, iY);
		TEXTPOS Start;
		TEXTPOS End;
		this->GetSelection(&Start, &End);
		if(!this->HasSelection() || Document::Compare(Pos, Start) < 0 || Document::Compare(Pos, End) > 0)
		{
			this->MoveCursor(Pos, false);
		}
		this->Draw();
		this->ShowContextMenu(iX, iY);
	}
	else if(uPressed & MOUSEBUTTON_LEFT)
	{
		this->HandleScrollBarPress(pEvent);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::HandleTextPress(MOUSEEVENT *pEvent)
{
	const bool bShift = (pEvent->uModifiers & KEYMOD_SHIFT) != 0;
	const TEXTPOS Pos = this->PositionAt(pEvent->iX, pEvent->iY);

	if(pEvent->iX < this->iGutterWidth)
	{
		//A click on a line number selects the line.
		TEXTPOS Start = Pos;
		TEXTPOS End = Pos;
		Start.iColumn = 0;
		if(End.iLine < this->Doc.LineCount() - 1)
		{
			End.iLine++;
			End.iColumn = 0;
		}
		else{
			End.iColumn = this->Doc.LineLength(End.iLine);
		}
		this->MoveCursor(Start, false);
		this->MoveCursor(End, true);
		return;
	}

	const uint uTicks = GetTickCount();
	const bool bDouble = !bShift && uTicks - this->uLastClickTicks < this->pPrefs->DoubleClickTime()
		&& Document::Compare(Pos, this->LastClick) == 0;
	this->uLastClickTicks = bDouble ? 0 : uTicks;
	this->LastClick = Pos;

	if(bDouble)
	{
		this->SelectWord(Pos);
		return;
	}

	this->MoveCursor(Pos, bShift);
	this->Drag = DRAG_TEXT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::HandleScrollBarPress(MOUSEEVENT *pEvent)
{
	int iPosition;
	int iLength;
	int iMax;
	const int iBarY = this->iTextY + this->iTextHeight;

	if(pEvent->iX >= this->iTextWidth && pEvent->iY >= this->iTextY && pEvent->iY < iBarY)
	{
		this->GetThumb(true, &iPosition, &iLength, &iMax);
		const int iOffset = pEvent->iY - this->iTextY - iPosition;
		if(iOffset >= 0 && iOffset < iLength)
		{
			this->Drag = DRAG_VTHUMB;
			this->iDragOffset = iOffset;
			this->bDirty = true;
		}
		else{
			const int iPage = (this->iRows > 1) ? this->iRows - 1 : 1;
			this->ScrollTo(this->iTopLine + ((iOffset < 0) ? -iPage : iPage), this->iLeftColumn);
		}
	}
	else if(pEvent->iY >= iBarY && pEvent->iY < iBarY + SCROLLBAR_SIZE && pEvent->iX < this->iTextWidth)
	{
		this->GetThumb(false, &iPosition, &iLength, &iMax);
		const int iOffset = pEvent->iX - iPosition;
		if(iOffset >= 0 && iOffset < iLength)
		{
			this->Drag = DRAG_HTHUMB;
			this->iDragOffset = iOffset;
			this->bDirty = true;
		}
		else{
			const int iPage = this->iColumns / 2;
			this->ScrollTo(this->iTopLine, this->iLeftColumn + ((iOffset < 0) ? -iPage : iPage));
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Editor::HandleDrag(MOUSEEVENT *pEvent)
{
	if(this->Drag == DRAG_TEXT)
	{
		//Beyond the edges of the text, this scrolls one line or a few columns for each movement of the mouse.
		this->MoveCursor(this->PositionAt(pEvent->iX, pEvent->iY), true);
		return;
	}

	int iPosition;
	int iLength;
	int iMax;
	const bool bVertical = (this->Drag == DRAG_VTHUMB);
	this->GetThumb(bVertical, &iPosition, &iLength, &iMax);

	const int iTrack = (bVertical ? this->iTextHeight : this->iTextWidth) - iLength;
	const int iPixel = (bVertical ? pEvent->iY - this->iTextY : pEvent->iX) - this->iDragOffset;
	const int iScroll = (iTrack > 0) ? MulDiv(iPixel, iMax, iTrack) : 0;
	if(bVertical)
	{
		this->ScrollTo(iScroll, this->iLeftColumn);
	}
	else{
		this->ScrollTo(this->iTopLine, (iScroll > iMax) ? iMax : iScroll);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

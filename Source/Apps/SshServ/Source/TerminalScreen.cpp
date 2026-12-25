////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_TERMINALSCREEN_CPP_
#define _SSHSERV_TERMINALSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TerminalScreen.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Ssh/TerminalKeys.h"
#include "TerminalScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TERMINAL_UNKNOWN	0xFFFFFFFFu
#define PLAIN_COLORS		0x0F					//White on black, what a console starts with.
#define BLANK_CELL			((PLAIN_COLORS << 8) | ' ')

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TerminalScreen::TerminalScreen(TerminalOutput *pOutput)
{
	this->pOutput = pOutput;
	this->uPiece = 0;
	this->bFailed = false;
	this->uColumns = 0;
	this->uRows = 0;
	this->pShown = NULL;
	this->bDrawAll = true;
	this->uTop = 0;
	this->uCursorX = TERMINAL_UNKNOWN;
	this->uCursorY = TERMINAL_UNKNOWN;
	this->bCursorShown = true;
	this->uColors = TERMINAL_UNKNOWN;
}

TerminalScreen::~TerminalScreen(void)
{
	free(this->pShown);
}

static uint Limit(uint uValue, uint uLow, uint uHigh)
{
	return (uValue < uLow) ? uLow : (uValue > uHigh) ? uHigh : uValue;
}

bool TerminalScreen::SetSize(uint uColumns, uint uRows)
{
	uColumns = Limit(uColumns, TERMINAL_MIN_COLUMNS, TERMINAL_MAX_COLUMNS);
	uRows = Limit(uRows, TERMINAL_MIN_ROWS, TERMINAL_MAX_ROWS);
	ushort *pNew = (ushort *)malloc(uColumns * uRows * sizeof(ushort));
	if(!pNew)
	{
		return false;
	}
	free(this->pShown);
	this->pShown = pNew;
	this->uColumns = uColumns;
	this->uRows = uRows;
	this->bDrawAll = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The output is collected, and sent when there is enough of it or at the end of Update().

void TerminalScreen::Write(const char *pText, uint uBytes)
{
	if(this->uPiece + uBytes > sizeof(this->Piece))
	{
		this->Flush();
	}
	memcpy(this->Piece + this->uPiece, pText, uBytes); //Always a short text.
	this->uPiece += uBytes;
}

bool TerminalScreen::Flush(void)
{
	if(this->uPiece && !this->bFailed)
	{
		this->bFailed = !this->pOutput->SendOutput(this->Piece, this->uPiece);
	}
	this->uPiece = 0;
	return !this->bFailed;
}

void TerminalScreen::MoveTo(uint uColumn, uint uRow)
{
	if(uColumn == this->uCursorX && uRow == this->uCursorY)
	{
		return;
	}
	char sText[32];
	snprintf(sText, sizeof(sText), "\x1B[%u;%uH", uRow + 1, uColumn + 1);
	this->Write(sText);
	this->uCursorX = uColumn;
	this->uCursorY = uRow;
}

//TediOS has blue as bit 0 and red as bit 2, a terminal the other way around. The bright ones have numbers of their own.
void TerminalScreen::SetColors(uint uColors)
{
	static const byte Order[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };
	if(uColors == this->uColors)
	{
		return;
	}
	const uint uFront = uColors & 15;
	const uint uBack = uColors >> 4;
	char sText[32];
	snprintf(sText, sizeof(sText), "\x1B[%u;%um", ((uFront & 8) ? 90 : 30) + Order[uFront & 7], ((uBack & 8) ? 100 : 40) + Order[uBack & 7]);
	this->Write(sText);
	this->uColors = uColors;
}

//Some terminals display the pictures of the characters below the space two columns wide: the cursor is placed again after those.
void TerminalScreen::Put(uint uCharacter)
{
	char sText[4];
	this->Write(sText, ToUtf8(gCodePage[uCharacter], sText));
	const bool bKnown = uCharacter >= ' ' && this->uCursorX + 1 < this->uColumns;
	this->uCursorX = bKnown ? this->uCursorX + 1 : TERMINAL_UNKNOWN;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A cell that displays nothing has only its background, so that it does not matter how it became empty.
static ushort Simplify(ushort uCell)
{
	const uint uCharacter = uCell & 0xFF;
	return (uCharacter == 0 || uCharacter == ' ' || uCharacter == 0xFF) ? (uCell & 0xF000) | BLANK_CELL : uCell;
}

//Changes a line of the terminal into this one. pCells NULL is an empty line.
void TerminalScreen::DrawRow(uint uRow, const ushort *pCells, uint uWidth)
{
	ushort Line[TERMINAL_MAX_COLUMNS];
	uint uTextEnd = 0;		//After the last character that is not blank.
	for(uint uColumn = 0; uColumn < this->uColumns; uColumn++)
	{
		Line[uColumn] = (pCells && uColumn < uWidth) ? Simplify(pCells[uColumn]) : BLANK_CELL;
		uTextEnd = (Line[uColumn] != BLANK_CELL) ? uColumn + 1 : uTextEnd;
	}

	ushort *pOld = this->pShown + uRow * this->uColumns;
	uint uEnd = this->uColumns;
	while(uEnd && pOld[uEnd - 1] == Line[uEnd - 1])
	{
		uEnd--;
	}
	uint uAt = 0;
	while(uAt < uEnd)
	{
		if(pOld[uAt] == Line[uAt])
		{
			//A few characters that stay are shorter than a jump over them.
			uint uSame = uAt;
			while(uSame < uEnd && pOld[uSame] == Line[uSame])
			{
				uSame++;
			}
			if(this->uCursorX != uAt || this->uCursorY != uRow || uSame - uAt > 6 || (uint)(Line[uAt] >> 8) != this->uColors)
			{
				uAt = uSame;
				continue;
			}
		}
		this->MoveTo(uAt, uRow);
		if(uAt >= uTextEnd && uEnd - uAt > 3)
		{
			this->SetColors(PLAIN_COLORS); //Erasing gives the line this background.
			this->Write("\x1B[K");
			break;
		}
		this->SetColors(Line[uAt] >> 8);
		this->Put(Line[uAt] & 0xFF);
		uAt++;
	}
	memcpy(pOld, Line, this->uColumns * sizeof(ushort));
}

//All lines move up by one, and the last one becomes empty. The terminal keeps the first one to scroll back to.
void TerminalScreen::ScrollUp(void)
{
	this->SetColors(PLAIN_COLORS);
	this->MoveTo(0, this->uRows - 1);
	this->Write("\n");
	const uint uKept = (this->uRows - 1) * this->uColumns;
	memmove(this->pShown, this->pShown + this->uColumns, uKept * sizeof(ushort));
	for(uint uColumn = 0; uColumn < this->uColumns; uColumn++)
	{
		this->pShown[uKept + uColumn] = BLANK_CELL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The first line to display, so that the end of the text can be seen, or the cursor if the terminal has less lines.
uint TerminalScreen::FindTop(const SYSCONSOLEINFO *pInfo)
{
	const uint uEnd = pInfo->uTopLine + pInfo->uHeight;
	if(this->uRows >= pInfo->uHeight)
	{
		return (uEnd - pInfo->uFirstLine > this->uRows) ? uEnd - this->uRows : pInfo->uFirstLine;
	}
	const uint uCursorEnd = pInfo->uTopLine + pInfo->uY + 1;
	return (uCursorEnd > pInfo->uTopLine + this->uRows) ? uCursorEnd - this->uRows : pInfo->uTopLine;
}

void TerminalScreen::PlaceCursor(const SYSCONSOLEINFO *pInfo)
{
	const uint uRow = pInfo->uTopLine + pInfo->uY - this->uTop;
	const bool bShow = pInfo->bCursor && uRow < this->uRows && pInfo->uX < this->uColumns;
	if(bShow)
	{
		this->MoveTo(pInfo->uX, uRow);
	}
	if(bShow != this->bCursorShown)
	{
		this->Write(bShow ? "\x1B[?25h" : "\x1B[?25l");
		this->bCursorShown = bShow;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TerminalScreen::Update(uint uProcessId, const SYSCONSOLEINFO *pInfo, bool *pAgain)
{
	*pAgain = false;
	const uint uNewTop = this->FindTop(pInfo);

	//Scrolling only when the lines that leave the terminal are still there: Cls also moves the top, but throws them away.
	const bool bScroll = !this->bDrawAll && uNewTop > this->uTop && this->uTop >= pInfo->uFirstLine;
	const uint uFrom = bScroll ? this->uTop : uNewTop;
	const uint uScreenEnd = pInfo->uTopLine + pInfo->uHeight;
	const uint uEnd = (uNewTop + this->uRows < uScreenEnd) ? uNewTop + this->uRows : uScreenEnd;
	const uint uLines = uEnd - uFrom;
	const uint uWidth = pInfo->uWidth;
	ushort *pLines = (ushort *)malloc(uLines * uWidth * sizeof(ushort));
	if(!pLines || !HostedConsole::ReadLines(uProcessId, uFrom, uLines, pLines))
	{
		//The first of them can be gone meanwhile, when an application prints a lot.
		*pAgain = pLines != NULL;
		free(pLines);
		return !this->bFailed;
	}

	if(this->bDrawAll)
	{
		this->uColors = TERMINAL_UNKNOWN;
		this->uCursorX = TERMINAL_UNKNOWN;
		this->SetColors(PLAIN_COLORS);
		this->Write("\x1B[2J");
		for(uint uCell = 0; uCell < this->uRows * this->uColumns; uCell++)
		{
			this->pShown[uCell] = BLANK_CELL;
		}
		this->bDrawAll = false;
	}
	if(bScroll)
	{
		//First what is on the terminal now, because some of that leaves it. Then a new line at the bottom each time.
		for(uint uRow = 0; uRow < this->uRows; uRow++)
		{
			this->DrawRow(uRow, (uRow < uLines) ? pLines + uRow * uWidth : NULL, uWidth);
		}
		for(uint uLine = this->uRows; uLine < uNewTop - uFrom + this->uRows; uLine++)
		{
			this->ScrollUp();
			this->DrawRow(this->uRows - 1, (uLine < uLines) ? pLines + uLine * uWidth : NULL, uWidth);
		}
	}
	else{
		for(uint uRow = 0; uRow < this->uRows; uRow++)
		{
			this->DrawRow(uRow, (uRow < uLines) ? pLines + uRow * uWidth : NULL, uWidth);
		}
	}
	free(pLines);
	this->uTop = uNewTop;
	this->PlaceCursor(pInfo);
	return this->Flush();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TerminalScreen::End(void)
{
	uint uLast = 0; //The last line with text.
	for(uint uCell = 0; this->pShown && !this->bDrawAll && uCell < this->uRows * this->uColumns; uCell++)
	{
		uLast = (this->pShown[uCell] != BLANK_CELL) ? uCell / this->uColumns : uLast;
	}
	this->MoveTo(0, uLast);
	this->Write("\x1B[0m\x1B[?25h\r\n");
	return this->Flush();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

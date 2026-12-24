////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CONSOLEVIEW_CPP_
#define _FORMS_CONSOLEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See ConsoleView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API/Clipboard.h"
#include "ConsoleView.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLINK_INTERVAL	500

//The colors of text mode, by number: see BLACK and so on in "../SysCall.H".
static const uint gColors[16] = {
	RGB(0, 0, 0), RGB(0, 0, 170), RGB(0, 170, 0), RGB(0, 170, 170),
	RGB(170, 0, 0), RGB(170, 0, 170), RGB(170, 85, 0), RGB(170, 170, 170),
	RGB(85, 85, 85), RGB(85, 85, 255), RGB(85, 255, 85), RGB(85, 255, 255),
	RGB(255, 85, 85), RGB(255, 85, 255), RGB(255, 255, 85), RGB(255, 255, 255)
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ConsoleView::ConsoleView(void)
{
	memset(&this->Info, 0, sizeof(this->Info));
	this->Info.uResult = PROCESS_NOT_FOUND;
	this->uProcessId = 0;
	this->uTop = 0;
	this->bFollow = true;
	this->bCursorOn = true;
	this->pCells = NULL;
	this->pNew = NULL;
	this->iCellRows = 0;
	this->pEditMenu = NULL;
	memset(&this->Options, 0, sizeof(this->Options));
	this->uSelectFrom = 0;
	this->uSelectTo = 0;
	this->bSelecting = false;

	this->SetTabStop(true);
	this->SetBackColor(gColors[BLACK]);
	this->Bar.SetTabStop(false);
	this->Bar.Scroll.Add(this, &ConsoleView::OnScroll);
	this->Add(&this->Bar);
	this->Blink.SetInterval(BLINK_INTERVAL);
	this->Blink.Tick.Add(this, &ConsoleView::OnBlink);
}

ConsoleView::~ConsoleView(void)
{
	if(this->uProcessId)
	{
		KillProcess(this->uProcessId);
	}
	free(this->pCells);
	free(this->pNew);
	delete this->pEditMenu;
}

void ConsoleView::SetScreenSize(int iColumns, int iLines)
{
	this->Options.uWidth = (ushort)iColumns;
	this->Options.uHeight = (ushort)iLines;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ConsoleView::Start(const char *sPath, const char *sArguments)
{
	const uint uResult = HostedConsole::Start(sPath, sArguments, &this->uProcessId, &this->Options);
	if(uResult != PROCESS_EXITED)
	{
		this->uProcessId = 0;
		return uResult;
	}
	this->Info.uResult = PROCESS_RUNNING;
	this->Blink.Start();
	this->Update();
	return uResult;
}

int ConsoleView::FullWidth(void)
{
	return this->Info.uWidth * CHAR_WIDTH + SCROLLBAR_SIZE;
}

int ConsoleView::FullHeight(void)
{
	return this->Info.uHeight * LINE_HEIGHT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ConsoleView::FollowTop(void)
{
	const uint uRows = this->Rows();
	const uint uEnd = this->Info.uTopLine + this->Info.uHeight;
	if(uRows >= this->Info.uHeight)
	{
		return (uEnd - this->Info.uFirstLine > uRows) ? uEnd - uRows : this->Info.uFirstLine;
	}
	//The screen does not fit: its start, or further down to the cursor.
	const uint uCursorEnd = this->Info.uTopLine + this->Info.uY + 1;
	return (uCursorEnd > this->Info.uTopLine + uRows) ? uCursorEnd - uRows : this->Info.uTopLine;
}

void ConsoleView::ConsoleChanged(uint uProcessId)
{
	if(uProcessId == this->uProcessId)
	{
		this->Update();
	}
}

void ConsoleView::Update(void)
{
	if(!this->uProcessId || !this->IsRunning())
	{
		return;
	}

	const SYSCONSOLEINFO Old = this->Info;
	if(!HostedConsole::GetInfo(this->uProcessId, &this->Info))
	{
		this->Info = Old; //Killed: what was seen last stays.
		this->Info.uResult = PROCESS_KILLED;
		this->InvalidateCursor();
		this->Ended.Raise(this);
		return;
	}

	if(Old.uX != this->Info.uX || Old.uTopLine + Old.uY != this->Info.uTopLine + this->Info.uY
		|| Old.bCursor != this->Info.bCursor)
	{
		const SYSCONSOLEINFO New = this->Info;
		this->Info = Old;
		this->InvalidateCursor();
		this->Info = New;
		this->bCursorOn = true; //While it moves.
	}
	this->ReadText();
	this->InvalidateCursor();
	if(Old.bGraphics != this->Info.bGraphics)
	{
		this->Invalidate();
	}
	if(!this->IsRunning())
	{
		this->Ended.Raise(this);
	}
}

void ConsoleView::ReadText(void)
{
	const int iRows = this->Rows();
	const uint uWidth = this->Info.uWidth;
	if(!uWidth || iRows <= 0)
	{
		return;
	}
	if(iRows != this->iCellRows)
	{
		free(this->pCells);
		free(this->pNew);
		this->pCells = (ushort *)calloc(iRows * uWidth, sizeof(ushort));
		this->pNew = (ushort *)calloc(iRows * uWidth, sizeof(ushort));
		this->iCellRows = (this->pCells && this->pNew) ? iRows : 0;
		this->Invalidate();
		if(!this->iCellRows)
		{
			return;
		}
	}

	const uint uFollow = this->FollowTop();
	if(this->bFollow || this->uTop > uFollow)
	{
		this->uTop = uFollow;
		this->bFollow = true;
	}
	if(this->uTop < this->Info.uFirstLine)
	{
		this->uTop = this->Info.uFirstLine;
	}
	const uint uEnd = this->Info.uTopLine + this->Info.uHeight;
	this->Bar.SetRange(uEnd - this->Info.uFirstLine, iRows);
	this->Bar.SetValue(this->uTop - this->Info.uFirstLine);

	//Below the end of the text it stays black.
	const uint uCount = (uEnd - this->uTop < (uint)iRows) ? uEnd - this->uTop : (uint)iRows;
	memset(this->pNew, 0, iRows * uWidth * sizeof(ushort));
	HostedConsole::ReadLines(this->uProcessId, this->uTop, uCount, this->pNew);
	for(int iRow = 0; iRow < iRows; iRow++)
	{
		if(memcmp(this->pCells + iRow * uWidth, this->pNew + iRow * uWidth, uWidth * sizeof(ushort)) != 0)
		{
			this->Invalidate(Rect(0, iRow * LINE_HEIGHT, this->iWidth - SCROLLBAR_SIZE, LINE_HEIGHT));
		}
	}
	ushort *pOld = this->pCells;
	this->pCells = this->pNew;
	this->pNew = pOld;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ConsoleView::ScrollTo(uint uLine)
{
	this->InvalidateCursor();
	this->uTop = uLine;
	this->bFollow = uLine >= this->FollowTop();
	if(this->uProcessId)
	{
		this->ReadText();
	}
	this->InvalidateCursor();
}

void ConsoleView::OnScroll(Component *pSender)
{
	this->ScrollTo(this->Info.uFirstLine + this->Bar.Value());
}

bool ConsoleView::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->Bar.SetValue(this->Bar.Value() + pMouse->iWheel * Application::Prefs()->WheelLines());
	this->OnScroll(&this->Bar);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Selecting text, and the clipboard:

ui64 ConsoleView::PlaceAt(int iX, int iY)
{
	const uint uEnd = this->Info.uTopLine + this->Info.uHeight;
	int iRow = iY / LINE_HEIGHT;
	int iColumn = (iX + CHAR_WIDTH / 2) / CHAR_WIDTH;	//The nearest place between two characters.
	iRow = (iY < 0) ? -1 : iRow;						//Outside of it: a line further, which scrolls while the mouse selects.
	iColumn = (iX < 0) ? 0 : (iColumn > this->Info.uWidth) ? this->Info.uWidth : iColumn;
	uint uLine = (iRow < 0 && this->uTop == this->Info.uFirstLine) ? this->uTop : this->uTop + iRow;
	uLine = (uLine >= uEnd) ? uEnd - 1 : uLine;
	return (ui64)uLine * CONSOLEVIEW_COLUMNS + iColumn;
}

bool ConsoleView::GetSelection(ui64 *pStart, ui64 *pEnd)
{
	*pStart = (this->uSelectFrom < this->uSelectTo) ? this->uSelectFrom : this->uSelectTo;
	*pEnd = (this->uSelectFrom < this->uSelectTo) ? this->uSelectTo : this->uSelectFrom;
	return *pStart != *pEnd;
}

void ConsoleView::Select(ui64 uFrom, ui64 uTo)
{
	if(uFrom != this->uSelectFrom || uTo != this->uSelectTo)
	{
		this->uSelectFrom = uFrom;
		this->uSelectTo = uTo;
		this->Invalidate();
	}
}

void ConsoleView::SelectAll(void)
{
	const uint uLastLine = this->Info.uTopLine + this->Info.uY;
	this->Select((ui64)this->Info.uFirstLine * CONSOLEVIEW_COLUMNS, (ui64)uLastLine * CONSOLEVIEW_COLUMNS + this->Info.uWidth);
}

bool ConsoleView::CanCopy(void)
{
	ui64 uStart, uEnd;
	return this->GetSelection(&uStart, &uEnd) && !this->Info.bGraphics;
}

bool ConsoleView::CanPaste(void)
{
	return this->uProcessId && this->IsRunning() && !this->Info.bGraphics && Clipboard::HasText();
}

//Without the spaces at the end of the lines. A line that fills the screen to its edge goes on in the next one, without a line break.
void ConsoleView::Copy(void)
{
	ui64 uStart, uEnd;
	if(!this->CanCopy() || !this->GetSelection(&uStart, &uEnd))
	{
		return;
	}
	uint uFirst = (uint)(uStart / CONSOLEVIEW_COLUMNS);
	const uint uLast = (uint)(uEnd / CONSOLEVIEW_COLUMNS);
	int iFrom = (int)(uStart % CONSOLEVIEW_COLUMNS);
	if(uFirst < this->Info.uFirstLine)
	{
		uFirst = this->Info.uFirstLine;	//Those before it are not kept any more.
		iFrom = 0;
	}
	const int iWidth = this->Info.uWidth;
	ushort *pLine = (ushort *)malloc(iWidth * sizeof(ushort));
	char *pText = (uLast >= uFirst) ? (char *)malloc((uLast - uFirst + 1) * (iWidth + 1)) : NULL;
	uint uLength = 0;
	for(uint uLine = uFirst; pLine && pText && uLine <= uLast; uLine++)
	{
		if(!HostedConsole::ReadLines(this->uProcessId, uLine, 1, pLine))
		{
			break;
		}
		int iTo = (uLine == uLast) ? (int)(uEnd % CONSOLEVIEW_COLUMNS) : iWidth;
		const bool bFull = iTo == iWidth && (pLine[iWidth - 1] & 0xFF) != ' ' && (pLine[iWidth - 1] & 0xFF) != 0;
		while(iTo > iFrom && ((pLine[iTo - 1] & 0xFF) == ' ' || (pLine[iTo - 1] & 0xFF) == 0))
		{
			iTo--;
		}
		for(int iColumn = iFrom; iColumn < iTo; iColumn++)
		{
			const char cChar = (char)(pLine[iColumn] & 0xFF);
			pText[uLength++] = (cChar == '\0') ? ' ' : cChar;
		}
		if(uLine < uLast && !bFull)
		{
			pText[uLength++] = '\n';
		}
		iFrom = 0;
	}
	if(uLength)
	{
		(void)Clipboard::SetText(pText, uLength);
	}
	free(pLine);
	free(pText);
	this->Select(0, 0);
}

//Where the application asks for a line of text, the kernel types it. Others get the key, like Edit.
void ConsoleView::Paste(void)
{
	if(this->CanPaste())
	{
		KEYPRESS Key;
		memset(&Key, 0, sizeof(Key));
		Key.uKey = KEY_V;
		Key.uModifiers = KEYMOD_CTRL;
		this->OnKeyDown(&Key);
	}
}

ContextMenu *ConsoleView::ClickMenu(void)
{
	if(this->GetContextMenu())
	{
		return this->GetContextMenu();
	}
	if(!this->pEditMenu)
	{
		this->pEditMenu = new EditMenu(this);
	}
	return this->pEditMenu;
}

void ConsoleView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && this->uProcessId && !this->Info.bGraphics)
	{
		const ui64 uPlace = this->PlaceAt(pMouse->iX, pMouse->iY);
		this->Select((pMouse->uModifiers & KEYMOD_SHIFT) ? this->uSelectFrom : uPlace, uPlace);
		this->bSelecting = true;
	}
}

void ConsoleView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(!this->bSelecting || !(pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		return;
	}
	if(pMouse->iY < 0 || pMouse->iY >= this->iHeight)
	{
		this->Bar.SetValue(this->Bar.Value() + (pMouse->iY < 0 ? -1 : 1));
		this->OnScroll(&this->Bar);
	}
	this->Select(this->uSelectFrom, this->PlaceAt(pMouse->iX, pMouse->iY));
}

void ConsoleView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bSelecting = false;
	}
}

//Selects the word, which is everything up to the next space: a path is one.
void ConsoleView::OnDoubleClick(void)
{
	const int iWidth = this->Info.uWidth;
	const int iRow = (int)(this->uSelectTo / CONSOLEVIEW_COLUMNS) - (int)this->uTop;
	int iStart = (int)(this->uSelectTo % CONSOLEVIEW_COLUMNS);
	if(iRow >= 0 && iRow < this->iCellRows)
	{
		const ushort *pLine = this->pCells + iRow * iWidth;
		int iEnd = iStart;
		while(iStart > 0 && (pLine[iStart - 1] & 0xFF) > ' ')
		{
			iStart--;
		}
		while(iEnd < iWidth && (pLine[iEnd] & 0xFF) > ' ')
		{
			iEnd++;
		}
		const ui64 uLine = (ui64)(this->uTop + iRow) * CONSOLEVIEW_COLUMNS;
		this->Select(uLine + iStart, uLine + iEnd);
	}
	Control::OnDoubleClick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ConsoleView::OnResize(void)
{
	this->Bar.SetBounds(this->iWidth - SCROLLBAR_SIZE, 0, SCROLLBAR_SIZE, this->iHeight);
	if(this->uProcessId)
	{
		this->ReadText();
	}
	Control::OnResize();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ConsoleView::OnKeyDown(const KEYPRESS *pKey)
{
	if((pKey->uModifiers & KEYMOD_SHIFT) && (pKey->uKey == KEY_PAGEUP || pKey->uKey == KEY_PAGEDOWN))
	{
		this->Bar.SetValue(this->Bar.Value() + ((pKey->uKey == KEY_PAGEUP) ? -this->Rows() : this->Rows()));
		this->OnScroll(&this->Bar);
		return true;
	}
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	if(bCtrl && (pKey->uKey == KEY_INSERT || (pKey->uKey == KEY_C && this->CanCopy())))
	{
		this->Copy(); //Also of a process that has exited.
		return true;
	}
	if(!this->uProcessId || !this->IsRunning())
	{
		return false;
	}
	if(this->Info.bGraphics)
	{
		if(pKey->uKey == KEY_RETURN)
		{
			ShowProcess(this->uProcessId); //The whole screen again.
		}
		return true;
	}
	if(!this->bFollow)
	{
		this->ScrollTo(this->FollowTop()); //To where it is typed.
	}
	if(pKey->cCharacter || bCtrl)
	{
		this->Select(0, 0);
	}
	if(bCtrl && pKey->uKey == KEY_C)
	{
		HostedConsole::Break(this->uProcessId);
	}
	else{
		HostedConsole::SendKey(this->uProcessId, pKey);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ConsoleView::OnGotFocus(void)
{
	this->InvalidateCursor();
	Control::OnGotFocus();
}

void ConsoleView::OnLostFocus(void)
{
	this->InvalidateCursor();
	Control::OnLostFocus();
}

void ConsoleView::OnBlink(Component *pSender)
{
	this->bCursorOn = !this->bCursorOn;
	this->InvalidateCursor();
	this->Update(); //Also when the event got lost, because too many came at once.
}

void ConsoleView::InvalidateCursor(void)
{
	const int iRow = (int)(this->Info.uTopLine + this->Info.uY - this->uTop);
	this->Invalidate(Rect(this->Info.uX * CHAR_WIDTH, iRow * LINE_HEIGHT, CHAR_WIDTH, LINE_HEIGHT));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ConsoleView::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	if(this->Info.bGraphics)
	{
		pPainter->DrawTextAligned(Rect(0, 0, this->iWidth - SCROLLBAR_SIZE, this->iHeight),
			"This application uses the whole screen, Enter displays it.", gColors[WHITE], TEXTALIGN_CENTER);
		return;
	}

	//Characters in a row with the same colors are drawn together.
	const Rect rClip = pPainter->Clip();
	const int iWidth = this->Info.uWidth;
	ui64 uSelectStart, uSelectEnd;
	const bool bSelected = this->GetSelection(&uSelectStart, &uSelectEnd);
	char sRun[256];
	for(int iRow = 0; iRow < this->iCellRows; iRow++)
	{
		const int iY = iRow * LINE_HEIGHT;
		if(iY >= rClip.Bottom() || iY + LINE_HEIGHT <= rClip.iY)
		{
			continue;
		}
		const ushort *pLine = this->pCells + iRow * iWidth;
		for(int iColumn = 0; iColumn < iWidth; )
		{
			const int iStart = iColumn;
			const uint uColors = pLine[iStart] >> 8;
			int iLength = 0;
			while(iColumn < iWidth && (uint)(pLine[iColumn] >> 8) == uColors && iLength < (int)sizeof(sRun) - 1)
			{
				const char c = (char)(pLine[iColumn++] & 0xFF);
				sRun[iLength++] = (c == '\0' || c == '\n') ? ' ' : c; //DrawText() stops at these.
			}
			sRun[iLength] = '\0';
			if(uColors >> 4)
			{
				pPainter->FillRect(iStart * CHAR_WIDTH, iY, iLength * CHAR_WIDTH, LINE_HEIGHT, gColors[uColors >> 4]);
			}
			pPainter->DrawText(NULL, iStart * CHAR_WIDTH, iY, sRun, gColors[uColors & 0x0F]);
		}

		//The part that is selected again, in other colors.
		const ui64 uLine = (ui64)(this->uTop + iRow) * CONSOLEVIEW_COLUMNS;
		if(!bSelected || uSelectEnd <= uLine || uSelectStart > uLine + iWidth)
		{
			continue;
		}
		const int iEnd = (uSelectEnd > uLine + iWidth) ? iWidth : (int)(uSelectEnd - uLine);
		for(int iStart = (uSelectStart < uLine) ? 0 : (int)(uSelectStart - uLine); iStart < iEnd; )
		{
			int iLength = 0;
			for(; iStart + iLength < iEnd && iLength < (int)sizeof(sRun) - 1; iLength++)
			{
				const char c = (char)(pLine[iStart + iLength] & 0xFF);
				sRun[iLength] = (c == '\0' || c == '\n') ? ' ' : c;
			}
			sRun[iLength] = '\0';
			pPainter->FillRect(iStart * CHAR_WIDTH, iY, iLength * CHAR_WIDTH, LINE_HEIGHT, COLOR_SELECT);
			pPainter->DrawText(NULL, iStart * CHAR_WIDTH, iY, sRun, COLOR_SELECT_TEXT);
			iStart += iLength;
		}
	}

	if(this->IsRunning() && this->Info.bCursor && this->bCursorOn && this->ShowsFocus())
	{
		const int iRow = (int)(this->Info.uTopLine + this->Info.uY - this->uTop);
		pPainter->FillRect(this->Info.uX * CHAR_WIDTH, iRow * LINE_HEIGHT + LINE_HEIGHT - 3, CHAR_WIDTH, 2, gColors[7]);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

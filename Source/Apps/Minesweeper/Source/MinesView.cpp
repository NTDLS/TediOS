////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MINESWEEPER_MINESVIEW_CPP_
#define _MINESWEEPER_MINESVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of MinesView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "MinesView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_CELL			RGB(192, 192, 192)
#define COLOR_CELL_LIGHT	RGB(250, 250, 250)
#define COLOR_CELL_DARK		RGB(128, 128, 128)
#define COLOR_OPEN			RGB(212, 212, 212)
#define COLOR_OPEN_LINE		RGB(170, 170, 170)
#define COLOR_EXPLODED		RGB(235, 40, 40)
#define COLOR_FLAG			RGB(210, 20, 20)
#define COLOR_MINE			RGB(20, 20, 20)
#define COLOR_CURSOR		RGB(0, 120, 215)
#define COLOR_DIGIT_ON		RGB(255, 40, 30)
#define COLOR_DIGIT_OFF		RGB(80, 10, 10)
#define COLOR_FACE_SKIN		RGB(255, 215, 50)

#define FACE_SIZE			30
#define DIGIT_WIDTH			14
#define DIGIT_HEIGHT		26

//The colors of the numbers 1 to 8, the ones that everybody knows.
static const uint gNumberColors[9] = {
	0, RGB(0, 0, 230), RGB(0, 120, 0), RGB(220, 0, 0), RGB(0, 0, 120), RGB(120, 0, 0), RGB(0, 120, 120), RGB(0, 0, 0), RGB(100, 100, 100)
};

//Which lines of a digit are lit, as bits: top, top left, top right, middle, bottom left, bottom right, bottom. The last is a minus.
static const byte gDigitLines[11] = { 0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F, 0x08 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MinesView::MinesView(void)
{
	this->OpenSound.Load("Minesweeper", "Open.wav");
	this->WonSound.Load("Minesweeper", "Won.wav");
	this->LostSound.Load("Minesweeper", "Explosion.wav");
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CELL);
	this->Clock.SetInterval(200);
	this->Clock.Tick.Add(this, &MinesView::OnTick);
	this->StartGame(9, 9, 10, 1);
}

void MinesView::StartGame(int iWidth, int iHeight, int iMines, uint uSeed)
{
	this->Field.Start(iWidth, iHeight, iMines, uSeed);
	this->Clock.Stop();
	this->iSeconds = 0;
	this->bLeftDown = false;
	this->bFaceDown = false;
	this->bFaceInside = false;
	this->iPressedX = -1;
	this->iPressedY = -1;
	this->iCursorX = iWidth / 2;
	this->iCursorY = iHeight / 2;
	this->bCursorShown = false;
	this->Invalidate();
}

int MinesView::Seconds(void)
{
	const int iTime = this->Clock.Enabled() ? (int)((GetTickCount() - this->uStarted) / 1000) : this->iSeconds;
	return (iTime > MINES_MAX_TIME) ? MINES_MAX_TIME : iTime;
}

void MinesView::OnTick(Component *pSender)
{
	//More often than once a second, so that no second is skipped. Only the part with the time is drawn.
	this->Invalidate(Rect(this->iWidth - MINES_MARGIN - 3 * DIGIT_WIDTH, 0, 3 * DIGIT_WIDTH, MINES_HEADER));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where things are.

Rect MinesView::FaceRect(void)
{
	return Rect((this->iWidth - FACE_SIZE) / 2, (MINES_HEADER - FACE_SIZE) / 2, FACE_SIZE, FACE_SIZE);
}

Rect MinesView::CellRect(int iX, int iY)
{
	return Rect(MINES_MARGIN + iX * MINES_CELL_SIZE, MINES_HEADER + iY * MINES_CELL_SIZE, MINES_CELL_SIZE, MINES_CELL_SIZE);
}

//The cell at a place in the control. False outside of the field.
bool MinesView::CellAt(int iX, int iY, int *pCellX, int *pCellY)
{
	*pCellX = GameMath::Floor((float)(iX - MINES_MARGIN) / MINES_CELL_SIZE);
	*pCellY = GameMath::Floor((float)(iY - MINES_HEADER) / MINES_CELL_SIZE);
	return this->Field.Contains(*pCellX, *pCellY);
}

//Draws a cell and its neighbours again.
void MinesView::InvalidateCells(int iX, int iY)
{
	const Rect rCell = this->CellRect(iX, iY);
	this->Invalidate(Rect(rCell.iX - MINES_CELL_SIZE, rCell.iY - MINES_CELL_SIZE, 3 * MINES_CELL_SIZE, 3 * MINES_CELL_SIZE));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Playing.

//What the left button or the space bar does: opens the cell, or what is around a number.
void MinesView::Act(int iX, int iY)
{
	const uint uBefore = this->Field.State();
	if(this->Field.Contains(iX, iY) && (this->Field.IsOpen(iX, iY) ? this->Field.OpenAround(iX, iY) : this->Field.Open(iX, iY)))
	{
		this->AfterMove(uBefore);
	}
}

//Starts the clock with the first cell, and stops it when the game is over. uBefore is the state before the move.
void MinesView::AfterMove(uint uBefore)
{
	this->Invalidate();
	const uint uState = this->Field.State();
	((uState == MINES_LOST) ? &this->LostSound : (uState == MINES_WON) ? &this->WonSound : &this->OpenSound)->Play();
	if(uBefore == MINES_READY)
	{
		this->uStarted = GetTickCount();
		this->Clock.Start();
	}
	if(this->Field.State() == MINES_WON || this->Field.State() == MINES_LOST)
	{
		this->iSeconds = this->Seconds();
		this->Clock.Stop();
		this->GameOver.Raise(this);
	}
}

//The cell that looks pressed in, -1 for none.
void MinesView::SetPressed(int iCellX, int iCellY)
{
	if(iCellX != this->iPressedX || iCellY != this->iPressedY)
	{
		if(this->iPressedX >= 0)
		{
			this->InvalidateCells(this->iPressedX, this->iPressedY);
		}
		this->iPressedX = iCellX;
		this->iPressedY = iCellY;
		if(iCellX >= 0)
		{
			this->InvalidateCells(iCellX, iCellY);
		}
	}
}

//The pressed cell itself when it is closed. When it is a number, the closed cells around it: those would be opened.
bool MinesView::LooksPressed(int iX, int iY)
{
	if(this->iPressedX < 0 || this->Field.HasFlag(iX, iY) || this->Field.IsOpen(iX, iY))
	{
		return false;
	}
	const int iFromX = GameMath::Abs(iX - this->iPressedX);
	const int iFromY = GameMath::Abs(iY - this->iPressedY);
	return (iFromX == 0 && iFromY == 0) || (this->Field.IsOpen(this->iPressedX, this->iPressedY) && iFromX <= 1 && iFromY <= 1);
}

void MinesView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	Control::OnMouseDown(pMouse);
	const bool bOver = this->Field.State() == MINES_WON || this->Field.State() == MINES_LOST;
	int iCellX;
	int iCellY;
	const bool bCell = this->CellAt(pMouse->iX, pMouse->iY, &iCellX, &iCellY);
	if(this->bCursorShown)
	{
		this->bCursorShown = false;
		this->InvalidateCells(this->iCursorX, this->iCursorY);
	}

	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		if(this->FaceRect().Contains(pMouse->iX, pMouse->iY))
		{
			this->bFaceDown = true;
			this->bFaceInside = true;
		}
		else if(bCell && !bOver)
		{
			this->bLeftDown = true;
			this->SetPressed(iCellX, iCellY);
		}
		this->Invalidate(this->FaceRect());
	}
	if((pMouse->uChanged & MOUSEBUTTON_RIGHT) && bCell && this->Field.ToggleFlag(iCellX, iCellY))
	{
		this->InvalidateCells(iCellX, iCellY);
		this->Invalidate(Rect(0, 0, this->iWidth / 2, MINES_HEADER)); //The number of mines that are left.
	}
}

void MinesView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	Control::OnMouseMove(pMouse);
	if(this->bLeftDown)
	{
		int iCellX;
		int iCellY;
		const bool bCell = this->CellAt(pMouse->iX, pMouse->iY, &iCellX, &iCellY);
		this->SetPressed(bCell ? iCellX : -1, bCell ? iCellY : -1);
	}
	if(this->bFaceDown && this->bFaceInside != this->FaceRect().Contains(pMouse->iX, pMouse->iY))
	{
		this->bFaceInside = !this->bFaceInside;
		this->Invalidate(this->FaceRect());
	}
}

void MinesView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	Control::OnMouseUp(pMouse);
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const bool bNewGame = this->bFaceDown && this->bFaceInside;
	const int iCellX = this->iPressedX;
	const int iCellY = this->iPressedY;
	this->bLeftDown = false;
	this->bFaceDown = false;
	this->SetPressed(-1, -1);
	this->Invalidate(this->FaceRect());
	if(bNewGame)
	{
		this->NewGame.Raise(this);
	}
	else if(iCellX >= 0)
	{
		this->Act(iCellX, iCellY);
	}
}

//The arrows move the cursor, the space bar does what the left button does, and F what the right one does.
bool MinesView::OnKeyDown(const KEYPRESS *pKey)
{
	int iX = this->iCursorX;
	int iY = this->iCursorY;
	bool bFlag = false;
	bool bOpen = false;
	switch(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT) ? 0 : pKey->uKey)
	{
		case KEY_ARROWLEFT: iX--; break;
		case KEY_ARROWRIGHT: iX++; break;
		case KEY_ARROWUP: iY--; break;
		case KEY_ARROWDOWN: iY++; break;
		case KEY_SPACE:
		case KEY_RETURN: bOpen = true; break;
		case KEY_F: bFlag = true; break;
		default: return Control::OnKeyDown(pKey);
	}
	if(!this->bCursorShown)
	{
		//The first key only displays where the cursor is.
		this->bCursorShown = true;
		this->InvalidateCells(iX, iY);
		return true;
	}
	if(this->Field.Contains(iX, iY))
	{
		this->InvalidateCells(this->iCursorX, this->iCursorY);
		this->iCursorX = iX;
		this->iCursorY = iY;
		this->InvalidateCells(iX, iY);
	}
	if(bOpen)
	{
		this->Act(this->iCursorX, this->iCursorY);
	}
	if(bFlag && this->Field.ToggleFlag(this->iCursorX, this->iCursorY))
	{
		this->Invalidate();
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//Looks raised, like a button. bPressed is the other way around.
static void PaintBevel(Painter *pPainter, const Rect &rArea, bool bPressed)
{
	const uint uLight = bPressed ? COLOR_CELL_DARK : COLOR_CELL_LIGHT;
	const uint uDark = bPressed ? COLOR_CELL_LIGHT : COLOR_CELL_DARK;
	for(int iLine = 0; iLine < 2; iLine++)
	{
		pPainter->FillRect(rArea.iX + iLine, rArea.iY + iLine, rArea.iWidth - 2 * iLine, 1, uLight);
		pPainter->FillRect(rArea.iX + iLine, rArea.iY + iLine, 1, rArea.iHeight - 2 * iLine, uLight);
		pPainter->FillRect(rArea.iX + iLine, rArea.Bottom() - 1 - iLine, rArea.iWidth - 2 * iLine, 1, uDark);
		pPainter->FillRect(rArea.Right() - 1 - iLine, rArea.iY + iLine, 1, rArea.iHeight - 2 * iLine, uDark);
	}
}

//Three digits made of lines, like those of a digital clock.
void MinesView::PaintNumber(Painter *pPainter, int iX, int iY, int iValue)
{
	pPainter->FillRect(iX, iY, 3 * DIGIT_WIDTH, DIGIT_HEIGHT, RGB(0, 0, 0));
	iValue = GameMath::Clamp(iValue, -99, 999);
	int iDigits[3] = { GameMath::Abs(iValue) / 100, (GameMath::Abs(iValue) / 10) % 10, GameMath::Abs(iValue) % 10 };
	if(iValue < 0)
	{
		iDigits[0] = 10; //The minus.
	}
	for(int iDigit = 0; iDigit < 3; iDigit++)
	{
		const int iLeft = iX + iDigit * DIGIT_WIDTH + 2;
		const int iTop = iY + 2;
		const Rect rLines[7] = {
			Rect(iLeft + 2, iTop, 6, 2), Rect(iLeft, iTop + 2, 2, 8), Rect(iLeft + 8, iTop + 2, 2, 8), Rect(iLeft + 2, iTop + 10, 6, 2),
			Rect(iLeft, iTop + 12, 2, 8), Rect(iLeft + 8, iTop + 12, 2, 8), Rect(iLeft + 2, iTop + 20, 6, 2)
		};
		for(int iLine = 0; iLine < 7; iLine++)
		{
			pPainter->FillRect(rLines[iLine], (gDigitLines[iDigits[iDigit]] & (1 << iLine)) ? COLOR_DIGIT_ON : COLOR_DIGIT_OFF);
		}
	}
}

//Smiles while playing, is surprised while the button is down, wears sunglasses after a win and is sad after a mine.
void MinesView::PaintFace(Painter *pPainter)
{
	const Rect rFace = this->FaceRect();
	const bool bPressed = this->bFaceDown && this->bFaceInside;
	pPainter->FillRect(rFace, COLOR_CELL);
	PaintBevel(pPainter, rFace, bPressed);
	const int iX = rFace.iX + FACE_SIZE / 2 + (bPressed ? 1 : 0);
	const int iY = rFace.iY + FACE_SIZE / 2 + (bPressed ? 1 : 0);
	const uint uBlack = RGB(0, 0, 0);
	pPainter->FillCircle(iX, iY, 11, uBlack);
	pPainter->FillCircle(iX, iY, 10, COLOR_FACE_SKIN);

	const uint uState = this->Field.State();
	if(uState == MINES_LOST)
	{
		for(int iEye = -4; iEye <= 4; iEye += 8)
		{
			pPainter->DrawLine(iX + iEye - 2, iY - 5, iX + iEye + 2, iY - 1, uBlack);
			pPainter->DrawLine(iX + iEye - 2, iY - 1, iX + iEye + 2, iY - 5, uBlack);
		}
		pPainter->FillRect(iX - 3, iY + 4, 7, 1, uBlack);
		pPainter->FillRect(iX - 5, iY + 5, 2, 2, uBlack);
		pPainter->FillRect(iX + 4, iY + 5, 2, 2, uBlack);
		return;
	}
	if(uState == MINES_WON)
	{
		pPainter->FillRect(iX - 9, iY - 4, 19, 1, uBlack);
		pPainter->FillRect(iX - 7, iY - 4, 6, 4, uBlack);
		pPainter->FillRect(iX + 2, iY - 4, 6, 4, uBlack);
	}
	else{
		pPainter->FillRect(iX - 5, iY - 4, 3, 3, uBlack);
		pPainter->FillRect(iX + 3, iY - 4, 3, 3, uBlack);
	}
	if(this->bLeftDown)
	{
		pPainter->FillCircle(iX, iY + 5, 3, uBlack);
		pPainter->FillCircle(iX, iY + 5, 2, COLOR_FACE_SKIN);
		return;
	}
	pPainter->FillRect(iX - 6, iY + 3, 2, 2, uBlack);
	pPainter->FillRect(iX + 5, iY + 3, 2, 2, uBlack);
	pPainter->FillRect(iX - 4, iY + 5, 9, 1, uBlack);
	pPainter->FillRect(iX - 3, iY + 6, 7, 1, uBlack);
}

//In the middle of the cell whose top left corner is at (iX, iY).
void MinesView::PaintMine(Painter *pPainter, int iX, int iY)
{
	const int iMiddle = MINES_CELL_SIZE / 2;
	pPainter->FillRect(iX + iMiddle - 8, iY + iMiddle, 17, 1, COLOR_MINE);
	pPainter->FillRect(iX + iMiddle, iY + iMiddle - 8, 1, 17, COLOR_MINE);
	pPainter->DrawLine(iX + iMiddle - 6, iY + iMiddle - 6, iX + iMiddle + 6, iY + iMiddle + 6, COLOR_MINE);
	pPainter->DrawLine(iX + iMiddle - 6, iY + iMiddle + 6, iX + iMiddle + 6, iY + iMiddle - 6, COLOR_MINE);
	pPainter->FillCircle(iX + iMiddle, iY + iMiddle, 5, COLOR_MINE);
	pPainter->FillRect(iX + iMiddle - 2, iY + iMiddle - 2, 2, 2, RGB(255, 255, 255));
}

void MinesView::PaintFlag(Painter *pPainter, int iX, int iY)
{
	pPainter->FillRect(iX + 13, iY + 5, 2, 12, COLOR_MINE);
	pPainter->FillRect(iX + 9, iY + 16, 8, 1, COLOR_MINE);
	pPainter->FillRect(iX + 7, iY + 17, 12, 2, COLOR_MINE);
	pPainter->FillTriangle(iX + 13, iY + 4, iX + 13, iY + 12, iX + 5, iY + 8, COLOR_FLAG);
}

void MinesView::PaintCell(Painter *pPainter, int iX, int iY)
{
	const Rect rCell = this->CellRect(iX, iY);
	const bool bLost = this->Field.State() == MINES_LOST;
	const bool bFlag = this->Field.HasFlag(iX, iY);
	const bool bMine = this->Field.IsMine(iX, iY);
	const bool bShowMine = bLost && bMine && !bFlag;

	if(this->Field.IsOpen(iX, iY) || bShowMine || this->LooksPressed(iX, iY))
	{
		pPainter->FillRect(rCell, this->Field.IsExploded(iX, iY) ? COLOR_EXPLODED : COLOR_OPEN);
		pPainter->FillRect(rCell.iX, rCell.iY, rCell.iWidth, 1, COLOR_OPEN_LINE);
		pPainter->FillRect(rCell.iX, rCell.iY, 1, rCell.iHeight, COLOR_OPEN_LINE);
		if(bShowMine)
		{
			this->PaintMine(pPainter, rCell.iX, rCell.iY);
		}
		else if(this->Field.IsOpen(iX, iY) && this->Field.Number(iX, iY) > 0)
		{
			const int iNumber = this->Field.Number(iX, iY);
			const char sNumber[2] = { (char)('0' + iNumber), '\0' };
			//Twice, next to each other: bold.
			pPainter->DrawText(rCell.iX + 8, rCell.iY + 5, sNumber, gNumberColors[iNumber]);
			pPainter->DrawText(rCell.iX + 9, rCell.iY + 5, sNumber, gNumberColors[iNumber]);
		}
	}
	else{
		pPainter->FillRect(rCell, COLOR_CELL);
		PaintBevel(pPainter, rCell, false);
		if(bFlag)
		{
			this->PaintFlag(pPainter, rCell.iX, rCell.iY);
			if(bLost && !bMine)
			{
				//A wrong one.
				for(int iThick = 0; iThick < 2; iThick++)
				{
					pPainter->DrawLine(rCell.iX + 4 + iThick, rCell.iY + 4, rCell.iX + 18 + iThick, rCell.iY + 18, COLOR_MINE);
					pPainter->DrawLine(rCell.iX + 4 + iThick, rCell.iY + 18, rCell.iX + 18 + iThick, rCell.iY + 4, COLOR_MINE);
				}
			}
		}
	}
	if(this->bCursorShown && iX == this->iCursorX && iY == this->iCursorY)
	{
		pPainter->DrawRect(rCell, COLOR_CURSOR);
		pPainter->DrawRect(rCell.iX + 1, rCell.iY + 1, rCell.iWidth - 2, rCell.iHeight - 2, COLOR_CURSOR);
	}
}

void MinesView::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const int iNumberY = (MINES_HEADER - DIGIT_HEIGHT) / 2;
	this->PaintNumber(pPainter, MINES_MARGIN, iNumberY, this->Field.MinesLeft());
	this->PaintNumber(pPainter, this->iWidth - MINES_MARGIN - 3 * DIGIT_WIDTH, iNumberY, this->Seconds());
	this->PaintFace(pPainter);

	const Rect rClip = pPainter->Clip();
	for(int iY = 0; iY < this->Field.Height(); iY++)
	{
		for(int iX = 0; iX < this->Field.Width(); iX++)
		{
			if(!this->CellRect(iX, iY).Intersect(rClip).IsEmpty())
			{
				this->PaintCell(pPainter, iX, iY);
			}
		}
	}
	pPainter->DrawRect(MINES_MARGIN - 1, MINES_HEADER - 1, this->Field.Width() * MINES_CELL_SIZE + 2,
		this->Field.Height() * MINES_CELL_SIZE + 2, COLOR_CELL_DARK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

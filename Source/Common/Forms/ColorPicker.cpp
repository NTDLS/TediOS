////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COLORPICKER_CPP_
#define _FORMS_COLORPICKER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ColorPicker, see ColorPicker.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "ColorPicker.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SQUARE_SIZE		22
#define SQUARE_STEP		26		//From one to the next.
#define SQUARES_WIDTH	(COLORPICKER_COLUMNS * SQUARE_STEP)
#define HEX_GAP			12

static const uint gDefaultColors[COLORPICKER_COLUMNS * COLORPICKER_ROWS] = {
	RGB(0, 0, 0), RGB(128, 128, 128), RGB(128, 0, 0), RGB(128, 128, 0), RGB(0, 128, 0), RGB(0, 128, 128), RGB(0, 0, 128), RGB(128, 0, 128),
	RGB(255, 255, 255), RGB(192, 192, 192), RGB(255, 0, 0), RGB(255, 255, 0), RGB(0, 255, 0), RGB(0, 255, 255), RGB(0, 0, 255), RGB(255, 0, 255)
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ColorSquares::ColorSquares(ColorPicker *pPicker)
{
	this->pPicker = pPicker;
	this->pColors = gDefaultColors;
	this->iCount = COLORPICKER_COLUMNS * COLORPICKER_ROWS;
	this->SetTabStop(true);
}

Rect ColorSquares::Square(int iIndex)
{
	return Rect((iIndex % COLORPICKER_COLUMNS) * SQUARE_STEP + 2, (iIndex / COLORPICKER_COLUMNS) * SQUARE_STEP + 2, SQUARE_SIZE, SQUARE_SIZE);
}

int ColorSquares::Selected(void)
{
	for(int iColor = 0; iColor < this->iCount; iColor++)
	{
		if(this->pColors[iColor] == this->pPicker->Color())
		{
			return iColor;
		}
	}
	return -1;
}

void ColorSquares::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->BackColor());
	const int iSelected = this->Selected();
	const bool bEnabled = this->Enabled();
	for(int iColor = 0; iColor < this->iCount; iColor++)
	{
		const Rect rSquare = this->Square(iColor);
		pPainter->FillRect(rSquare, this->pColors[iColor]);
		if(!bEnabled)
		{
			pPainter->BlendRect(rSquare, this->BackColor(), 170);
		}
		pPainter->DrawRect(rSquare, COLOR_BORDER);
		if(iColor == iSelected && bEnabled)
		{
			//Two frames: one of them can be seen on any color.
			pPainter->DrawRect(Rect(rSquare.iX - 2, rSquare.iY - 2, rSquare.iWidth + 4, rSquare.iHeight + 4), this->ShowsFocus() ? COLOR_SELECT : COLOR_TEXT);
			pPainter->DrawRect(Rect(rSquare.iX - 1, rSquare.iY - 1, rSquare.iWidth + 2, rSquare.iHeight + 2), this->ShowsFocus() ? COLOR_SELECT : COLOR_TEXT);
		}
	}
	if(iSelected < 0 && this->ShowsFocus())
	{
		pPainter->DrawFocusRect(0, 0, this->iWidth, this->iHeight, COLOR_TEXT);
	}
}

void ColorSquares::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	for(int iColor = 0; (pMouse->uChanged & MOUSEBUTTON_LEFT) && iColor < this->iCount; iColor++)
	{
		if(this->Square(iColor).Contains(pMouse->iX, pMouse->iY))
		{
			this->pPicker->SetColor(this->pColors[iColor]);
		}
	}
}

bool ColorSquares::OnKeyDown(const KEYPRESS *pKey)
{
	const int iSelected = this->Selected();
	int iNew = iSelected;
	switch(pKey->uKey)
	{
		case KEY_ARROWLEFT: iNew--; break;
		case KEY_ARROWRIGHT: iNew++; break;
		case KEY_ARROWUP: iNew -= COLORPICKER_COLUMNS; break;
		case KEY_ARROWDOWN: iNew += COLORPICKER_COLUMNS; break;
		default: return false;
	}
	iNew = (iSelected < 0) ? 0 : iNew;
	if(iNew >= 0 && iNew < this->iCount)
	{
		this->pPicker->SetColor(this->pColors[iNew]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ColorPicker::ColorPicker(void) : Squares(this)
{
	this->uColor = 0;
	this->bValid = true;
	this->bSetting = false;
	this->Squares.SetBounds(0, 0, SQUARES_WIDTH, COLORPICKER_ROWS * SQUARE_STEP);
	this->Hex.SetBounds(SQUARES_WIDTH + HEX_GAP, 1, COLORPICKER_WIDTH - SQUARES_WIDTH - HEX_GAP, 24);
	this->Hex.SetMaxLength(7);
	this->Hex.SetText("#000000");
	this->Hex.TextChanged.Add(this, &ColorPicker::OnTyped);
	this->Add(&this->Squares);
	this->Add(&this->Hex);
	this->SetSize(COLORPICKER_WIDTH, COLORPICKER_HEIGHT);
}

void ColorPicker::SetColors(const uint *pColors, int iCount)
{
	const int iMost = COLORPICKER_COLUMNS * COLORPICKER_ROWS;
	this->Squares.pColors = pColors;
	this->Squares.iCount = (iCount > iMost) ? iMost : iCount;
	this->Squares.Invalidate();
}

void ColorPicker::SetColor(uint uColor)
{
	const bool bChanged = uColor != this->uColor || !this->bValid;
	this->uColor = uColor;
	this->bValid = true;
	char sHex[12];
	snprintf(sHex, sizeof(sHex), "#%02X%02X%02X", (uColor >> 16) & 0xFF, (uColor >> 8) & 0xFF, uColor & 0xFF);
	this->bSetting = true;
	this->Hex.SetText(sHex);
	this->bSetting = false;
	this->Hex.SetForeColor(COLOR_PARENT);
	if(bChanged)
	{
		this->Squares.Invalidate();
		this->ColorChanged.Raise(this);
	}
}

//The text stays as it is typed: only a complete color is one.
void ColorPicker::OnTyped(Component *pSender)
{
	if(this->bSetting)
	{
		return;
	}
	uint uNew;
	this->bValid = SettingsFile::ParseColor(this->Hex.Text(), &uNew);
	this->Hex.SetForeColor(this->bValid ? COLOR_PARENT : COLOR_ERROR);
	if(this->bValid && uNew != this->uColor)
	{
		this->uColor = uNew;
		this->Squares.Invalidate();
		this->ColorChanged.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

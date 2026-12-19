////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PROGRESSBAR_CPP_
#define _FORMS_PROGRESSBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ProgressBar, see ProgressBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "ProgressBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_PROGRESS	RGB(6, 176, 37)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ProgressBar::ProgressBar(void)
{
	this->iMinimum = 0;
	this->iMaximum = 100;
	this->iValue = 0;
	this->bShowText = false;
	this->iHeight = 20;
}

void ProgressBar::SetRange(int iMinimum, int iMaximum)
{
	this->iMinimum = iMinimum;
	this->iMaximum = (iMaximum > iMinimum) ? iMaximum : iMinimum + 1;
	this->SetValue(this->iValue);
	this->Invalidate();
}

void ProgressBar::SetValue(int iValue)
{
	iValue = (iValue < this->iMinimum) ? this->iMinimum : (iValue > this->iMaximum) ? this->iMaximum : iValue;
	if(iValue != this->iValue)
	{
		this->iValue = iValue;
		this->Invalidate();
	}
}

void ProgressBar::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, RGB(230, 230, 230));
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
	//Scaled down, so that a large range, like the bytes of a disk, does not overflow.
	uint uRange = (uint)(this->iMaximum - this->iMinimum);
	uint uDone = (uint)(this->iValue - this->iMinimum);
	while(uRange > 0xFFFF)
	{
		uRange >>= 1;
		uDone >>= 1;
	}
	const int iInside = this->iWidth - 2;
	const int iFilled = (iInside > 0) ? (int)((uint)iInside * uDone / uRange) : 0;
	pPainter->FillRect(1, 1, iFilled, this->iHeight - 2, COLOR_PROGRESS);
	if(this->bShowText)
	{
		char sPercent[8];
		snprintf(sPercent, sizeof(sPercent), "%d%%", (int)(uDone * 100 / uRange));
		pPainter->DrawTextAligned(Rect(0, 0, this->iWidth, this->iHeight), sPercent, COLOR_TEXT, TEXTALIGN_CENTER);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

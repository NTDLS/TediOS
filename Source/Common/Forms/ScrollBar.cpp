////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SCROLLBAR_CPP_
#define _FORMS_SCROLLBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ScrollBar, see ScrollBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "ScrollBar.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ARROW_SIZE		SCROLLBAR_SIZE
#define MIN_THUMB		12

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ScrollBar::ScrollBar(bool bVertical)
{
	this->bVertical = bVertical;
	this->iMaximum = 0;
	this->iPage = 0;
	this->iValue = 0;
	this->iSmallChange = 1;
	this->iDragOffset = -1;
	this->iWidth = bVertical ? SCROLLBAR_SIZE : 100;
	this->iHeight = bVertical ? 100 : SCROLLBAR_SIZE;
}

void ScrollBar::SetRange(int iMaximum, int iPage)
{
	iMaximum = (iMaximum < 0) ? 0 : iMaximum;
	iPage = (iPage < 1) ? 1 : iPage;
	if(iMaximum != this->iMaximum || iPage != this->iPage)
	{
		this->iMaximum = iMaximum;
		this->iPage = iPage;
		this->SetValue(this->iValue);
		this->Invalidate();
	}
}

void ScrollBar::SetValue(int iValue)
{
	const int iLast = (this->iMaximum > this->iPage) ? this->iMaximum - this->iPage : 0;
	iValue = (iValue > iLast) ? iLast : iValue;
	iValue = (iValue < 0) ? 0 : iValue;
	if(iValue != this->iValue)
	{
		this->iValue = iValue;
		this->Invalidate();
	}
}

void ScrollBar::ScrollTo(int iValue)
{
	const int iOld = this->iValue;
	this->SetValue(iValue);
	if(this->iValue != iOld)
	{
		this->Scroll.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ScrollBar::Track(void)
{
	const int iTrack = this->Length() - 2 * ARROW_SIZE;
	return (iTrack > 0) ? iTrack : 0;
}

void ScrollBar::Thumb(int *pStart, int *pSize)
{
	const int iTrack = this->Track();
	if(!this->IsNeeded() || iTrack < MIN_THUMB)
	{
		*pStart = 0;
		*pSize = 0;
		return;
	}
	int iSize = iTrack * this->iPage / this->iMaximum;
	iSize = (iSize < MIN_THUMB) ? MIN_THUMB : iSize;
	const int iRange = this->iMaximum - this->iPage;
	*pStart = (iTrack - iSize) * this->iValue / iRange;
	*pSize = iSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ScrollBar::PaintArrow(Painter *pPainter, int iAt, bool bForward)
{
	const int iX = this->bVertical ? 0 : iAt;
	const int iY = this->bVertical ? iAt : 0;
	pPainter->FillRect(iX, iY, ARROW_SIZE, ARROW_SIZE, COLOR_SCROLL);
	const uint uColor = (this->IsNeeded() && this->Enabled()) ? RGB(96, 96, 96) : COLOR_THUMB;
	for(int iLine = 0; iLine < 4; iLine++)
	{
		const int iSpread = bForward ? 3 - iLine : iLine;
		if(this->bVertical)
		{
			pPainter->FillRect(iX + 8 - iSpread - 1, iY + 6 + iLine, 2 * iSpread + 2, 1, uColor);
		}
		else{
			pPainter->FillRect(iX + 6 + iLine, iY + 8 - iSpread - 1, 1, 2 * iSpread + 2, uColor);
		}
	}
}

void ScrollBar::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_SCROLL);
	this->PaintArrow(pPainter, 0, false);
	this->PaintArrow(pPainter, this->Length() - ARROW_SIZE, true);
	int iStart;
	int iSize;
	this->Thumb(&iStart, &iSize);
	if(iSize)
	{
		const uint uColor = (this->iDragOffset >= 0) ? RGB(130, 130, 130) : COLOR_THUMB;
		if(this->bVertical)
		{
			pPainter->FillRect(2, ARROW_SIZE + iStart, this->iWidth - 4, iSize, uColor);
		}
		else{
			pPainter->FillRect(ARROW_SIZE + iStart, 2, iSize, this->iHeight - 4, uColor);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ScrollBar::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || !this->IsNeeded())
	{
		return;
	}
	const int iAt = this->bVertical ? pMouse->iY : pMouse->iX;
	if(iAt < ARROW_SIZE)
	{
		this->ScrollTo(this->iValue - this->iSmallChange);
		return;
	}
	if(iAt >= this->Length() - ARROW_SIZE)
	{
		this->ScrollTo(this->iValue + this->iSmallChange);
		return;
	}
	int iStart;
	int iSize;
	this->Thumb(&iStart, &iSize);
	const int iInTrack = iAt - ARROW_SIZE;
	if(iInTrack < iStart)
	{
		this->ScrollTo(this->iValue - this->iPage);
	}
	else if(iInTrack >= iStart + iSize)
	{
		this->ScrollTo(this->iValue + this->iPage);
	}
	else{
		this->iDragOffset = iInTrack - iStart;
		this->Invalidate();
	}
}

void ScrollBar::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->iDragOffset < 0)
	{
		return;
	}
	int iStart;
	int iSize;
	this->Thumb(&iStart, &iSize);
	const int iRoom = this->Track() - iSize;
	if(iRoom <= 0)
	{
		return;
	}
	const int iAt = (this->bVertical ? pMouse->iY : pMouse->iX) - ARROW_SIZE - this->iDragOffset;
	const int iRange = this->iMaximum - this->iPage;
	this->ScrollTo((iAt * iRange + iRoom / 2) / iRoom);
}

void ScrollBar::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(this->iDragOffset >= 0)
	{
		this->iDragOffset = -1;
		this->Invalidate();
	}
}

bool ScrollBar::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->IsNeeded())
	{
		return false;
	}
	this->ScrollTo(this->iValue + pMouse->iWheel * Application::Prefs()->WheelLines() * this->iSmallChange);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

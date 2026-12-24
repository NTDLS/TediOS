////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SPLITTER_CPP_
#define _FORMS_SPLITTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Splitter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Splitter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Splitter::Splitter(bool bVertical)
{
	this->bVertical = bVertical;
	this->bDragging = false;
	this->iGrab = 0;
	this->iPosition = 0;
	this->iMinimum = 0;
	this->iMaximum = 0x7FFFFFFF;
	this->iWidth = SPLITTER_SIZE;
	this->iHeight = SPLITTER_SIZE;
}

void Splitter::SetLimits(int iMinimum, int iMaximum)
{
	this->iMinimum = iMinimum;
	this->iMaximum = (iMaximum < iMinimum) ? iMinimum : iMaximum;
}

void Splitter::OnPaint(Painter *pPainter)
{
	const bool bHot = this->bDragging || this->IsMouseOver();
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, bHot ? COLOR_BUTTON_PRESSED : this->BackColor());
}

void Splitter::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bDragging = true;
		this->iGrab = this->bVertical ? pMouse->iX : pMouse->iY;
	}
}

void Splitter::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(!this->bDragging || !(pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const int iOld = this->bVertical ? this->iX : this->iY;
	int iNew = iOld + (this->bVertical ? pMouse->iX : pMouse->iY) - this->iGrab;
	iNew = (iNew > this->iMaximum) ? this->iMaximum : iNew;
	iNew = (iNew < this->iMinimum) ? this->iMinimum : iNew;
	if(iNew != iOld)
	{
		this->iPosition = iNew;
		this->Moved.Raise(this);
	}
}

void Splitter::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bDragging = false;
		this->Invalidate();
	}
}

void Splitter::OnMouseEnter(void)
{
	this->Invalidate();
}

void Splitter::OnMouseLeave(void)
{
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SLIDER_CPP_
#define _FORMS_SLIDER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Slider.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Slider.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KNOB_WIDTH		10
#define KNOB_HEIGHT		18
#define TRACK_HEIGHT		4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Slider::Slider(void)
{
	this->iMinimum = 0;
	this->iMaximum = 100;
	this->iSmallStep = 1;
	this->iLargeStep = 10;
	this->iValue = 0;
	this->bDragging = false;
	this->iWidth = 160;
	this->iHeight = 24;
	this->SetTabStop(true);
}

int Slider::Track(void)
{
	return (this->iWidth > KNOB_WIDTH) ? this->iWidth - KNOB_WIDTH : 1;
}

int Slider::Clamp(long iValue)
{
	return (iValue < this->iMinimum) ? this->iMinimum : (iValue > this->iMaximum) ? this->iMaximum : (int)iValue;
}

void Slider::SetRange(int iMinimum, int iMaximum)
{
	this->iMinimum = iMinimum;
	this->iMaximum = (iMaximum > iMinimum) ? iMaximum : iMinimum;
	this->iValue = this->Clamp(this->iValue);
	this->Invalidate();
}

void Slider::SetSteps(int iSmall, int iLarge)
{
	this->iSmallStep = iSmall;
	this->iLargeStep = iLarge;
}

void Slider::SetValue(int iValue)
{
	const int iNew = this->Clamp(iValue);
	if(iNew != this->iValue)
	{
		this->iValue = iNew;
		this->Invalidate();
	}
}

bool Slider::MoveTo(long iValue)
{
	const int iNew = this->Clamp(iValue);
	if(iNew == this->iValue)
	{
		return false;
	}
	this->SetValue(iNew);
	this->Changed.Raise(this);
	return true;
}

//The middle of the knob goes to the mouse.
void Slider::MoveToMouse(int iX)
{
	const int iTrack = this->Track();
	const long iRange = (long)this->iMaximum - this->iMinimum;
	int iAt = iX - KNOB_WIDTH / 2;
	iAt = (iAt < 0) ? 0 : (iAt > iTrack) ? iTrack : iAt;
	(void)this->MoveTo(this->iMinimum + (iRange * iAt + iTrack / 2) / iTrack);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Slider::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const bool bEnabled = this->Enabled();
	const long iRange = (long)this->iMaximum - this->iMinimum;
	const int iKnob = iRange ? (int)(((long)this->iValue - this->iMinimum) * this->Track() / iRange) : 0;
	const int iLine = (this->iHeight - TRACK_HEIGHT) / 2;
	pPainter->FillRect(KNOB_WIDTH / 2, iLine, this->Track(), TRACK_HEIGHT, COLOR_BORDER);
	pPainter->FillRect(KNOB_WIDTH / 2, iLine, iKnob, TRACK_HEIGHT, bEnabled ? COLOR_SELECT : COLOR_BORDER);
	const bool bHot = bEnabled && (this->IsMouseOver() || this->bDragging);
	const int iTop = (this->iHeight - KNOB_HEIGHT) / 2;
	pPainter->FillRect(iKnob, iTop, KNOB_WIDTH, KNOB_HEIGHT, this->bDragging ? COLOR_BUTTON_PRESSED : bHot ? COLOR_BUTTON_HOT : COLOR_BUTTON);
	pPainter->DrawRect(iKnob, iTop, KNOB_WIDTH, KNOB_HEIGHT, (bHot || this->ShowsFocus()) ? COLOR_SELECT : COLOR_BUTTON_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Slider::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bDragging = true;
		this->MoveToMouse(pMouse->iX);
		this->Invalidate();
	}
}

void Slider::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->bDragging)
	{
		this->MoveToMouse(pMouse->iX);
	}
}

void Slider::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && this->bDragging)
	{
		this->bDragging = false;
		this->Invalidate();
		this->Chosen.Raise(this);
	}
}

//Up is more.
bool Slider::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->bDragging && this->MoveTo(this->iValue - (long)pMouse->iWheel * this->iSmallStep))
	{
		this->Chosen.Raise(this);
	}
	return true;
}

bool Slider::OnKeyDown(const KEYPRESS *pKey)
{
	if((pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) || this->bDragging)
	{
		return false;
	}
	long iNew = this->iValue;
	switch(pKey->uKey)
	{
		case KEY_ARROWLEFT:
		case KEY_ARROWDOWN: iNew -= this->iSmallStep; break;
		case KEY_ARROWRIGHT:
		case KEY_ARROWUP: iNew += this->iSmallStep; break;
		case KEY_PAGEDOWN: iNew -= this->iLargeStep; break;
		case KEY_PAGEUP: iNew += this->iLargeStep; break;
		case KEY_HOME: iNew = this->iMinimum; break;
		case KEY_END: iNew = this->iMaximum; break;
		default: return false;
	}
	if(this->MoveTo(iNew))
	{
		this->Chosen.Raise(this);
	}
	return true;
}

void Slider::OnMouseEnter(void)
{
	this->Invalidate();
}

void Slider::OnMouseLeave(void)
{
	this->Invalidate();
}

void Slider::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void Slider::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

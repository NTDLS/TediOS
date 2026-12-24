////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TABSTRIP_CPP_
#define _FORMS_TABSTRIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TabStrip.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "TabStrip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TAB_ROOM	12		//At both sides of the text.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TabStrip::TabStrip(void)
{
	this->iCount = 0;
	this->iSelected = 0;
	this->iWidth = 200;
	this->iHeight = TABSTRIP_HEIGHT;
	this->SetTabStop(true);
}

int TabStrip::Add(const char *sText)
{
	if(this->iCount == TABSTRIP_MAX_TABS)
	{
		return -1;
	}
	snprintf(this->sTexts[this->iCount], TABSTRIP_TEXT_SIZE, "%s", sText);
	this->Invalidate();
	return this->iCount++;
}

void TabStrip::Clear(void)
{
	this->iCount = 0;
	this->iSelected = 0;
	this->Invalidate();
}

int TabStrip::TabWidth(int iIndex)
{
	return Painter::TextWidth(this->sTexts[iIndex]) + 2 * TAB_ROOM;
}

int TabStrip::TabsWidth(void)
{
	int iTotal = 0;
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		iTotal += this->TabWidth(iIndex);
	}
	return iTotal;
}

void TabStrip::SetSelectedIndex(int iIndex)
{
	if(iIndex >= 0 && iIndex < this->iCount && iIndex != this->iSelected)
	{
		this->iSelected = iIndex;
		this->Invalidate();
		this->SelectedIndexChanged.Raise(this);
	}
}

void TabStrip::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	int iX = 0;
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		const int iTab = this->TabWidth(iIndex);
		const bool bSelected = iIndex == this->iSelected;
		if(bSelected)
		{
			//White, like what is under it, with a line in the color of the selection at the top.
			pPainter->FillRect(iX, 0, iTab, this->iHeight, COLOR_WINDOW);
			pPainter->DrawRect(iX, 0, iTab, this->iHeight + 1, COLOR_BORDER);
			pPainter->FillRect(iX, 0, iTab, 2, COLOR_SELECT);
		}
		pPainter->DrawTextAligned(Rect(iX, 1, iTab, this->iHeight - 1), this->sTexts[iIndex], this->Enabled() ? this->ForeColor() : COLOR_GRAY_TEXT,
			TEXTALIGN_CENTER);
		if(bSelected && this->ShowsFocus())
		{
			pPainter->DrawFocusRect(iX + 4, 4, iTab - 8, this->iHeight - 7, COLOR_GRAY_TEXT);
		}
		iX += iTab;
	}
}

void TabStrip::OnMouseDown(const MOUSEEVENT *pMouse)
{
	int iX = 0;
	for(int iIndex = 0; iIndex < this->iCount && (pMouse->uChanged & MOUSEBUTTON_LEFT); iIndex++)
	{
		const int iTab = this->TabWidth(iIndex);
		if(pMouse->iX >= iX && pMouse->iX < iX + iTab)
		{
			this->SetSelectedIndex(iIndex);
			return;
		}
		iX += iTab;
	}
}

bool TabStrip::OnKeyDown(const KEYPRESS *pKey)
{
	if((pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) || (pKey->uKey != KEY_ARROWLEFT && pKey->uKey != KEY_ARROWRIGHT))
	{
		return false;
	}
	this->SetSelectedIndex(this->iSelected + ((pKey->uKey == KEY_ARROWRIGHT) ? 1 : -1));
	return true;
}

void TabStrip::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void TabStrip::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

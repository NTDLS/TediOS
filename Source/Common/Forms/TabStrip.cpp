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

#define TAB_ROOM		12		//At both sides of the text.
#define CLOSE_SIZE		14		//The square of the "x", at the right of the text.
#define CLOSE_MARGIN	6		//Between the "x" and the end of the tab.
#define ARROW_WIDTH		18
#define SCROLL_STEP		80

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TabStrip::TabStrip(void)
{
	this->pTabs = NULL;
	this->iCount = 0;
	this->iCapacity = 0;
	this->iSelected = 0;
	this->iScroll = 0;
	this->iClosing = -1;
	this->iHotClose = -1;
	this->bCloseButtons = false;
	this->iWidth = 200;
	this->iHeight = TABSTRIP_HEIGHT;
	this->SetTabStop(true);
}

TabStrip::~TabStrip(void)
{
	free(this->pTabs);
}

int TabStrip::Add(const char *sText)
{
	if(this->iCount == this->iCapacity)
	{
		const int iNew = this->iCapacity ? this->iCapacity * 2 : 8;
		TAB *pNew = (TAB *)realloc(this->pTabs, iNew * sizeof(TAB));
		if(!pNew)
		{
			return -1;
		}
		this->pTabs = pNew;
		this->iCapacity = iNew;
	}
	snprintf(this->pTabs[this->iCount].sText, TABSTRIP_TEXT_SIZE, "%s", sText);
	this->Invalidate();
	return this->iCount++;
}

void TabStrip::Remove(int iIndex)
{
	if(iIndex < 0 || iIndex >= this->iCount)
	{
		return;
	}
	this->iCount--;
	memmove(&this->pTabs[iIndex], &this->pTabs[iIndex + 1], (this->iCount - iIndex) * sizeof(TAB));
	this->iHotClose = -1;
	const bool bSelected = iIndex == this->iSelected;
	if(iIndex < this->iSelected || (this->iSelected == this->iCount && this->iSelected > 0))
	{
		this->iSelected--;
	}
	this->ScrollTo(this->iScroll);
	this->ShowSelected();
	this->Invalidate();
	if(bSelected && this->iCount)
	{
		this->SelectedIndexChanged.Raise(this);
	}
}

void TabStrip::SetTabText(int iIndex, const char *sText)
{
	if(iIndex >= 0 && iIndex < this->iCount && strcmp(this->pTabs[iIndex].sText, sText) != 0)
	{
		snprintf(this->pTabs[iIndex].sText, TABSTRIP_TEXT_SIZE, "%s", sText);
		this->ScrollTo(this->iScroll); //It has another width now.
		this->ShowSelected();
		this->Invalidate();
	}
}

const char *TabStrip::TabText(int iIndex)
{
	return (iIndex >= 0 && iIndex < this->iCount) ? this->pTabs[iIndex].sText : "";
}

void TabStrip::SetCloseButtons(bool bShow)
{
	this->bCloseButtons = bShow;
	this->Invalidate();
}

void TabStrip::Clear(void)
{
	this->iCount = 0;
	this->iSelected = 0;
	this->iScroll = 0;
	this->iHotClose = -1;
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int TabStrip::TabWidth(int iIndex)
{
	return Painter::TextWidth(this->pTabs[iIndex].sText) + 2 * TAB_ROOM + (this->bCloseButtons ? CLOSE_SIZE : 0);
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

int TabStrip::Room(void)
{
	return (this->TabsWidth() > this->iWidth) ? this->iWidth - 2 * ARROW_WIDTH : this->iWidth;
}

void TabStrip::ScrollTo(int iTo)
{
	const int iMost = this->TabsWidth() - this->Room();
	iTo = (iTo > iMost) ? iMost : iTo;
	iTo = (iTo < 0) ? 0 : iTo;
	if(iTo != this->iScroll)
	{
		this->iScroll = iTo;
		this->Invalidate();
	}
}

void TabStrip::ShowSelected(void)
{
	int iStart = 0;
	for(int iIndex = 0; iIndex < this->iSelected; iIndex++)
	{
		iStart += this->TabWidth(iIndex);
	}
	if(this->iSelected < this->iCount)
	{
		const int iEnd = iStart + this->TabWidth(this->iSelected);
		if(iEnd - this->iScroll > this->Room())
		{
			this->ScrollTo(iEnd - this->Room());
		}
		if(iStart < this->iScroll)
		{
			this->ScrollTo(iStart);
		}
	}
}

void TabStrip::SetSelectedIndex(int iIndex)
{
	if(iIndex >= 0 && iIndex < this->iCount && iIndex != this->iSelected)
	{
		this->iSelected = iIndex;
		this->ShowSelected();
		this->Invalidate();
		this->SelectedIndexChanged.Raise(this);
	}
}

int TabStrip::TabAt(int iX, int iY, bool *pOnClose)
{
	*pOnClose = false;
	if(iX >= this->Room())
	{
		return -1;
	}
	int iTabX = -this->iScroll;
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		const int iTab = this->TabWidth(iIndex);
		if(iX >= iTabX && iX < iTabX + iTab)
		{
			const int iClose = iTabX + iTab - CLOSE_MARGIN - CLOSE_SIZE;
			*pOnClose = this->bCloseButtons && Rect(iClose, (this->iHeight - CLOSE_SIZE) / 2, CLOSE_SIZE, CLOSE_SIZE).Contains(iX, iY);
			return iIndex;
		}
		iTabX += iTab;
	}
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TabStrip::PaintArrow(Painter *pPainter, int iX, bool bLeft)
{
	const bool bMore = bLeft ? this->iScroll > 0 : this->iScroll < this->TabsWidth() - this->Room();
	const int iMiddle = this->iHeight / 2;
	const int iTip = iX + (bLeft ? 6 : ARROW_WIDTH - 7);
	const int iBack = iX + (bLeft ? 11 : ARROW_WIDTH - 12);
	pPainter->FillRect(iX, 0, ARROW_WIDTH, this->iHeight, this->BackColor());
	pPainter->FillTriangle(iTip, iMiddle, iBack, iMiddle - 5, iBack, iMiddle + 5, bMore ? this->ForeColor() : COLOR_BORDER);
}

void TabStrip::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	int iX = -this->iScroll;
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		const int iTab = this->TabWidth(iIndex);
		const bool bSelected = iIndex == this->iSelected;
		if(bSelected)
		{
			//White, like what is under it, with a line in the color of the selection at the top.
			pPainter->FillRect(iX, 0, iTab, this->iHeight, COLOR_CONTENT);
			pPainter->DrawRect(iX, 0, iTab, this->iHeight + 1, COLOR_BORDER);
			pPainter->FillRect(iX, 0, iTab, 2, COLOR_SELECT);
		}
		pPainter->DrawTextAligned(Rect(iX, 1, iTab - (this->bCloseButtons ? CLOSE_SIZE : 0), this->iHeight - 1), this->pTabs[iIndex].sText,
			this->Enabled() ? this->ForeColor() : COLOR_GRAY_TEXT, TEXTALIGN_CENTER);
		if(this->bCloseButtons && (bSelected || iIndex == this->iHotClose))
		{
			const int iClose = iX + iTab - CLOSE_MARGIN - CLOSE_SIZE;
			const int iTop = (this->iHeight - CLOSE_SIZE) / 2 + 1;
			if(iIndex == this->iHotClose)
			{
				pPainter->FillRect(iClose, iTop, CLOSE_SIZE, CLOSE_SIZE, COLOR_BORDER);
			}
			for(int iLine = 0; iLine < 2; iLine++) //Two pixels wide.
			{
				pPainter->DrawLine(iClose + 3 + iLine, iTop + 3, iClose + 9 + iLine, iTop + 9, this->ForeColor());
				pPainter->DrawLine(iClose + 9 + iLine, iTop + 3, iClose + 3 + iLine, iTop + 9, this->ForeColor());
			}
		}
		if(bSelected && this->ShowsFocus())
		{
			pPainter->DrawFocusRect(iX + 4, 4, iTab - 8, this->iHeight - 7, COLOR_GRAY_TEXT);
		}
		iX += iTab;
	}
	if(this->Room() < this->iWidth)
	{
		this->PaintArrow(pPainter, this->iWidth - 2 * ARROW_WIDTH, true);
		this->PaintArrow(pPainter, this->iWidth - ARROW_WIDTH, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TabStrip::OnMouseDown(const MOUSEEVENT *pMouse)
{
	bool bClose;
	const int iTab = this->TabAt(pMouse->iX, pMouse->iY, &bClose);
	if(iTab >= 0)
	{
		if((pMouse->uChanged & MOUSEBUTTON_MIDDLE) ? this->bCloseButtons : (bClose && (pMouse->uChanged & MOUSEBUTTON_LEFT)))
		{
			this->iClosing = iTab;
			this->CloseClicked.Raise(this);
			return;
		}
		this->SetSelectedIndex(iTab); //Also with the right button: a menu is for the selected one.
	}
	else if((pMouse->uChanged & MOUSEBUTTON_LEFT) && pMouse->iX >= this->Room())
	{
		this->ScrollTo(this->iScroll + ((pMouse->iX < this->iWidth - ARROW_WIDTH) ? -SCROLL_STEP : SCROLL_STEP));
	}
}

void TabStrip::OnMouseMove(const MOUSEEVENT *pMouse)
{
	bool bClose;
	const int iTab = this->TabAt(pMouse->iX, pMouse->iY, &bClose);
	const int iHot = bClose ? iTab : -1;
	if(iHot != this->iHotClose)
	{
		this->iHotClose = iHot;
		this->Invalidate();
	}
}

void TabStrip::OnMouseLeave(void)
{
	if(this->iHotClose >= 0)
	{
		this->iHotClose = -1;
		this->Invalidate();
	}
	Control::OnMouseLeave();
}

bool TabStrip::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(this->Room() == this->iWidth)
	{
		return false;
	}
	this->ScrollTo(this->iScroll + pMouse->iWheel * SCROLL_STEP);
	return true;
}

void TabStrip::OnResize(void)
{
	Control::OnResize();
	this->ScrollTo(this->iScroll);
	this->ShowSelected();
}

void TabStrip::OnFontChanged(void)
{
	Control::OnFontChanged();
	this->ScrollTo(this->iScroll);
	this->ShowSelected();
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

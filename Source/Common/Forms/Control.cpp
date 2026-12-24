////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CONTROL_CPP_
#define _FORMS_CONTROL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Control.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Form.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Control::Control(void)
{
	this->iX = 0;
	this->iY = 0;
	this->iWidth = 100;
	this->iHeight = 24;
	this->pParent = NULL;
	this->pFirstChild = NULL;
	this->pLastChild = NULL;
	this->pNext = NULL;
	this->pPrevious = NULL;
	this->sText = NULL;
	this->bVisible = true;
	this->bEnabled = true;
	this->bTabStop = false;
	this->bForm = false;
	this->bAllowDrop = false;
	this->bItemPressed = false;
	this->uAnchor = ANCHOR_LEFT | ANCHOR_TOP;
	this->uBackColor = COLOR_PARENT;
	this->uForeColor = COLOR_PARENT;
	this->pContextMenu = NULL;
	this->pTag = NULL;
}

Control::~Control(void)
{
	if(this->pParent)
	{
		this->pParent->Remove(this);
	}
	//Children that still exist, which were not members of this control, are on their own now.
	for(Control *pChild = this->pFirstChild; pChild; )
	{
		Control *pNext = pChild->pNext;
		pChild->pParent = NULL;
		pChild->pNext = NULL;
		pChild->pPrevious = NULL;
		pChild = pNext;
	}
	free(this->sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Control::Add(Control *pChild)
{
	if(!pChild || pChild->bForm || pChild == this || pChild->Contains(this))
	{
		return;
	}
	if(pChild->pParent)
	{
		pChild->pParent->Remove(pChild);
	}
	pChild->pParent = this;
	pChild->pPrevious = this->pLastChild;
	pChild->pNext = NULL;
	if(this->pLastChild)
	{
		this->pLastChild->pNext = pChild;
	}
	else{
		this->pFirstChild = pChild;
	}
	this->pLastChild = pChild;
	pChild->Invalidate();
}

void Control::Remove(Control *pChild)
{
	if(!pChild || pChild->pParent != this)
	{
		return;
	}
	Form *pForm = this->FindForm();
	if(pForm)
	{
		pForm->Forget(pChild);
	}
	pChild->Invalidate();

	if(pChild->pPrevious)
	{
		pChild->pPrevious->pNext = pChild->pNext;
	}
	else{
		this->pFirstChild = pChild->pNext;
	}
	if(pChild->pNext)
	{
		pChild->pNext->pPrevious = pChild->pPrevious;
	}
	else{
		this->pLastChild = pChild->pPrevious;
	}
	pChild->pParent = NULL;
	pChild->pNext = NULL;
	pChild->pPrevious = NULL;
}

Form *Control::FindForm(void)
{
	Control *pRoot = this;
	while(pRoot->pParent)
	{
		pRoot = pRoot->pParent;
	}
	return pRoot->bForm ? (Form *)pRoot : NULL;
}

bool Control::Contains(Control *pControl)
{
	for(; pControl; pControl = pControl->pParent)
	{
		if(pControl == this)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Control::SetBounds(int iX, int iY, int iWidth, int iHeight)
{
	iWidth = (iWidth < 0) ? 0 : iWidth;
	iHeight = (iHeight < 0) ? 0 : iHeight;
	if(iX == this->iX && iY == this->iY && iWidth == this->iWidth && iHeight == this->iHeight)
	{
		return;
	}
	const bool bResized = (iWidth != this->iWidth || iHeight != this->iHeight);
	this->Invalidate();
	this->MoveTo(iX, iY, iWidth, iHeight);
	this->Invalidate();
	if(bResized)
	{
		this->OnResize();
	}
}

void Control::MoveTo(int iX, int iY, int iWidth, int iHeight)
{
	const int iDeltaWidth = iWidth - this->iWidth;
	const int iDeltaHeight = iHeight - this->iHeight;
	this->iX = iX;
	this->iY = iY;
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	if(!iDeltaWidth && !iDeltaHeight)
	{
		return;
	}

	for(Control *pChild = this->pFirstChild; pChild; pChild = pChild->pNext)
	{
		int iChildX = pChild->iX;
		int iChildY = pChild->iY;
		int iChildWidth = pChild->iWidth;
		int iChildHeight = pChild->iHeight;
		if(pChild->uAnchor & ANCHOR_RIGHT)
		{
			if(pChild->uAnchor & ANCHOR_LEFT)
			{
				iChildWidth += iDeltaWidth;
			}
			else{
				iChildX += iDeltaWidth;
			}
		}
		if(pChild->uAnchor & ANCHOR_BOTTOM)
		{
			if(pChild->uAnchor & ANCHOR_TOP)
			{
				iChildHeight += iDeltaHeight;
			}
			else{
				iChildY += iDeltaHeight;
			}
		}
		pChild->SetBounds(iChildX, iChildY, iChildWidth, iChildHeight);
	}
}

Rect Control::ClientRect(void)
{
	return Rect(0, 0, this->iWidth, this->iHeight);
}

int Control::WindowX(void)
{
	return this->pParent ? this->pParent->WindowX() + this->pParent->ClientRect().iX + this->iX : 0;
}

int Control::WindowY(void)
{
	return this->pParent ? this->pParent->WindowY() + this->pParent->ClientRect().iY + this->iY : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Control::SetText(const char *sText)
{
	sText = sText ? sText : "";
	if(!strcmp(this->Text(), sText))
	{
		return;
	}
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(!sCopy)
	{
		return;
	}
	strcpy(sCopy, sText);
	free(this->sText);
	this->sText = sCopy;
	this->Invalidate();
	this->OnTextChanged();
}

const char *Control::Text(void)
{
	return this->sText ? this->sText : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Control::SetVisible(bool bVisible)
{
	if(bVisible == this->bVisible)
	{
		return;
	}
	Form *pForm = this->FindForm();
	if(!bVisible && pForm)
	{
		pForm->Forget(this);
	}
	this->bVisible = bVisible;
	this->Invalidate();
}

bool Control::IsShown(void)
{
	for(Control *pControl = this; pControl; pControl = pControl->pParent)
	{
		if(!pControl->bVisible)
		{
			return false;
		}
	}
	return true;
}

void Control::SetEnabled(bool bEnabled)
{
	if(bEnabled == this->bEnabled)
	{
		return;
	}
	Form *pForm = this->FindForm();
	if(!bEnabled && pForm)
	{
		pForm->Forget(this);
	}
	this->bEnabled = bEnabled;
	this->Invalidate();
}

bool Control::Enabled(void)
{
	for(Control *pControl = this; pControl; pControl = pControl->pParent)
	{
		if(!pControl->bEnabled)
		{
			return false;
		}
	}
	return true;
}

void Control::SetBackColor(uint uColor)
{
	this->uBackColor = uColor;
	this->Invalidate();
}

uint Control::BackColor(void)
{
	if(this->uBackColor != COLOR_PARENT)
	{
		return this->uBackColor;
	}
	return this->pParent ? this->pParent->BackColor() : COLOR_FACE;
}

void Control::SetForeColor(uint uColor)
{
	this->uForeColor = uColor;
	this->Invalidate();
}

uint Control::ForeColor(void)
{
	if(this->uForeColor != COLOR_PARENT)
	{
		return this->uForeColor;
	}
	return this->pParent ? this->pParent->ForeColor() : COLOR_TEXT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Control::CanFocus(void)
{
	return this->bTabStop && this->IsShown() && this->Enabled();
}

bool Control::Focus(void)
{
	Form *pForm = this->FindForm();
	return pForm && this->CanFocus() && pForm->SetFocusTo(this);
}

bool Control::Focused(void)
{
	Form *pForm = this->FindForm();
	return pForm && pForm->pFocus == this;
}

bool Control::ShowsFocus(void)
{
	Form *pForm = this->FindForm();
	return pForm && pForm->pFocus == this && pForm->IsDrawnActive();
}

bool Control::IsMouseOver(void)
{
	Form *pForm = this->FindForm();
	return pForm && pForm->pHover == this;
}

bool Control::IsPressed(void)
{
	Form *pForm = this->FindForm();
	return pForm && pForm->pCapture == this && pForm->bCaptureLeft && pForm->bCaptureInside;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Control::Invalidate(void)
{
	this->Invalidate(Rect(0, 0, this->iWidth, this->iHeight));
}

void Control::Invalidate(const Rect &rArea)
{
	Form *pForm = this->FindForm();
	if(pForm)
	{
		pForm->InvalidateWindow(rArea.Offset(this->WindowX(), this->WindowY()));
	}
}

void Control::PerformClick(void)
{
	if(this->Enabled())
	{
		this->OnClick();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Control *Control::ChildAt(int iWindowX, int iWindowY)
{
	const Rect rClient = this->ClientRect().Offset(this->WindowX(), this->WindowY());
	if(!rClient.Contains(iWindowX, iWindowY))
	{
		return this;
	}
	for(Control *pChild = this->pLastChild; pChild; pChild = pChild->pPrevious)
	{
		if(pChild->bVisible && Rect(pChild->WindowX(), pChild->WindowY(), pChild->iWidth, pChild->iHeight).Contains(iWindowX, iWindowY))
		{
			return pChild->ChildAt(iWindowX, iWindowY);
		}
	}
	return this;
}

void Control::Paint(Painter *pPainter, const Rect &rClip)
{
	const int iWindowX = this->WindowX();
	const int iWindowY = this->WindowY();
	const Rect rArea = Rect(iWindowX, iWindowY, this->iWidth, this->iHeight).Intersect(rClip);
	if(rArea.IsEmpty())
	{
		return;
	}
	pPainter->SetOrigin(iWindowX, iWindowY);
	pPainter->SetClip(rArea);
	this->OnPaint(pPainter);

	const Rect rClient = this->ClientRect().Offset(iWindowX, iWindowY).Intersect(rArea);
	for(Control *pChild = this->pFirstChild; pChild; pChild = pChild->pNext)
	{
		if(pChild->bVisible)
		{
			pChild->Paint(pPainter, rClient);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Control::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->BackColor());
}

void Control::OnMouseDown(const MOUSEEVENT *pMouse)
{
}

void Control::OnMouseUp(const MOUSEEVENT *pMouse)
{
}

void Control::OnMouseMove(const MOUSEEVENT *pMouse)
{
}

bool Control::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	return false;
}

void Control::OnMouseEnter(void)
{
}

void Control::OnMouseLeave(void)
{
}

bool Control::OnKeyDown(const KEYPRESS *pKey)
{
	return false;
}

void Control::OnClick(void)
{
	this->Click.Raise(this);
}

bool Control::OnMnemonic(char cLetter)
{
	return false;
}

void Control::OnDoubleClick(void)
{
	this->DoubleClick.Raise(this);
}

void Control::OnTextChanged(void)
{
	this->TextChanged.Raise(this);
}

void Control::OnResize(void)
{
	this->Resize.Raise(this);
}

void Control::OnFontChanged(void)
{
	this->Invalidate();
}

void Control::FontChanged(void)
{
	this->OnFontChanged();
	for(Control *pChild = this->pFirstChild; pChild; pChild = pChild->pNext)
	{
		pChild->FontChanged();
	}
}

void Control::OnGotFocus(void)
{
	this->Invalidate();
	this->GotFocus.Raise(this);
}

void Control::OnLostFocus(void)
{
	this->Invalidate();
	this->LostFocus.Raise(this);
}

void Control::OnDragOver(int iX, int iY)
{
}

void Control::OnDragLeave(void)
{
}

bool Control::DropShown(void)
{
	Form *pForm = this->FindForm();
	return pForm && pForm->pDragTarget == this && pForm->bDragging && pForm->uDragEffect != DRAG_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

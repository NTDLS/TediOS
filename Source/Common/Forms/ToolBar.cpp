////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLBAR_CPP_
#define _FORMS_TOOLBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ToolBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Imaging/Icons.h"
#include "ToolBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUTTON_SIZE			24
#define SEPARATOR_WIDTH		9
#define BAR_MARGIN			3
#define DISABLED_OPACITY	80

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolBarButton::ToolBarButton(ToolBar *pBar, const char *sIcon, const char *sHint)
{
	this->pBar = pBar;
	this->pImage = sIcon ? Icons::Get(sIcon, ICONS_SMALL) : NULL;
	this->sHint = sHint ? (char *)malloc(strlen(sHint) + 1) : NULL;
	if(this->sHint)
	{
		strcpy(this->sHint, sHint);
	}
	this->bEnabled = true;
	this->pNext = NULL;
}

ToolBarButton::~ToolBarButton(void)
{
	free(this->sHint);
}

void ToolBarButton::SetEnabled(bool bEnabled)
{
	if(bEnabled != this->bEnabled)
	{
		this->bEnabled = bEnabled;
		this->pBar->Invalidate();
	}
}

int ToolBarButton::Width(void)
{
	return this->sHint ? BUTTON_SIZE : SEPARATOR_WIDTH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolBar::ToolBar(void)
{
	this->pFirst = NULL;
	this->pHot = NULL;
	this->pPressed = NULL;
	this->iWidth = 200;
	this->iHeight = TOOLBAR_DEFAULT_HEIGHT;
}

ToolBar::~ToolBar(void)
{
	while(this->pFirst)
	{
		ToolBarButton *pNext = this->pFirst->pNext;
		delete this->pFirst;
		this->pFirst = pNext;
	}
}

ToolBarButton *ToolBar::Append(ToolBarButton *pButton)
{
	ToolBarButton **ppLast = &this->pFirst;
	while(*ppLast)
	{
		ppLast = &(*ppLast)->pNext;
	}
	*ppLast = pButton;
	this->Invalidate();
	return pButton;
}

ToolBarButton *ToolBar::Add(const char *sIcon, const char *sHint)
{
	return this->Append(new ToolBarButton(this, sIcon, sHint));
}

void ToolBar::AddSeparator(void)
{
	(void)this->Append(new ToolBarButton(this, NULL, NULL));
}

const char *ToolBar::Hint(void)
{
	return (this->pHot && this->pHot->sHint) ? this->pHot->sHint : "";
}

ToolBarButton *ToolBar::ButtonAt(int iX, int iY)
{
	int iLeft = BAR_MARGIN;
	for(ToolBarButton *pButton = this->pFirst; pButton && iY >= 0 && iY < this->iHeight; pButton = pButton->pNext)
	{
		if(iX >= iLeft && iX < iLeft + pButton->Width())
		{
			return pButton->sHint ? pButton : NULL;
		}
		iLeft += pButton->Width();
	}
	return NULL;
}

void ToolBar::SetHot(ToolBarButton *pButton)
{
	if(pButton != this->pHot)
	{
		this->pHot = pButton;
		this->Invalidate();
		this->HintChanged.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ToolBar::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	int iX = BAR_MARGIN;
	const int iY = (this->iHeight - BUTTON_SIZE) / 2;
	for(ToolBarButton *pButton = this->pFirst; pButton; pButton = pButton->pNext)
	{
		if(!pButton->sHint)
		{
			pPainter->FillRect(iX + SEPARATOR_WIDTH / 2, iY + 2, 1, BUTTON_SIZE - 4, COLOR_BORDER);
		}
		else{
			const bool bHot = pButton == this->pHot && pButton->bEnabled && (!this->pPressed || this->pPressed == pButton);
			if(bHot)
			{
				pPainter->FillRect(iX, iY, BUTTON_SIZE, BUTTON_SIZE, this->pPressed ? COLOR_BORDER : COLOR_CONTENT);
				pPainter->DrawRect(iX, iY, BUTTON_SIZE, BUTTON_SIZE, COLOR_SELECT);
			}
			if(pButton->pImage)
			{
				const int iIn = (BUTTON_SIZE - ICON_SIZE) / 2;
				pPainter->DrawImage(iX + iIn, iY + iIn, pButton->pImage, pButton->bEnabled ? 255 : DISABLED_OPACITY);
			}
		}
		iX += pButton->Width();
	}
}

void ToolBar::OnMouseDown(const MOUSEEVENT *pMouse)
{
	ToolBarButton *pButton = this->ButtonAt(pMouse->iX, pMouse->iY);
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && pButton && pButton->bEnabled)
	{
		this->pPressed = pButton;
		this->Invalidate();
	}
}

void ToolBar::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || !this->pPressed)
	{
		return;
	}
	ToolBarButton *pButton = this->pPressed;
	this->pPressed = NULL;
	this->Invalidate();
	if(this->ButtonAt(pMouse->iX, pMouse->iY) == pButton && pButton->bEnabled)
	{
		pButton->Click.Raise(pButton);
	}
}

void ToolBar::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->SetHot(this->ButtonAt(pMouse->iX, pMouse->iY));
}

void ToolBar::OnMouseLeave(void)
{
	this->SetHot(NULL);
	Control::OnMouseLeave();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

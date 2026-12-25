////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_MAINMENU_CPP_
#define _FORMS_MAINMENU_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainMenu, see MainMenu.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "MainMenu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ITEM_PADDING	10		//At each side of the text.
#define FIRST_LEFT		2

char MenuKeyLetter(uint uKey); //In Menu.cpp.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainMenu::MainMenu(void)
{
	this->iCount = 0;
	this->iHot = -1;
	this->iHeight = MAINMENU_HEIGHT;
	this->SetBackColor(COLOR_CONTENT);
}

MainMenu::~MainMenu(void)
{
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		delete this->pMenus[iIndex];
		free(this->sTexts[iIndex]);
	}
}

ContextMenu *MainMenu::Add(const char *sText)
{
	if(this->iCount >= MAINMENU_MAX_MENUS)
	{
		return NULL;
	}
	sText = sText ? sText : "";
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(!sCopy)
	{
		return NULL;
	}
	strcpy(sCopy, sText);
	ContextMenu *pMenu = new ContextMenu();
	pMenu->pBar = this;
	this->sTexts[this->iCount] = sCopy;
	this->pMenus[this->iCount] = pMenu;
	this->iCount++;
	this->Invalidate();
	return pMenu;
}

ContextMenu *MainMenu::Menu(int iIndex)
{
	return (iIndex >= 0 && iIndex < this->iCount) ? this->pMenus[iIndex] : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int MainMenu::WidthOf(int iIndex)
{
	return Painter::MnemonicWidth(this->sTexts[iIndex]) + 2 * ITEM_PADDING;
}

int MainMenu::LeftOf(int iIndex)
{
	int iLeft = FIRST_LEFT;
	for(int iBefore = 0; iBefore < iIndex; iBefore++)
	{
		iLeft += this->WidthOf(iBefore);
	}
	return iLeft;
}

int MainMenu::MenuAt(int iX)
{
	int iLeft = FIRST_LEFT;
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		const int iWidth = this->WidthOf(iIndex);
		if(iX >= iLeft && iX < iLeft + iWidth)
		{
			return iIndex;
		}
		iLeft += iWidth;
	}
	return -1;
}

int MainMenu::OpenIndex(void)
{
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		if(this->pMenus[iIndex]->IsOpen())
		{
			return iIndex;
		}
	}
	return -1;
}

void MainMenu::Open(int iIndex, bool bSelectFirst)
{
	if(iIndex < 0 || iIndex >= this->iCount)
	{
		return;
	}
	this->pMenus[iIndex]->Show(this, this->LeftOf(iIndex), this->iHeight, bSelectFirst);
	this->Invalidate();
}

void MainMenu::OpenNext(ContextMenu *pFrom, bool bForward)
{
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		if(this->pMenus[iIndex] == pFrom)
		{
			this->Open((iIndex + (bForward ? 1 : this->iCount - 1)) % this->iCount, true);
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MainMenu::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	pPainter->FillRect(0, this->iHeight - 1, this->iWidth, 1, COLOR_LINE);
	const int iOpen = this->OpenIndex();
	const bool bEnabled = this->Enabled();
	int iLeft = FIRST_LEFT;
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		const int iWidth = this->WidthOf(iIndex);
		if(iIndex == iOpen)
		{
			pPainter->FillRect(iLeft, 1, iWidth, this->iHeight - 2, COLOR_BUTTON_PRESSED);
			pPainter->DrawRect(iLeft, 1, iWidth, this->iHeight - 2, COLOR_MENU_HOT);
		}
		else if(iIndex == this->iHot && bEnabled)
		{
			pPainter->FillRect(iLeft, 1, iWidth, this->iHeight - 2, COLOR_BUTTON_HOT);
			pPainter->DrawRect(iLeft, 1, iWidth, this->iHeight - 2, COLOR_MENU_HOT);
		}
		pPainter->DrawMnemonic(iLeft + ITEM_PADDING, (this->iHeight - Painter::LineHeight()) / 2, this->sTexts[iIndex],
			bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT);
		iLeft += iWidth;
	}
}

void MainMenu::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const int iIndex = this->MenuAt(pMouse->iX);
	if(iIndex < 0)
	{
		ContextMenu::CloseAll();
		return;
	}
	//The click on the menu that is open closes it: that happened already, when the bar was activated.
	if(this->pMenus[iIndex]->IsOpen())
	{
		this->pMenus[iIndex]->Close();
	}
	else if(!this->pMenus[iIndex]->WasJustClosed())
	{
		this->Open(iIndex, false);
	}
}

void MainMenu::OnMouseMove(const MOUSEEVENT *pMouse)
{
	const int iIndex = this->MenuAt(pMouse->iX);
	if(iIndex != this->iHot)
	{
		this->iHot = iIndex;
		this->Invalidate();
	}
	const int iOpen = this->OpenIndex();
	if(iOpen >= 0 && iIndex >= 0 && iIndex != iOpen)
	{
		this->Open(iIndex, false);
	}
}

void MainMenu::OnMouseLeave(void)
{
	if(this->iHot != -1)
	{
		this->iHot = -1;
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool MainMenu::HandleKey(const KEYPRESS *pKey)
{
	if(!this->Enabled() || !this->iCount)
	{
		return false;
	}
	const uint uModifiers = pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT);
	if(uModifiers == KEYMOD_ALT)
	{
		const char cLetter = MenuKeyLetter(pKey->uKey);
		for(int iIndex = 0; cLetter && iIndex < this->iCount; iIndex++)
		{
			if(Painter::MnemonicOf(this->sTexts[iIndex]) == cLetter)
			{
				this->Open(iIndex, true);
				return true;
			}
		}
	}
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		if(this->pMenus[iIndex]->HandleShortcut(pKey))
		{
			return true;
		}
	}
	if(pKey->uKey == KEY_F10 && !uModifiers)
	{
		this->Open(0, true); //Unless the application has it as a shortcut.
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

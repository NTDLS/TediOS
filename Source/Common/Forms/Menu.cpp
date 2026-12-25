////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_MENU_CPP_
#define _FORMS_MENU_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Menu.h. The menu itself is a form without a frame, above the other windows.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Menu.h"
#include "Form.h"
#include "Application.h"
#include "MainMenu.h"
#include "../Imaging/Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ITEM_HEIGHT			22
#define SEPARATOR_HEIGHT	9
#define TEXT_LEFT			26		//Room for the check mark.
#define TEXT_RIGHT			20
#define MIN_MENU_WIDTH		120
#define CHECK_MARK			((char)251)
#define SHORTCUT_GAP		24
#define REOPEN_TIME			250		//Milliseconds: the click that closed a menu does not open it again.
#define SUBMENU_OVERLAP		3		//A submenu covers this much of the menu that opened it.

//The letter of the key, for mnemonics and shortcuts. 0 for other keys.
char MenuKeyLetter(uint uKey)
{
	static const uint gLetterKeys[26] = { KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K,
		KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z };
	for(int iLetter = 0; iLetter < 26; iLetter++)
	{
		if(gLetterKeys[iLetter] == uKey)
		{
			return (char)('A' + iLetter);
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MenuPopup : public Form {
public:
	MenuPopup(ContextMenu *pMenu)
	{
		this->pMenu = pMenu;
		this->pHot = NULL;
		this->SetBorderStyle(FORMBORDER_NONE);
		this->SetShowInTaskbar(false);
		this->SetLayer(WINDOW_TOPMOST);
		this->SetMinimumSize(1, 1);
		this->SetBackColor(COLOR_WINDOW);
		this->Deactivated.Add(this, &MenuPopup::OnDeactivated);
		//A submenu leaves the keys with the menu that opened it, which passes them on.
		this->SetCanActivate(pMenu->pParentMenu == NULL);
	}

	//The top of an item, in the popup.
	int ItemTop(MenuItem *pFind)
	{
		int iTop = 1;
		for(MenuItem *pItem = this->pMenu->pFirst; pItem && pItem != pFind; pItem = pItem->pNext)
		{
			iTop += pItem->bSeparator ? SEPARATOR_HEIGHT : ITEM_HEIGHT;
		}
		return iTop;
	}

	void Measure(int *pWidth, int *pHeight)
	{
		int iWidth = MIN_MENU_WIDTH;
		int iHeight = 2;
		for(MenuItem *pItem = this->pMenu->pFirst; pItem; pItem = pItem->pNext)
		{
			char sShortcut[24];
			pItem->ShortcutText(sShortcut);
			const int iShortcutWidth = sShortcut[0] ? SHORTCUT_GAP + Painter::TextWidth(sShortcut) : 0;
			const int iItemWidth = TEXT_LEFT + Painter::MnemonicWidth(pItem->Text()) + iShortcutWidth + TEXT_RIGHT;
			iWidth = (iItemWidth > iWidth) ? iItemWidth : iWidth;
			iHeight += pItem->bSeparator ? SEPARATOR_HEIGHT : ITEM_HEIGHT;
		}
		*pWidth = iWidth;
		*pHeight = iHeight;
	}

	void SetHot(MenuItem *pItem)
	{
		if(pItem != this->pHot)
		{
			this->pHot = pItem;
			this->Invalidate();
		}
	}

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_WINDOW);
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
		int iY = 1;
		for(MenuItem *pItem = this->pMenu->pFirst; pItem; pItem = pItem->pNext)
		{
			if(pItem->bSeparator)
			{
				pPainter->FillRect(4, iY + SEPARATOR_HEIGHT / 2, this->iWidth - 8, 1, COLOR_BORDER);
				iY += SEPARATOR_HEIGHT;
				continue;
			}
			if(pItem == this->pHot && pItem->bEnabled)
			{
				pPainter->FillRect(2, iY, this->iWidth - 4, ITEM_HEIGHT, COLOR_MENU_HOT);
			}
			const uint uColor = pItem->bEnabled ? COLOR_TEXT : COLOR_GRAY_TEXT;
			const int iTextY = iY + (ITEM_HEIGHT - Painter::LineHeight()) / 2;
			if(pItem->pImage)
			{
				pPainter->DrawImage(Rect(5, iY + (ITEM_HEIGHT - 16) / 2, 16, 16), pItem->pImage, pItem->bEnabled ? 255 : 128);
			}
			else if(pItem->bChecked)
			{
				const char sCheck[2] = { CHECK_MARK, 0 };
				pPainter->DrawText(9, iTextY, sCheck, uColor);
			}
			pPainter->DrawMnemonic(TEXT_LEFT, iTextY, pItem->Text(), uColor);
			char sShortcut[24];
			pItem->ShortcutText(sShortcut);
			if(sShortcut[0])
			{
				pPainter->DrawText(this->iWidth - TEXT_RIGHT - Painter::TextWidth(sShortcut), iTextY, sShortcut, uColor);
			}
			if(pItem->pSubMenu)
			{
				//A small arrow to the right.
				const int iArrowX = this->iWidth - 12;
				const int iArrowY = iY + ITEM_HEIGHT / 2;
				for(int i = 0; i < 4; i++)
				{
					pPainter->FillRect(iArrowX + i, iArrowY - 3 + i, 1, 7 - 2 * i, uColor);
				}
			}
			iY += ITEM_HEIGHT;
		}
	}

	virtual void OnMouseMove(const MOUSEEVENT *pMouse)
	{
		MenuItem *pItem = this->ItemAt(pMouse->iX, pMouse->iY);
		if(!pItem || pItem == this->pHot)
		{
			return;
		}
		this->SetHot(pItem);
		//The mouse on an item opens its submenu, and closes the one of another item.
		if(pItem->pSubMenu && pItem->bEnabled)
		{
			if(this->pMenu->pOpenItem != pItem)
			{
				this->pMenu->OpenSubMenu(pItem, false);
			}
		}
		else
		{
			this->pMenu->CloseSubMenu();
		}
	}

	virtual void OnMouseLeave(void)
	{
		//Onto its submenu, most likely: the item that opened it stays marked.
		this->SetHot(this->pMenu->pOpenSub ? this->pMenu->pOpenItem : NULL);
	}

	virtual void OnMouseUp(const MOUSEEVENT *pMouse)
	{
		MenuItem *pItem = this->ItemAt(pMouse->iX, pMouse->iY);
		if(pItem && pItem->bEnabled)
		{
			this->Activate(pItem, false);
		}
	}

	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		//Only the first menu has the keys: they are for the last submenu that is open.
		ContextMenu *pTarget = this->pMenu;
		while(pTarget->pOpenSub)
		{
			pTarget = pTarget->pOpenSub;
		}
		return pTarget->pPopup->HandleKey(pKey);
	}

	bool HandleKey(const KEYPRESS *pKey)
	{
		ContextMenu *pBar = this->pMenu->Root();
		switch(pKey->uKey)
		{
			case KEY_ESCAPE:
				if(this->pMenu->pParentMenu)
				{
					this->pMenu->pParentMenu->CloseSubMenu();
				}
				else
				{
					this->pMenu->Close();
				}
				return true;
			case KEY_RETURN:
			case KEY_SPACE:
				if(this->pHot && this->pHot->bEnabled)
				{
					this->Activate(this->pHot, true);
				}
				return true;
			case KEY_ARROWDOWN:
				this->SetHot(this->Step(true));
				return true;
			case KEY_ARROWUP:
				this->SetHot(this->Step(false));
				return true;
			case KEY_ARROWRIGHT:
				if(this->pHot && this->pHot->pSubMenu && this->pHot->bEnabled)
				{
					this->pMenu->OpenSubMenu(this->pHot, true);
				}
				else if(pBar->pBar)
				{
					pBar->pBar->OpenNext(pBar, true);
				}
				return true;
			case KEY_ARROWLEFT:
				if(this->pMenu->pParentMenu)
				{
					this->pMenu->pParentMenu->CloseSubMenu();
				}
				else if(pBar->pBar)
				{
					pBar->pBar->OpenNext(pBar, false);
				}
				return true;
		}
		//The letter after the "&" of an item chooses it.
		const char cLetter = MenuKeyLetter(pKey->uKey);
		if(cLetter)
		{
			for(MenuItem *pItem = this->pMenu->pFirst; pItem; pItem = pItem->pNext)
			{
				if(!pItem->bSeparator && pItem->bEnabled && Painter::MnemonicOf(pItem->Text()) == cLetter)
				{
					this->SetHot(pItem);
					this->Activate(pItem, true);
					return true;
				}
			}
		}
		return false;
	}

private:
	void OnDeactivated(Component *pSender)
	{
		this->pMenu->Close();
	}

	//Chooses the item, or opens its submenu.
	void Activate(MenuItem *pItem, bool bKeyboard)
	{
		if(pItem->pSubMenu)
		{
			this->pMenu->OpenSubMenu(pItem, bKeyboard);
		}
		else
		{
			this->pMenu->Choose(pItem);
		}
	}

	MenuItem *ItemAt(int iX, int iY)
	{
		if(iX < 0 || iX >= this->iWidth)
		{
			return NULL;
		}
		int iTop = 1;
		for(MenuItem *pItem = this->pMenu->pFirst; pItem; pItem = pItem->pNext)
		{
			const int iHeight = pItem->bSeparator ? SEPARATOR_HEIGHT : ITEM_HEIGHT;
			if(iY >= iTop && iY < iTop + iHeight)
			{
				return pItem->bSeparator ? NULL : pItem;
			}
			iTop += iHeight;
		}
		return NULL;
	}

	//The next or previous item that can be chosen, around the end.
	MenuItem *Step(bool bForward)
	{
		MenuItem *pFirst = NULL;
		MenuItem *pLast = NULL;
		MenuItem *pBefore = NULL;
		MenuItem *pAfter = NULL;
		bool bSeen = false;
		for(MenuItem *pItem = this->pMenu->pFirst; pItem; pItem = pItem->pNext)
		{
			if(pItem == this->pHot)
			{
				bSeen = true;
				continue;
			}
			if(pItem->bSeparator || !pItem->bEnabled)
			{
				continue;
			}
			pFirst = pFirst ? pFirst : pItem;
			pLast = pItem;
			if(!bSeen)
			{
				pBefore = pItem;
			}
			else if(!pAfter)
			{
				pAfter = pItem;
			}
		}
		if(bForward)
		{
			return pAfter ? pAfter : (pFirst ? pFirst : this->pHot);
		}
		return (bSeen && pBefore) ? pBefore : (pLast ? pLast : this->pHot);
	}

public:
	void SelectFirst(void)
	{
		this->pHot = NULL;
		this->SetHot(this->Step(true));
	}

private:
	ContextMenu *pMenu;
	MenuItem *pHot;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MenuItem::MenuItem(const char *sText)
{
	this->sText = NULL;
	this->bEnabled = true;
	this->bChecked = false;
	this->bSeparator = (sText == NULL);
	this->pTag = NULL;
	this->pImage = NULL;
	this->pSubMenu = NULL;
	this->uShortcutKey = 0;
	this->uShortcutModifiers = 0;
	this->pNext = NULL;
	this->SetText(sText);
}

void MenuItem::SetShortcut(uint uKey, uint uModifiers)
{
	this->uShortcutKey = uKey;
	this->uShortcutModifiers = uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT);
}

bool MenuItem::IsShortcut(const KEYPRESS *pKey)
{
	return this->uShortcutKey && pKey->uKey == this->uShortcutKey
		&& (pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT)) == this->uShortcutModifiers;
}

void MenuItem::ShortcutText(char *sOut)
{
	sOut[0] = 0;
	if(!this->uShortcutKey)
	{
		return;
	}
	if(this->uShortcutModifiers & KEYMOD_CTRL)
	{
		strcat(sOut, "Ctrl+");
	}
	if(this->uShortcutModifiers & KEYMOD_ALT)
	{
		strcat(sOut, "Alt+");
	}
	if(this->uShortcutModifiers & KEYMOD_SHIFT)
	{
		strcat(sOut, "Shift+");
	}
	const char cLetter = MenuKeyLetter(this->uShortcutKey);
	if(cLetter)
	{
		const char sLetter[2] = { cLetter, 0 };
		strcat(sOut, sLetter);
	}
	static const struct {
		uint uKey;
		const char *sName;
	} gNames[] = {
		{ KEY_F1, "F1" }, { KEY_F2, "F2" }, { KEY_F3, "F3" }, { KEY_F4, "F4" }, { KEY_F5, "F5" }, { KEY_F6, "F6" },
		{ KEY_F7, "F7" }, { KEY_F8, "F8" }, { KEY_F9, "F9" }, { KEY_F10, "F10" }, { KEY_F11, "F11" }, { KEY_F12, "F12" },
		{ KEY_ARROWLEFT, "Left" }, { KEY_ARROWRIGHT, "Right" }, { KEY_ARROWUP, "Up" }, { KEY_ARROWDOWN, "Down" },
		{ KEY_HOME, "Home" }, { KEY_END, "End" }, { KEY_PAGEUP, "PgUp" }, { KEY_PAGEDOWN, "PgDn" },
		{ KEY_DELETE, "Del" }, { KEY_INSERT, "Ins" }, { KEY_SPACE, "Space" }, { KEY_RETURN, "Enter" },
		{ KEY_BREAK, "Break" }, { KEY_BRACKET_RIGHT, "]" }, { KEY_0, "0" }, { KEY_2, "2" }
	};
	for(uint uName = 0; uName < sizeof(gNames) / sizeof(gNames[0]); uName++)
	{
		if(gNames[uName].uKey == this->uShortcutKey)
		{
			strcat(sOut, gNames[uName].sName);
		}
	}
}

MenuItem::~MenuItem(void)
{
	delete this->pSubMenu;
	free(this->sText);
}

void MenuItem::SetText(const char *sText)
{
	sText = sText ? sText : "";
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
		free(this->sText);
		this->sText = sCopy;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ContextMenu::ContextMenu(void)
{
	this->pFirst = NULL;
	this->pPopup = NULL;
	this->pBar = NULL;
	this->pParentMenu = NULL;
	this->pOpenSub = NULL;
	this->pOpenItem = NULL;
	this->uClosedAt = 0;
}

ContextMenu::~ContextMenu(void)
{
	this->Clear();
	delete this->pPopup;
}

MenuItem *ContextMenu::Add(const char *sText)
{
	MenuItem *pItem = new MenuItem(sText ? sText : "");
	MenuItem **ppLast = &this->pFirst;
	while(*ppLast)
	{
		ppLast = &(*ppLast)->pNext;
	}
	*ppLast = pItem;
	return pItem;
}

ContextMenu *ContextMenu::AddSubMenu(const char *sText)
{
	MenuItem *pItem = this->Add(sText);
	pItem->pSubMenu = new ContextMenu();
	pItem->pSubMenu->pParentMenu = this;
	return pItem->pSubMenu;
}

ContextMenu *ContextMenu::Root(void)
{
	ContextMenu *pMenu = this;
	while(pMenu->pParentMenu)
	{
		pMenu = pMenu->pParentMenu;
	}
	return pMenu;
}

void ContextMenu::OpenSubMenu(MenuItem *pItem, bool bSelectFirst)
{
	if(this->pOpenItem == pItem && this->pOpenSub)
	{
		if(bSelectFirst)
		{
			this->pOpenSub->pPopup->SelectFirst();
		}
		return;
	}
	this->CloseSubMenu();
	ContextMenu *pSub = pItem->pSubMenu;
	if(!pSub || !this->pPopup || !this->pPopup->IsOpen())
	{
		return;
	}
	pSub->Opening.Raise(pSub);
	if(!pSub->pFirst || !this->pPopup->IsOpen())
	{
		return;
	}
	if(!pSub->pPopup)
	{
		pSub->pPopup = new MenuPopup(pSub);
	}

	//At the right of the item, or at the left of the menu when there is no room, and not below the work area.
	int iWidth;
	int iHeight;
	pSub->pPopup->Measure(&iWidth, &iHeight);
	int iLeft = this->pPopup->Left() + this->pPopup->Width() - SUBMENU_OVERLAP;
	int iTop = this->pPopup->Top() + this->pPopup->ItemTop(pItem) - 1;
	if(iLeft + iWidth > Application::DesktopWidth())
	{
		iLeft = this->pPopup->Left() - iWidth + SUBMENU_OVERLAP;
	}
	const Rect rWork = Application::WorkArea();
	if(iTop + iHeight > rWork.Bottom())
	{
		iTop = rWork.Bottom() - iHeight;
	}
	iLeft = (iLeft < 0) ? 0 : iLeft;
	iTop = (iTop < 0) ? 0 : iTop;

	pSub->pPopup->SetHot(NULL);
	if(bSelectFirst)
	{
		pSub->pPopup->SelectFirst();
	}
	pSub->pPopup->SetBounds(iLeft, iTop, iWidth, iHeight);
	this->pOpenSub = pSub;
	this->pOpenItem = pItem;
	this->pPopup->SetHot(pItem);
	if(!pSub->pPopup->Show())
	{
		this->pOpenSub = NULL;
		this->pOpenItem = NULL;
	}
}

void ContextMenu::CloseSubMenu(void)
{
	ContextMenu *pSub = this->pOpenSub;
	if(!pSub)
	{
		return;
	}
	pSub->CloseSubMenu();
	this->pOpenSub = NULL;
	this->pOpenItem = NULL;
	if(pSub->pPopup && pSub->pPopup->IsOpen())
	{
		//Form::Close() closes the menu that is open, which is the one this submenu is part of: it stays open.
		ContextMenu *pOpen = ApplicationLoop::OpenMenu();
		Form *pOwner = ApplicationLoop::OpenMenuOwner();
		ApplicationLoop::SetOpenMenu(NULL, NULL);
		pSub->pPopup->Close();
		ApplicationLoop::SetOpenMenu(pOpen, pOwner);
	}
}

void ContextMenu::AddSeparator(void)
{
	MenuItem *pItem = this->Add("");
	pItem->bSeparator = true;
}

void ContextMenu::Clear(void)
{
	//Close() of a submenu closes the whole menu. That has to stay open, because the application fills a submenu when it opens.
	if(!this->pParentMenu)
	{
		this->Close();
	}
	else if(this->pParentMenu->pOpenSub == this)
	{
		this->pParentMenu->CloseSubMenu();
	}
	while(this->pFirst)
	{
		MenuItem *pItem = this->pFirst;
		this->pFirst = pItem->pNext;
		delete pItem;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ContextMenu::Show(Control *pControl, int iX, int iY, bool bSelectFirst)
{
	CloseAll();
	Form *pOwner = pControl ? pControl->FindForm() : NULL;
	if(!pOwner || !pOwner->IsOpen())
	{
		return;
	}
	this->Opening.Raise(this);
	if(!this->pFirst)
	{
		return;
	}
	if(!this->pPopup)
	{
		this->pPopup = new MenuPopup(this);
	}

	int iWidth;
	int iHeight;
	this->pPopup->Measure(&iWidth, &iHeight);
	int iLeft = pOwner->Left() + pControl->WindowX() + iX;
	int iTop = pOwner->Top() + pControl->WindowY() + iY;
	//On the screen: to the left, or above the point, when there is no room. Not over the taskbar either.
	const Rect rWork = Application::WorkArea();
	if(iLeft + iWidth > Application::DesktopWidth())
	{
		iLeft = Application::DesktopWidth() - iWidth;
	}
	if(iTop + iHeight > rWork.Bottom())
	{
		iTop -= iHeight;
	}
	iLeft = (iLeft < 0) ? 0 : iLeft;
	iTop = (iTop < 0) ? 0 : iTop;

	this->pPopup->SetHot(NULL);
	if(bSelectFirst)
	{
		this->pPopup->SelectFirst();
	}
	this->pPopup->SetBounds(iLeft, iTop, iWidth, iHeight);
	ApplicationLoop::SetOpenMenu(this, pOwner);
	if(!this->pPopup->Show())
	{
		ApplicationLoop::SetOpenMenu(NULL, NULL);
	}
}

void ContextMenu::Close(void)
{
	if(this->pParentMenu)
	{
		this->Root()->Close();
		return;
	}
	this->CloseSubMenu();
	if(ApplicationLoop::OpenMenu() == this)
	{
		Form *pOwner = ApplicationLoop::OpenMenuOwner();
		ApplicationLoop::SetOpenMenu(NULL, NULL); //First: closing the popup closes the open menu.
		if(pOwner)
		{
			pOwner->Invalidate(); //Its title bar looked active while the menu was open.
		}
		this->uClosedAt = GetTickCount();
		if(this->pBar)
		{
			this->pBar->Invalidate();
		}
	}
	if(this->pPopup && this->pPopup->IsOpen())
	{
		this->pPopup->Close();
	}
}

bool ContextMenu::IsOpen(void)
{
	if(this->pParentMenu)
	{
		return this->pPopup && this->pPopup->IsOpen();
	}
	return ApplicationLoop::OpenMenu() == this;
}

void ContextMenu::CloseAll(void)
{
	ContextMenu *pMenu = ApplicationLoop::OpenMenu();
	if(pMenu)
	{
		pMenu->Close();
	}
}

bool ContextMenu::WasJustClosed(void)
{
	return this->uClosedAt && GetTickCount() - this->uClosedAt < REOPEN_TIME;
}

bool ContextMenu::HandleShortcut(const KEYPRESS *pKey)
{
	bool bAny = false;
	for(MenuItem *pItem = this->pFirst; pItem && !bAny; pItem = pItem->pNext)
	{
		if(pItem->pSubMenu && pItem->pSubMenu->HandleShortcut(pKey))
		{
			return true;
		}
		bAny = pItem->IsShortcut(pKey);
	}
	if(!bAny)
	{
		return false;
	}
	this->Opening.Raise(this); //The application enables and disables the items.
	for(MenuItem *pItem = this->pFirst; pItem; pItem = pItem->pNext)
	{
		if(pItem->IsShortcut(pKey) && pItem->bEnabled && !pItem->bSeparator)
		{
			this->Choose(pItem);
			return true;
		}
	}
	return true; //A disabled item: the key is still not for anything else.
}

void ContextMenu::Choose(MenuItem *pItem)
{
	this->Close();
	pItem->Click.Raise(pItem);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

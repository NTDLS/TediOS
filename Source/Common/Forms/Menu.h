////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_MENU_H_
#define _FORMS_MENU_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MenuItem: one line of a menu, with its own Click event.
    ContextMenu: a menu that pops up, displayed on a right click of the control it is set on (Control::SetContextMenu()),
        or by Show(). The menu owns its items:

            this->Menu.Add("Copy", this, &MainForm::OnCopy);
            this->Menu.AddSeparator();
            this->Menu.Add("Close", this, &MainForm::OnClose);
            this->SetContextMenu(&this->Menu);

    Only one menu is open at a time. It closes when an item is chosen, on Escape, and on a click anywhere else.
    The arrow keys and Enter choose with the keyboard, and so does the letter after a "&" in the text of an item
        ("E&xit": X). SetShortcut() gives an item of a MainMenu a key that chooses it while the menu is closed, like
        Ctrl+S: pItem->SetShortcut(KEY_S, KEYMOD_CTRL). The shortcut is displayed at the right of the item.
    AddSubMenu() adds an item that opens another menu at its side, when the mouse is on it, on a click, or with the
        right arrow or Enter; the left arrow or Escape closes it again. The item owns that menu:

            ContextMenu *pRecent = this->Menu.AddSubMenu("Recent");
            pRecent->Add("Notes.txt", this, &MainForm::OnRecent);

    SetImage() displays a picture of 16 pixels at the left of an item, like Icons::Get("Directory"). The item does not own
        it: it must stay until the item is gone.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MenuPopup;
class MainMenu;
class ContextMenu;
class Image;

class MenuItem : public Component {
public:
	MenuItem(const char *sText);	//NULL is a separator.
	virtual ~MenuItem(void);

	void SetText(const char *sText);
	const char *Text(void) { return this->sText ? this->sText : ""; }
	void SetEnabled(bool bEnabled) { this->bEnabled = bEnabled; }
	bool Enabled(void) { return this->bEnabled; }
	void SetChecked(bool bChecked) { this->bChecked = bChecked; }
	bool Checked(void) { return this->bChecked; }
	bool IsSeparator(void) { return this->bSeparator; }
	void SetShortcut(uint uKey, uint uModifiers);	//KEY_*, KEYMOD_*. 0 for none.
	bool IsShortcut(const KEYPRESS *pKey);
	void ShortcutText(char *sOut);					//Like "Ctrl+S", "" if there is none. Room for 24.
	void SetTag(void *pTag) { this->pTag = pTag; }
	void *Tag(void) { return this->pTag; }
	void SetImage(const Image *pImage) { this->pImage = pImage; }	//NULL for none.
	const Image *GetImage(void) { return this->pImage; }
	ContextMenu *SubMenu(void) { return this->pSubMenu; }		//NULL when it does not open one.

	EventHandler Click;

private:
	friend class ContextMenu;
	friend class MenuPopup;

	char *sText;
	bool bEnabled;
	bool bChecked;
	bool bSeparator;
	void *pTag;
	const Image *pImage;
	ContextMenu *pSubMenu;		//Owned.
	uint uShortcutKey;
	uint uShortcutModifiers;
	MenuItem *pNext;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ContextMenu : public Component {
public:
	ContextMenu(void);
	virtual ~ContextMenu(void);

	MenuItem *Add(const char *sText);
	template <class TObject> MenuItem *Add(const char *sText, TObject *pObject, void (TObject::*pMethod)(Component *))
	{
		MenuItem *pItem = this->Add(sText);
		pItem->Click.Add(pObject, pMethod);
		return pItem;
	}
	ContextMenu *AddSubMenu(const char *sText);		//The menu that the new item opens, empty.
	void AddSeparator(void);
	void Clear(void);
	MenuItem *First(void) { return this->pFirst; }
	MenuItem *Next(MenuItem *pItem) { return pItem->pNext; }

	void Show(Control *pControl, int iX, int iY, bool bSelectFirst = false);	//At this place in the control.
	void Close(void);	//Of a submenu: the whole menu that it is part of.
	bool IsOpen(void);
	static void CloseAll(void);						//The menu that is open, if any.
	bool HandleShortcut(const KEYPRESS *pKey);		//Chooses the item with this shortcut. False if there is none.
	bool WasJustClosed(void);						//By the click that is being handled now.

	EventHandler Opening;	//Before it is displayed: the time to enable, disable or check items.

private:
	friend class MenuPopup;
	friend class MainMenu;

	void Choose(MenuItem *pItem);
	ContextMenu *Root(void);					//The menu that this is a submenu of, or this one.
	void OpenSubMenu(MenuItem *pItem, bool bSelectFirst);
	void CloseSubMenu(void);					//And the ones that it opened.

	MainMenu *pBar;				//The menu bar it drops down from, NULL for a context menu.
	ContextMenu *pParentMenu;	//Of a submenu, NULL for the others.
	ContextMenu *pOpenSub;		//The submenu that is open now.
	MenuItem *pOpenItem;		//The item that opened it.
	uint uClosedAt;
	MenuItem *pFirst;
	MenuPopup *pPopup;		//Made when it is displayed the first time.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

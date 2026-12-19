////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_MAINMENU_H_
#define _FORMS_MAINMENU_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainMenu: the menu bar at the top of a form, see Form::SetMainMenu(). Each of its menus drops down below it, and
        works like a ContextMenu:

            ContextMenu *pFile = this->Menu.Add("&File");
            pFile->Add("&Open...", this, &MainForm::OnOpen)->SetShortcut(KEY_O, KEYMOD_CTRL);
            pFile->AddSeparator();
            pFile->Add("E&xit", this, &MainForm::OnExit);
            this->SetMainMenu(&this->Menu);

    Alt with the letter after the "&" opens a menu, and F10 the first one. While one is open, Left and Right open the
        next one, and so does the mouse over another one. The shortcuts of the items work while the menus are closed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "Menu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAINMENU_HEIGHT		22
#define MAINMENU_MAX_MENUS	12

class MainMenu : public Control {
public:
	MainMenu(void);
	virtual ~MainMenu(void);

	ContextMenu *Add(const char *sText);	//A menu, owned by the bar. NULL if there are too many.
	ContextMenu *Menu(int iIndex);
	int Count(void) { return this->iCount; }

	bool HandleKey(const KEYPRESS *pKey);	//For Form: Alt with a letter, F10, and the shortcuts.
	void OpenNext(ContextMenu *pFrom, bool bForward);	//For the open menu: Left and Right.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);

private:
	int MenuAt(int iX);				//-1 if there is none.
	int OpenIndex(void);			//The menu that is open, -1 if none is.
	void Open(int iIndex, bool bSelectFirst);
	int LeftOf(int iIndex);
	int WidthOf(int iIndex);

	char *sTexts[MAINMENU_MAX_MENUS];
	ContextMenu *pMenus[MAINMENU_MAX_MENUS];
	int iCount;
	int iHot;						//Under the mouse, -1 if none.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

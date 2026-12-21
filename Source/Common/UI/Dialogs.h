////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DIALOGS_H_
#define _DIALOGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Windows that ask the user something, for applications in graphics mode: messages, questions, typing a text, menus, and
        the progress of long operations.

    They are drawn over whatever is on the canvas and wait for an answer. The application redraws everything afterwards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"

#include "Canvas.h"
#include "Theme.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define UI_MAX_TEXT			512	//The longest text that InputText() takes, including the null.

//What Menu() returns when no item was chosen.
#define MENU_CANCEL			-1	//Esc, or CTRL+C.
#define MENU_PREVIOUS		-2	//The left arrow: the menu to the left in a menu bar.
#define MENU_NEXT			-3	//The right arrow.
#define MENU_OUTSIDE		-4	//A click outside of the menu, see LastEvent.

class Dialogs {
public:
	void Initialize(Canvas *pScreen);

	//Returns the index of the button, or -1 for Esc. The first letter of a button also chooses it.
	int Ask(const char *sTitle, const char *sText, const char **sButtons, int iButtons);
	void Message(const char *sTitle, const char *sText);
	bool Confirm(const char *sTitle, const char *sText);	//Yes or No.

	//All of the text starts selected, so that typing replaces it. Returns false if cancelled, or if left empty. With
	//	bExact the spaces at the ends stay, and it can be empty.
	bool InputText(const char *sTitle, const char *sPrompt, char *sInOut, int iMaxSize, bool bExact = false);

	//Displays how far a long operation is. Does not wait, call Cancelled() in between.
	void ShowProgress(const char *sTitle, const char *sText, ui64 uDone, ui64 uTotal);
	bool Cancelled(void);	//Esc or CTRL+C was pressed since ResetCancel().
	void ResetCancel(void);

	/*
		A menu with its top left corner at iX, iY. Each item is "Text", or "Text\tShortcut" to display a key on the right,
			or "-" for a line between items. pEnabled can be NULL if all are enabled. Returns the index of the item, or
			one of MENU_*.
	*/
	int Menu(int iX, int iY, const char **sItems, const bool *pEnabled, int iCount);
	int MenuWidth(const char **sItems, int iCount);
	MOUSEEVENT LastEvent;	//The click that closed a menu with MENU_OUTSIDE.

	void DrawDialog(int iX, int iY, int iWidth, int iHeight, const char *sTitle);
	void DrawButton(int iX, int iY, int iWidth, int iHeight, const char *sText, bool bEnabled, bool bDefault);

private:
	Canvas *pScreen;
	bool bCancel;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_H_
#define _API_DESKTOP_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The desktop that the application is on: the screen where its forms are, see "Documentation/Forms/Design.md". A
        application is on the desktop of the application that started it. One with forms that was started elsewhere joins the
        desktop that runs. Applications use the Forms library, not this.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Desktop {
	bool Create(uint uWidth, uint uHeight, uint uColor); //Turns the console into a desktop. False if it is on one already.
	bool GetInfo(SYSDESKTOPINFO *pOut);					//False if the application is on no desktop.
	bool IsRunning(void);								//There is a desktop, also when this application is not on it.
	bool Join(void);									//Puts this application on the desktop that runs. False if there is none.
	uint List(SYSFORMINFO *pOut, uint uMaxCount);		//All forms, from the top down, also those that did not fit.
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight); //For the owner: what maximized forms get.

	bool SetSize(uint uWidth, uint uHeight);			//For the owner: another size of Graphics::GetMode(). The forms stay.

	//Every application on the desktop reads the preferences and the theme again, and draws its forms with them. Call it after a change of the files.
	bool PreferencesChanged(void);

	//The next event for any form of this application. False if the time was up or CTRL+C came.
	bool WaitEvent(FORMEVENT *pOut, uint uTimeout = WAIT_FOREVER);

	bool Activate(uint uForm);							//Any form, also of other applications. Displays it again if it is minimized.
	bool SetState(uint uForm, uint uState);				//FORMSTATE_*. Any form, but only for the owner of the desktop: the taskbar.

	//Drags files from a form of this application to any other, while uButton is down on it: see SYS_DRAG_START. Forms use Form::DoDragFiles().
	bool StartDrag(uint uForm, const char *const *sPaths, uint uCount, uint uButton);
	char **GetDrag(uint uId, uint *pCount);				//Release it with one free(), the paths too. NULL if there are none, or without memory.
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

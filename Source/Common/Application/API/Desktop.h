///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_H_
#define _API_DESKTOP_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The desktop that the application is on: the screen where its windows are, see "Documentation/Forms/Design.md". A
        application is on the desktop of the application that started it. One with windows that was started elsewhere joins the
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
	uint List(SYSWINDOWINFO *pOut, uint uMaxCount);		//All windows, from the top down, also those that did not fit.
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight); //For the owner: what maximized windows get.

	bool SetSize(uint uWidth, uint uHeight);			//For the owner: another size of Graphics::GetMode(). The windows stay.

	//Every application on the desktop reads the preferences and the theme again, and draws its windows with them. Call it after a change of the files.
	bool PreferencesChanged(void);

	//The next event for any window of this application. False if the time was up or CTRL+C came.
	bool WaitEvent(WINDOWEVENT *pOut, uint uTimeout = WAIT_FOREVER);

	bool Activate(uint uWindow);						//Any window, also of other applications. Displays it again if it is minimized.
	bool SetState(uint uWindow, uint uState);			//WINDOWSTATE_*. Any window, but only for the owner of the desktop: the taskbar.
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

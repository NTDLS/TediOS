///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_H_
#define _API_DESKTOP_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The desktop that the program is on: the screen where its windows are, see "Documentation/Forms/Design.md". A
        program is on the desktop of the program that started it. One with windows that was started elsewhere joins the
        desktop that runs. Programs use the Forms library, not this.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Desktop {
	bool Create(uint uWidth, uint uHeight, uint uColor); //Turns the console into a desktop. False if it is on one already.
	bool GetInfo(SYSDESKTOPINFO *pOut);					//False if the program is on no desktop.
	bool IsRunning(void);								//There is a desktop, also when this program is not on it.
	bool Join(void);									//Puts this program on the desktop that runs. False if there is none.
	uint List(SYSWINDOWINFO *pOut, uint uMaxCount);		//All windows, from the top down, also those that did not fit.
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight); //For the owner: what maximized windows get.

	//The next event for any window of this program. False if the time was up or CTRL+C came.
	bool WaitEvent(WINDOWEVENT *pOut, uint uTimeout = WAIT_FOREVER);

	bool Activate(uint uWindow);						//Any window, also of other programs. Shows it again if it is minimized.
	bool SetState(uint uWindow, uint uState);			//WINDOWSTATE_*. Any window, but only for the owner of the desktop: the taskbar.
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

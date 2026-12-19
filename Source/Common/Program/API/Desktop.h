///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_H_
#define _API_DESKTOP_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The desktop that the program is on: the screen where its windows are, see "Documentation/Forms/Design.md". A
        program is on the desktop of the program that started it. Programs use the Forms library, not this.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Desktop {
	bool Create(uint uWidth, uint uHeight, uint uColor); //Turns the console into a desktop. False if it is on one already.
	bool GetInfo(SYSDESKTOPINFO *pOut);					//False if the program is on no desktop.
	uint List(SYSWINDOWINFO *pOut, uint uMaxCount);		//All windows, from the top down, also those that did not fit.
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight); //For the owner: what maximized windows get.

	//The next event for any window of this program. False if the time was up or CTRL+C came.
	bool WaitEvent(WINDOWEVENT *pOut, uint uTimeout = WAIT_FOREVER);

	//Any window, for the owner of the desktop: the taskbar.
	bool Activate(uint uWindow);
	bool SetState(uint uWindow, uint uState);			//WINDOWSTATE_*
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

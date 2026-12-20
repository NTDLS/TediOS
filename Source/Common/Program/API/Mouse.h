////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_MOUSE_H_
#define _API_MOUSE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The mouse, and waiting for a key or the mouse.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Only works in graphics mode. The kernel draws the pointer.
namespace Mouse {
	bool ShowPointer(void);				//Returns false if there is no mouse.
	void HidePointer(void);
	bool TryGetEvent(MOUSEEVENT *pOut);	//Returns false if nothing has happened.

	//For looking around with the mouse: the pointer is hidden and stays where it is, and GetMotion() tells how far the mouse moved.
	//	Only while the application has the keyboard: it ends when another window or console gets that, GetMotion() returns false then.
	bool Capture(void);
	void Release(void);
	bool GetMotion(MOUSEMOTION *pOut);	//Since the last time.
};


//Waits for a key or a mouse event. Then use Keyboard::TryGetKey() and Mouse::TryGetEvent() until both return false.
void WaitForInput(void); //Also returns when CTRL+C has been pressed, see Keyboard::KillCommand().

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

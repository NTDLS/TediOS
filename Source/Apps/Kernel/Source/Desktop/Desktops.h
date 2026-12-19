////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPS_H_
#define _DESKTOPS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktops: windows of several programs on the screen of one console, see "Documentation/Forms/Design.md".

    A desktop belongs to the console of the program that created it, its owner. A program belongs to the desktop of the
        program that started it (PROCESS::uDesktop). Each window belongs to one program, which draws all of it: the
        kernel only keeps a copy of its pixels, combines the visible windows on the screen, and sends the mouse and the
        keys to the right window. The events of all windows of a program are in one queue.
    Everything here runs on the first CPU and never waits in the middle of changing something, see Scheduler.h, so it
        needs no locks. Only the input thread and WaitEvent() wait, and only before or after.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Virtual_Console;

namespace Desktops {
	bool Initialize(void);		//After the scheduler: the thread that reads the input of the desktop in front.

	//For the current program, see SysCall.H for the system calls.
	bool Create(uint uWidth, uint uHeight, uint uColor);
	bool GetInfo(SYSDESKTOPINFO *pOut);
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight);	//Only for the owner.
	uint List(SYSWINDOWINFO *pOut, uint uMaxCount);
	uint CreateWindow(const WINDOWCREATE *pIn);
	bool DestroyWindow(uint uWindow);
	bool SetBounds(uint uWindow, int iX, int iY, uint uWidth, uint uHeight);
	bool SetState(uint uWindow, uint uState);
	bool SetTitle(uint uWindow, const char *sTitle);
	bool Activate(uint uWindow);
	bool GetDrawSize(uint uWindow, uint *pWidth, uint *pHeight); //Of a window of the current program, for SYS_WINDOW_DRAW.
	bool Draw(uint uWindow, const GRAPHICSIMAGE *pImage); //The image is checked already, see GetDrawSize().
	bool WaitEvent(WINDOWEVENT *pOut, uint uTimeout);

	//A program has ended: closes its windows and its queue, and the desktop that it owns.
	void CloseProgram(uint uProgramId);

	//The program of the active window on the desktop of the console, 0 if there is none. For CTRL+C.
	uint ActiveProgram(struct _tag_Virtual_Console *pConsole);

	//The index of the console with the desktop of the current program, 0 if it is on none.
	uint CurrentConsole(void);

	//Tells a program that a console it hosts changed, see Consoles.h: WINDOWEVENT_CONSOLE.
	void ConsoleChanged(uint uHostId, uint uProgramId);

	//The console of a desktop came to the front: draws all of it.
	void ConsoleShown(struct _tag_Virtual_Console *pConsole);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

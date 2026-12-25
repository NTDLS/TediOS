////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPS_H_
#define _DESKTOPS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktops: windows of several processes on the screen of one console, see "Documentation/Forms/Design.md".

    A desktop belongs to the console of the process that created it, its owner. A process belongs to the desktop of the
        process that started it (PROCESS::uDesktop). Each window belongs to one process, which draws all of it: the
        kernel uses the same pixels, combines the visible windows on the screen, and sends the mouse and the keys to the
        right window. The events of all windows of a process are in one queue.
    Everything here runs on the first CPU and never waits in the middle of changing something, see Scheduler.h, so it
        needs no locks. Only the input thread and WaitEvent() wait, and only before or after.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Virtual_Console;

//They take gDisplayLock themselves, see Consoles.h.
namespace Desktops {
	bool Initialize();		//After the scheduler: the thread that reads the input of the desktop in front.

	//For the current process, see SysCall.H for the system calls.
	bool Create(uint uWidth, uint uHeight, uint uColor);
	bool GetInfo(SYSDESKTOPINFO *pOut);
	bool Join(bool bJoin);		//See SYS_DESKTOP_JOIN.
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight);	//Only for the owner.
	bool SetSize(uint uWidth, uint uHeight);	//Only for the owner, see SYS_DESKTOP_SETSIZE.
	void SetRemoteSize(uint uWidth, uint uHeight);	//See SYS_REMOTE_SETSIZE.
	bool PreferencesChanged(void);	//See SYS_DESKTOP_PREFERENCES.
	uint List(SYSWINDOWINFO *pOut, uint uMaxCount);
	uint CreateWindow(const WINDOWCREATE *pIn);
	bool DestroyWindow(uint uWindow);
	bool SetBounds(uint uWindow, int iX, int iY, uint uWidth, uint uHeight);
	bool SetState(uint uWindow, uint uState);
	bool SetTitle(uint uWindow, const char *sTitle);
	bool Activate(uint uWindow);
	uintptr_t GetPixels(uint uWindow); //Where the process has them.
	bool Draw(uint uWindow, uint uX, uint uY, uint uWidth, uint uHeight);
	bool WaitEvent(WINDOWEVENT *pOut, uint uTimeout);

	//For shutting down: asks every window but those of the owner of its desktop to close, with WINDOWEVENT_CLOSE.
	void AskToClose(void);
	bool HasProcessWindows(void);	//Is one of them still there?

	//A process has exited: closes its windows and its queue, and the desktop that it owns.
	void CloseProcess(uint uProcessId);

	//The process of the active window on the desktop of the console, 0 if there is none. For CTRL+C. With gDisplayLock.
	uint ActiveProcess(struct _tag_Virtual_Console *pConsole);

	//The index of the console with the desktop of the current process, 0 if it is on none.
	uint CurrentConsole(void);

	//Tells a process that a console it hosts changed, see Consoles.h: WINDOWEVENT_CONSOLE. Needs no lock.
	void ConsoleChanged(uint uHostId, uint uProcessId);

	//The console of a desktop came to the front: draws all of it.
	void ConsoleShown(struct _tag_Virtual_Console *pConsole);

	//There was no mouse until now: the desktops get a pointer.
	void MouseArrived(void);

	//Another console is in front. With gDisplayLock.
	void FrontChanged(void);
	//Without a lock, for the keyboard: is a desktop in front, and whose window is the active one on it? 0 for none.
	bool IsFront(void);
	uint FrontProcess(void);

	//Makes the queue of WINDOWEVENTs of the current process. Events for a process without one are lost.
	void NeedEvents(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

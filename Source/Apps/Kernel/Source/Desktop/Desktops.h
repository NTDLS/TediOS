////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPS_H_
#define _DESKTOPS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktops: forms of several processes on the screen of one console, see "Documentation/Forms/Design.md".

    A desktop belongs to the console of the process that created it, its owner. A process belongs to the desktop of the
        process that started it (PROCESS::uDesktop). Each form belongs to one process, which draws all of it: the
        kernel uses the same pixels, combines the visible forms on the screen, and sends the mouse and the keys to the
        right form. The events of all forms of a process are in one queue.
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
	uint List(SYSFORMINFO *pOut, uint uMaxCount);
	uint CreateForm(const FORMCREATE *pIn);
	bool DestroyForm(uint uForm);
	bool SetBounds(uint uForm, int iX, int iY, uint uWidth, uint uHeight);
	bool SetState(uint uForm, uint uState);
	bool SetTitle(uint uForm, const char *sTitle);
	bool Activate(uint uForm);
	uintptr_t GetPixels(uint uForm); //Where the process has them.
	bool Draw(uint uForm, uint uX, uint uY, uint uWidth, uint uHeight);
	bool WaitEvent(FORMEVENT *pOut, uint uTimeout);
	bool StartDrag(uint uForm, const void *pData, uint uBytes, uint uButton);	//See SYS_DRAG_START.
	uint GetDrag(uint uId, void *pOut, uint uBytes);	//See SYS_DRAG_GET.

	//For shutting down: asks every form but those of the owner of its desktop to close, with FORMEVENT_CLOSE.
	void AskToClose(void);
	bool HasProcessForms(void);		//Is one of them still there?

	//A process has exited: closes its forms and its queue, and the desktop that it owns.
	void CloseProcess(uint uProcessId);

	//The process of the active form on the desktop of the console, 0 if there is none. For CTRL+C. With gDisplayLock.
	uint ActiveProcess(struct _tag_Virtual_Console *pConsole);

	//The index of the console with the desktop of the current process, 0 if it is on none.
	uint CurrentConsole(void);

	//Tells a process that a console it hosts changed, see Consoles.h: FORMEVENT_CONSOLE. Needs no lock.
	void ConsoleChanged(uint uHostId, uint uProcessId);

	//The console of a desktop came to the front: draws all of it.
	void ConsoleShown(struct _tag_Virtual_Console *pConsole);

	//There was no mouse until now: the desktops get a pointer.
	void MouseArrived(void);

	//Another console is in front. With gDisplayLock.
	void FrontChanged(void);
	//Without a lock, for the keyboard: is a desktop in front, and whose form is the active one on it? 0 for none.
	bool IsFront(void);
	uint FrontProcess(void);

	//Makes the queue of FORMEVENTs of the current process. Events for a process without one are lost.
	void NeedEvents(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

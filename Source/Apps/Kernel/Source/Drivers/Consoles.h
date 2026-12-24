////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CONSOLES_H_
#define _CONSOLES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Virtual consoles: screens with a keyboard. SYS_PROCESS_SHOW brings the console of a process to the front ("Switch Id"
        in the shell), Alt+F1 the first one, of the shell.

    Every process has a console. The shell has the first one, a process that another one runs shares its console, and
        a process that is started (SYS_PROCESS_START) gets a new console of its own, as many as memory allows.
    When a started process exits, its console is freed. If it is in front, that happens when it leaves the front, so that
        the last text can be read.
    Only the console in front gets keys, mouse events and CTRL+C, and only it can draw in graphics mode: a process in the
        background waits in those system calls until its console comes to the front. Text works in the background too, see
        Console.h.

    A process can also host the console of a process that it starts (SYS_CONSOLE_START), like Cmd, which displays it in a
        window: it reads the text, and sends the keys. Then the keyboard and the mouse are not for that console, except
        when a process on it uses graphics: it comes to the front meanwhile, and the console that the host is seen on
        comes back when the graphics end. The host still has the last text after that process exited, until the host ends
        or calls SYS_PROCESS_KILL.

    Switching happens in a thread of its own, because it can take a while: a console in graphics mode keeps a copy of the
        screen while it is in the background, and the video BIOS has to change the mode. The same thread does CTRL+C, so that the
        interrupt of the keyboard needs no locks but its own.

    The locks: gDisplayLock is for the screen, for which console is in front, for the table of consoles and everything in a VCONSOLE but
        its text (which has a mutex of its own, see Console.h), its keys (gInputLock) and pForeground (the lock of the processes). Desktops
        and windows have it too. The functions here take it themselves, unless they say something else.
    Each process has a pointer to its console. The console is only freed after the process, so Current() needs no lock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"
#include "Console.h"
#include "../Core/Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HOSTED_KEYS		32	//That were not read yet, more are dropped.

extern MUTEX gDisplayLock;

typedef struct _tag_Virtual_Console {
	TextConsole Text;
	uint uIndex;				//In the table of consoles, 0 for the shell. Used again after it was freed.
	bool bInUse;				//Its process runs. The first one always belongs to the shell.
	uint uProcessId;			//Of the started process, also after it exited.
	struct _tag_Process *pForeground; //The process that gets CTRL+C: the last one that was run on it.
	volatile bool bBreak;		//CTRL+C has been pressed, see KBD->KillCommand().

	//Graphics mode, 0 in text mode. In the background, the screen is in Saved.
	uint uGraphicsWidth;
	uint uGraphicsHeight;
	bool bPointer;				//The mouse pointer is displayed.
	byte *pSaved;

	//A desktop, see "Desktop/Desktops.h". Its keys and mouse events belong to it, not to the processes of the console, and
	//	it draws itself again when it comes to the front, instead of saving the screen.
	struct _tag_Desktop *pDesktop;

	//Hosted by a process, see above.
	bool bHosted;				//Also after its host ended.
	volatile uint uHostId;		//The process that displays it, 0 when that ended.
	uint uHome;					//The console with the desktop of the host.
	uint uResult;				//PROCESS_RUNNING, or how its process exited.
	int iExitCode;
	bool bTextOnly;				//Its host is somewhere else, see SYSCONSOLESTART.
	KEYPRESS Keys[HOSTED_KEYS];	//From the host, the oldest first.
	volatile uint uKeyCount;

	char *pPaste;				//What it still types of the clipboard, see "Core/Clipboard.h". NULL for nothing.
	uint uPasteAt;
	uint uPasteBytes;

	struct _tag_Pipe *pPipe;	//The text of its processes goes there, see "Core/Pipes.h". NULL for the screen.
} VCONSOLE;

namespace Consoles {
	bool Initialize(void);		//The first console, before anything else.
	bool StartSwitching();	//After the scheduler: the thread that switches.

	VCONSOLE *Current(void);	//Of the current process.
	VCONSOLE *Front(void);		//With gDisplayLock.
	VCONSOLE *Get(uint uIndex);	//NULL if there is no such console (anymore). With gDisplayLock.
	bool IsFront(void);			//Is the console of the current process in front, and not a desktop? Always on the blue screen.
	//Waits until it is, and takes gDisplayLock, so that it stays in front. Returns false, without the lock, if CTRL+C or the end of the process
	//	stopped it. Not with gDisplayLock.
	bool LockFront(void);

	VCONSOLE *Allocate(void);	//A new console for a process that is started, NULL without memory.
	void Release(VCONSOLE *pConsole, bool bKeep); //Its process exited. Without bKeep, freed once it is not in front.
	void Dismiss(VCONSOLE *pConsole); //Frees the console of an ended process, or once it is not in front.

	void RequestSwitch(uint uIndex); //Also from the keyboard interrupt.
	//CTRL+C, from the keyboard interrupt: for the process in front, which on a desktop is the process of the active
	//	window. The thread does it.
	void Break(void);

	//Back to text mode, for the console of a process that exited or crashed. Also for consoles in the background.
	//	A hosted one leaves the front.
	void StopGraphics(VCONSOLE *pConsole);
	bool LockForGraphics(void); //Like LockFront(), before graphics start. Brings a hosted console to the front.
	bool StartGraphics(uint uWidth, uint uHeight); //For the console of the current process: waits until it is in front.
	void GraphicsStarted(uint uWidth, uint uHeight); //For the console of the current process, which is in front. With gDisplayLock.
	//Hosted consoles:
	void StartHosting(VCONSOLE *pConsole, const SYSCONSOLESTART *pOptions); //The current process is the host. pOptions can be NULL.
	VCONSOLE *FindHosted(uint uProcessId); //Started and hosted by the current process, NULL if there is no such console. With gDisplayLock.
	bool SendKey(VCONSOLE *pConsole, const KEYPRESS *pKey);
	bool TakeHostedKey(VCONSOLE *pConsole, KEYPRESS *pKey);
	void BreakHosted(VCONSOLE *pConsole); //CTRL+C
	void TellHost(VCONSOLE *pConsole); //It changed: WINDOWEVENT_CONSOLE, or the end of WaitForChange(). Without gDisplayLock.
	bool WaitForChange(uint uProcessId, uint uTimeout); //See SYS_CONSOLE_WAIT.
	bool CanUseGraphics(void);	//False for the current process if what it displays goes to another system, or into a pipe.
	void CloseHost(uint uProcessId); //The host ended: so do the processes on its consoles.
	void ShowHome(VCONSOLE *pConsole); //Brings the desktop of the host to the front.

	void Panic(void);			//The blue screen: the console of the current thread comes to the front at once.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

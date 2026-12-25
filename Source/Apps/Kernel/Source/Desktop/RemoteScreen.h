////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _REMOTESCREEN_H_
#define _REMOTESCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Lets one process see the screen and use the keyboard and the mouse, for somebody at another system: RDPSERV. It is the screen as it is, with
        whichever console is in front: a desktop, a game, or the text of the shell.

    Everything in graphics mode is drawn with GraphicsScreen::Draw(). While a process watches, that also goes into a copy in memory, which
        remembers what has changed in tiles. Without one, this costs nothing. The pointer is not in the copy: the other system has its own.
    The keys and the mouse go to the drivers, as if they came from another keyboard and mouse. So they do what those do, also Alt+F1 and CTRL+C.

    The desktop in front gets the size that the other system asks for, also one that the video card does not have: see GraphicsScreen::StartAny().
        When nobody watches any more, it gets its own one again.

    All of it has gDisplayLock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace RemoteScreen {
	//For the current process, see SysCall.H for the system calls.
	bool Start(void);
	void Stop(void);
	bool Read(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, ushort *pText);
	bool SetSize(uint uWidth, uint uHeight);
	bool Input(const SCREENINPUT *pIn, bool bForce);

	void CloseProcess(uint uProcessId);		//It has ended.

	//For GraphicsScreen, with gDisplayLock:
	void SizeChanged(uint uWidth, uint uHeight);	//0 for text mode. Everything is black then.
	void Drawn(const GRAPHICSIMAGE *pImage);
	void Restored(void);					//Something was drawn without Draw().
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

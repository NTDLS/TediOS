////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_REMOTESCREEN_H_
#define _API_REMOTESCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The screen of the system for somebody at another one, like RDPSERV: what is on it, whichever application that is, and keys and a mouse for it.
        Only one application at a time can do this.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace RemoteScreen {
	//False if another application does this. When it runs already in this one, everything counts as changed again.
	bool Start(void);
	void Stop(void);		//Also releases the keys that are down. Happens too when the application ends.

	//What is on the screen now. See SYSSCREENSTATE for what is in the buffers then:
	//	pPixels: uWidth * uHeight of 0x00RRGGBB. In graphics mode, the tiles that have changed since the last time are copied there, but only if this is
	//		the size of the screen. If not, make a buffer for the size in the state, and call it again. It can be NULL with 0 for both.
	//	pText: SCREEN_TEXT_BYTES, which text mode uses.
	//False if the screen can not be read, without memory or without Start().
	bool Read(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, ushort *pText);

	//The desktop in front gets this size, from SCREEN_MIN_SIZE to SCREEN_MAX_SIZE, whatever the video card can do. Read() has the size that it really is.
	//	0 and 0, or Stop(), gives the desktop its own size again.
	bool SetSize(uint uWidth, uint uHeight);

	//False if nobody has taken the last keys yet: try it again soon. With bForce, the oldest key is lost then.
	bool Send(const SCREENINPUT *pIn, bool bForce = false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

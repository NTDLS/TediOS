////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_CLIPBOARD_H_
#define _KERNEL_CLIPBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The clipboard: one text, or the paths of files, that all processes share, on every desktop and console. It stays when the process that copied it has ended.
    A console can type it, for LineEditor: see Paste().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

struct _tag_Mutex;
struct _tag_Virtual_Console;

extern struct _tag_Mutex gClipboardLock;	//Nothing else is locked with it, but memory.

namespace Clipboard {
	uint Set(const void *pText, uint uBytes, uint uKind);	//See SYS_CLIPBOARD_SET.
	uint Get(void *pOut, uint uBytes, uint uKind);	//See SYS_CLIPBOARD_GET.
	uint Changes(void);							//See SYS_CLIPBOARD_GETCHANGES.

	//What a console types, one character at a time. Any later Paste() on the same console replaces it.
	void Paste(struct _tag_Virtual_Console *pConsole);
	bool NextPasted(struct _tag_Virtual_Console *pConsole, char *pOut);	//False if there is nothing left.
	void StopPaste(struct _tag_Virtual_Console *pConsole);				//CTRL+C, or the console goes away.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

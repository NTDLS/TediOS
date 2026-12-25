////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_CLIPBOARD_CPP_
#define _KERNEL_CLIPBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Clipboard.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/SysCall.H"

#include "Clipboard.h"
#include "MemoryManager.h"
#include "Scheduler.h"

#include "../Drivers/Consoles.h"

MUTEX gClipboardLock;

static char *gpText;		//NULL while it is empty.
static uint guBytes;
static uint guKind = CLIPBOARD_TEXT;
static uint guChanges = 1;	//Never 0.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Clipboard::Set(const void *pText, uint uBytes, uint uKind)
{
	char *pNew = NULL;
	if(uBytes > CLIPBOARD_MAX_SIZE || (uKind != CLIPBOARD_TEXT && uKind != CLIPBOARD_FILES))
	{
		return 0;
	}
	if(uBytes)
	{
		pNew = (char *)malloc(uBytes);
		if(!pNew)
		{
			return 0;
		}
		memcpy(pNew, pText, uBytes);
	}
	char *pOld;
	uint uChange;
	{
		MutexGuard Guard(&gClipboardLock);
		pOld = gpText;
		gpText = pNew;
		guBytes = uBytes;
		guKind = uKind;
		guChanges += (guChanges == 0xFFFFFFFFu) ? 2 : 1;
		uChange = guChanges;
	}
	if(pOld)
	{
		free(pOld);
	}
	return uChange;
}

uint Clipboard::Get(void *pOut, uint uBytes, uint uKind)
{
	MutexGuard Guard(&gClipboardLock);
	if(uKind != guKind)
	{
		return 0;
	}
	uBytes = (uBytes > guBytes) ? guBytes : uBytes;
	if(uBytes)
	{
		memcpy(pOut, gpText, uBytes);
	}
	return guBytes;
}

uint Clipboard::Changes(void)
{
	return AtomicLoad(&guChanges);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A copy, because the clipboard can change while it is typed.
void Clipboard::Paste(VCONSOLE *pConsole)
{
	StopPaste(pConsole);
	MutexGuard Guard(&gClipboardLock);
	if(!guBytes || guKind != CLIPBOARD_TEXT || pConsole->pPaste)
	{
		return;
	}
	pConsole->pPaste = (char *)malloc(guBytes);
	if(pConsole->pPaste)
	{
		memcpy(pConsole->pPaste, gpText, guBytes);
		pConsole->uPasteBytes = guBytes;
		pConsole->uPasteAt = 0;
	}
}

//The end of a line is one '\n', and a tab is a space. Everything else that is not a character is left out.
bool Clipboard::NextPasted(VCONSOLE *pConsole, char *pOut)
{
	if(!pConsole->pPaste)
	{
		return false; //Without the lock: nearly always.
	}
	{
		MutexGuard Guard(&gClipboardLock);
		while(pConsole->pPaste && pConsole->uPasteAt < pConsole->uPasteBytes)
		{
			const char cChar = pConsole->pPaste[pConsole->uPasteAt++];
			const char cNext = (pConsole->uPasteAt < pConsole->uPasteBytes) ? pConsole->pPaste[pConsole->uPasteAt] : '\0';
			if((byte)cChar >= ' ' || cChar == '\n' || cChar == '\t' || (cChar == '\r' && cNext != '\n'))
			{
				*pOut = (cChar == '\r') ? '\n' : (cChar == '\t') ? ' ' : cChar;
				return true;
			}
		}
	}
	StopPaste(pConsole);
	return false;
}

void Clipboard::StopPaste(VCONSOLE *pConsole)
{
	MutexGuard Guard(&gClipboardLock);
	if(pConsole->pPaste)
	{
		free(pConsole->pPaste);
		pConsole->pPaste = NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

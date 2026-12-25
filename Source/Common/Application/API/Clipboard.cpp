////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_CLIPBOARD_CPP_
#define _API_CLIPBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Clipboard.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "Clipboard.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Clipboard::SetText(const char *pText, uint uLength, uint *pChange)
{
	const uint uChange = SysCall(SYS_CLIPBOARD_SET, (uintptr_t)pText, uLength);
	if(pChange)
	{
		*pChange = uChange;
	}
	return uChange != 0;
}

uint Clipboard::Changes(void)
{
	return SysCall(SYS_CLIPBOARD_GETCHANGES);
}

//Another application can copy something between the two calls: then it starts again.
char *Clipboard::GetText(uint *pLength)
{
	uint uSize = SysCall(SYS_CLIPBOARD_GET, 0, 0);
	*pLength = 0;
	while(uSize)
	{
		char *pText = (char *)malloc(uSize + 1);
		if(!pText)
		{
			return NULL;
		}
		const uint uNow = SysCall(SYS_CLIPBOARD_GET, (uintptr_t)pText, uSize);
		if(uNow && uNow <= uSize)
		{
			pText[uNow] = '\0';
			*pLength = uNow;
			return pText;
		}
		free(pText);
		uSize = uNow;
	}
	return NULL;
}

bool Clipboard::HasText(void)
{
	return SysCall(SYS_CLIPBOARD_GET, 0, 0) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

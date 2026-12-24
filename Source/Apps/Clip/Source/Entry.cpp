////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CLIP_ENTRY_CPP_
#define _CLIP_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The clipboard on the command line: "dir | clip" and "clip < file.txt" copy the text, "clip" displays what was copied, and so "clip > file.txt"
        saves it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FIRST_SIZE	65536

//Copies all of the input. False, with a message, if it was too much.
static bool CopyInput(void)
{
	uint uSize = FIRST_SIZE;
	uint uLength = 0;
	uint uGot;
	char *pText = (char *)malloc(uSize);
	while(pText && (uGot = GetPipeInput(pText + uLength, uSize - uLength)) != 0)
	{
		uLength += uGot;
		if(uLength == uSize)
		{
			uSize *= 2;
			char *pMore = (uLength < CLIPBOARD_MAX_SIZE) ? (char *)realloc(pText, uSize) : NULL;
			if(!pMore)
			{
				free(pText);
			}
			pText = pMore;
		}
	}
	const bool bCopied = pText && !Keyboard::KillCommand() && Clipboard::SetText(pText, uLength);
	free(pText);
	if(!bCopied)
	{
		printf("The text was not copied: there is not enough memory, or it is longer than %u MB.\n", CLIPBOARD_MAX_SIZE / 1024 / 1024);
	}
	return bCopied;
}

extern "C" int ApplicationMain(void)
{
	if(HasPipeInput())
	{
		return CopyInput() ? 0 : 1;
	}
	uint uLength;
	char *pText = Clipboard::GetText(&uLength);
	if(!IsOutputPiped())
	{
		printf("\n");
	}
	if(!pText)
	{
		if(!IsOutputPiped())
		{
			printf("The clipboard is empty.\n");
		}
		return 1;
	}
	Console::PutS(pText);
	free(pText);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

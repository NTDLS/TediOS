////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_KEYBOARD_CPP_
#define _API_KEYBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Keyboard.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "../../String.H"
#include "Keyboard.h"
#include "Console.h"
#include "Heap.h"
#include "Time.h"
#include "PipedProcess.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//The next line of the input, without its end. What does not fit is left out.
static char *ReadInputLine(char *sOut, int iMaxSize, int *pOutSize)
{
	int iLength = 0;
	char cChar;
	bool bAny = false;
	while(GetPipeInput(&cChar, 1) == 1)
	{
		bAny = true;
		if(cChar == '\n')
		{
			break;
		}
		if(cChar && iLength < iMaxSize - 1)
		{
			sOut[iLength++] = cChar;
		}
	}
	iLength -= (iLength > 0 && sOut[iLength - 1] == '\r') ? 1 : 0;
	sOut[iLength] = '\0';
	*pOutSize = iLength;
	return bAny ? sOut : NULL;
}

char *Keyboard::GetText(char *sOutBuf, int iMaxSize, int *iOutSize)
{
	if(HasPipeInput())
	{
		return ReadInputLine(sOutBuf, iMaxSize, iOutSize);
	}
	return SysCall(SYS_KBD_GETTEXT, (uintptr_t)sOutBuf, iMaxSize, (uintptr_t)iOutSize) ? sOutBuf : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *Keyboard::GetLine(uint *pOutLength)
{
	uint uSize = KEYBOARD_LINE_SIZE;
	uint uLength = 0;
	char *sLine = (char *)malloc(uSize);
	if(!sLine)
	{
		return NULL;
	}
	if(!HasPipeInput())
	{
		int iLength = 0;
		if(!GetText(sLine, uSize, &iLength))
		{
			free(sLine);
			return NULL;
		}
		uLength = iLength;
	}
	else
	{
		char cChar = '\0';
		bool bAny = false;
		while(cChar != '\n' && GetPipeInput(&cChar, 1) == 1)
		{
			bAny = true;
			if(uLength + 1 == uSize)
			{
				char *sMore = (char *)realloc(sLine, uSize * 2);
				if(!sMore)
				{
					free(sLine);
					return NULL;
				}
				sLine = sMore;
				uSize *= 2;
			}
			if(cChar && cChar != '\n')
			{
				sLine[uLength++] = cChar;
			}
		}
		if(!bAny)
		{
			free(sLine);
			return NULL;
		}
		uLength -= (uLength > 0 && sLine[uLength - 1] == '\r') ? 1 : 0;
		sLine[uLength] = '\0';
	}
	if(pOutLength)
	{
		*pOutLength = uLength;
	}
	return sLine;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::Pause(const char *sText)
{
	Console::PutS(sText);
	GetKey();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char Keyboard::GetKey(void)
{
	KEYPRESS KeyPress;
	GetKey(&KeyPress);
	return (char)KeyPress.cCharacter;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Keyboard::GetKey(KEYPRESS *pOut)
{
	SysCall(SYS_KBD_GETKEY, (uintptr_t)pOut, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::TryGetKey(KEYPRESS *pOut)
{
	return SysCall(SYS_KBD_GETKEY, (uintptr_t)pOut, false) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char Keyboard::GetAnswer(const char *sKeys)
{
	KEYPRESS KeyPress;
	do { //Sleep() ends early when CTRL+C comes, GetKey() would go on waiting for a key.
		while(!KillCommand() && TryGetKey(&KeyPress))
		{
			const char cKey = ToUpper((char)KeyPress.cCharacter);
			if(cKey && IndexOf(sKeys, cKey) >= 0)
			{
				printf("%c\n", cKey);
				return cKey;
			}
		}
	} while(Sleep(20));
	printf("\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::GetState(KEYSTATE *pOut)
{
	return SysCall(SYS_KBD_GETSTATE, (uintptr_t)pOut) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::KillCommand(void)
{
	return SysCall(SYS_KBD_GETBREAK) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Keyboard::KillCommand(bool bValue)
{
	return SysCall(SYS_KBD_SETBREAK, bValue) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PAGER_CPP_
#define _API_PAGER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Pager.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "Pager.h"
#include "Console.h"
#include "Keyboard.h"
#include "Time.h"

#define PIECE_SIZE	2048
#define KEY_TIME	20		//Milliseconds between looking for a key.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Pager::Pager(void)
{
	this->uColumn = 0;
	this->uLines = 0;
	this->bStopped = false;
}

void Pager::WaitForKey(void)
{
	static const char sPrompt[] = "-- More -- (Space, Enter, Q)";
	KEYPRESS Key;
	memset(&Key, 0, sizeof(Key));
	Console::PutS(sPrompt);
	while(!Keyboard::TryGetKey(&Key) || !Key.cCharacter)
	{
		if(!Sleep(KEY_TIME))
		{
			break;		//Ctrl+C
		}
	}
	const char cKey = ToUpper((char)Key.cCharacter);
	this->bStopped = (cKey == 'Q' || Keyboard::KillCommand());
	this->uLines = (cKey == '\r' || cKey == '\n') ? this->uLines - 1 : 0;
	Console::PutCh('\r');
	for(uint uChar = 0; uChar < sizeof(sPrompt) - 1; uChar++)
	{
		Console::PutCh(' ');
	}
	Console::PutCh('\r');
}

void Pager::Write(const char *sText)
{
	const uint uWidth = Console::Width();
	const uint uHeight = Console::Height();
	char sPiece[PIECE_SIZE];
	uint uPiece = 0;
	for(; *sText && !this->bStopped; sText++)
	{
		sPiece[uPiece++] = *sText;
		this->uColumn++;
		const bool bEnd = (*sText == '\n' || this->uColumn >= uWidth);
		if(bEnd || uPiece == sizeof(sPiece) - 1)
		{
			sPiece[uPiece] = '\0';
			uPiece = 0;
			Console::PutS(sPiece);
			this->bStopped = Keyboard::KillCommand();
		}
		if(bEnd && !this->bStopped)
		{
			//A line that is exactly as wide as the screen has gone to the next one already.
			this->uColumn = 0;
			if(++this->uLines + 1 >= uHeight)
			{
				this->WaitForKey();
			}
		}
	}
	sPiece[uPiece] = '\0';
	Console::PutS(sPiece);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

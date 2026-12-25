////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MORE_ENTRY_CPP_
#define _MORE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays text one screen at a time: "more file.txt", or what another command prints: "git log | more".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Prints a line. What the screen can not display becomes a dot, and a tab the spaces that it stands for.
static void PrintLine(Pager *pPager, const char *sLine, uint uLength)
{
	char sPart[256];
	uint uPart = 0;
	uint uColumn = 0;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const byte uCode = (byte)sLine[uChar];
		uint uCount = (uCode == '\t') ? 4 - uColumn % 4 : 1;
		for(uColumn += uCount; uCount > 0; uCount--)
		{
			sPart[uPart++] = (uCode == '\t') ? ' ' : (uCode < ' ') ? '.' : (char)uCode;
			if(uPart == sizeof(sPart) - 1)
			{
				sPart[uPart] = '\0';
				pPager->Write(sPart);
				uPart = 0;
			}
		}
	}
	sPart[uPart] = '\0';
	pPager->Write(sPart);
	if(uColumn == 0 || uColumn % Console::Width())
	{
		pPager->Write("\n");	//Otherwise the screen has gone to the next line already.
	}
}

static bool Display(Pager *pPager, const char *sPath)
{
	TextInput Input;
	if(!Input.Open(sPath))
	{
		if(sPath)
		{
			printf("%s: %s\n", FileSystem::LastErrorText(), sPath);
		}
		else{
			printf("Usage: more <files>, or: command | more\n");
		}
		return false;
	}
	const bool bPiped = IsOutputPiped();
	const char *sLine;
	uint uLength;
	while(!pPager->Stopped() && (sLine = Input.ReadLine(&uLength)) != NULL)
	{
		if(bPiped)
		{
			Console::PutS(sLine);
			Console::PutS("\n");
		}
		else{
			PrintLine(pPager, sLine, uLength);
		}
	}
	if(Input.Failed())
	{
		printf("%s\n", sPath ? FileSystem::LastErrorText() : "There is not enough memory.");
	}
	return !Input.Failed();
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[APPLICATION_MAX_PATH], sPath[APPLICATION_MAX_PATH];
	Pager Pages;
	bool bGood = true;
	bool bAny = false;
	if(!IsOutputPiped())
	{
		printf("\n");
	}
	while(!Pages.Stopped() && NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		bAny = true;
		bGood = FullPath(sWord, sPath) && Display(&Pages, sPath) && bGood;
	}
	if(!bAny)
	{
		bGood = Display(&Pages, NULL);
	}
	return bGood ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

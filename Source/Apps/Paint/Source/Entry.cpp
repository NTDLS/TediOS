////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_ENTRY_CPP_
#define _PAINT_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paint: a simple picture editor, a Forms application.

        PAINT         Starts with a new picture.
        PAINT <file>  Opens the picture, or starts a new one with that name. The path can be relative.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "PaintForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	//The name of the file, which can be between quotes.
	char sFile[APPLICATION_MAX_ARGUMENTS];
	strcpy(sFile, GetArguments());
	Trim(sFile);
	const int iLength = strlen(sFile);
	if(iLength >= 2 && sFile[0] == '"' && sFile[iLength - 1] == '"')
	{
		memmove(sFile, sFile + 1, iLength - 2);
		sFile[iLength - 2] = '\0';
	}

	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	PaintForm *pMain = new PaintForm(); //Too large for the stack.
	Application::SetExitOnCtrlC(false); //Unsaved work is not lost with CTRL+C.
	pMain->Start(sFile);
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

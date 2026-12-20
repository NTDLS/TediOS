////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NOTEPAD_ENTRY_CPP_
#define _NOTEPAD_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Notepad: a text editor, a Forms application.

        NOTEPAD         Starts with a new file.
        NOTEPAD <file>  Opens the file, or starts a new file with that name. The path can be relative.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "NotepadForm.h"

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
	Application::SetExitOnCtrlC(false); //CTRL+C copies.
	NotepadForm *pMain = new NotepadForm(); //Too large for the stack.
	pMain->Start(sFile);
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

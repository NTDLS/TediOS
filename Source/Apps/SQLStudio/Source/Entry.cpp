////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_ENTRY_CPP_
#define _SQLSTUDIO_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SQL Studio: opens a SQLite database, displays its tables, and runs statements on it.

        SQLSTUDIO           Starts without a database.
        SQLSTUDIO <file>    Opens the database, and asks to create it when it does not exist. The path can be relative.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	//The name of the file, which can be between quotes.
	char sFile[APPLICATION_MAX_PATH];
	(void)GetFileArgument(sFile); //Opening it fails if it is too long.

	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	MainForm *pMain = new MainForm(); //Too large for the stack.
	pMain->Start(sFile);
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

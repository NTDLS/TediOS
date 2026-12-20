////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_ENTRY_CPP_
#define _BROWSER_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Browser: displays web pages, over HTTP and from the disk. HTML with tables, forms, pictures (PNG and BMP) and simple
        style sheets. No scripts, and no HTTPS yet.
        BROWSER            Displays the home page.
        BROWSER <address>  Displays this page: "example.com", "http://10.0.0.5:8080/a.html" or the path of a file.
    Its settings, bookmarks, history and downloads are in AppData\Browser.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "BrowserForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sAddress[APPLICATION_MAX_ARGUMENTS];
	if(!NextArgument(&sArguments, sAddress, sizeof(sAddress)))
	{
		sAddress[0] = '\0';
	}

	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	BrowserForm *pMain = new BrowserForm(); //Too large for the stack.
	pMain->Start(sAddress);
	const int iResult = Application::Run(pMain);
	Exit(iResult); //The threads of the loader may still be waiting for a server.
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

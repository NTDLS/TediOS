////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_ENTRY_CPP_
#define _WEBSERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    WEBSERV: a web server for files. What it serves and how is in AppData\WebServ\Settings.yaml, see WebSettings.h. It
        runs until CTRL+C. To have it in the background, use "start webserv", or enable it in the application Startup.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "WebServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	WebSettings *pSettings = new WebSettings(); //Too large for the stack.
	SYSNETINFO Info;
	if(!pSettings->Load() || !Network::WaitForAddress(&Info))
	{
		delete pSettings;
		return 1;
	}

	WebServer *pServer = new WebServer(pSettings);
	const bool bStarted = pServer->Start();
	if(bStarted)
	{
		char sIp[IP_TEXT_SIZE];
		char sPort[16] = "";
		Network::FormatIp(Info.uIp, sIp);
		if(pSettings->uPort != WEB_DEFAULT_PORT)
		{
			snprintf(sPort, sizeof(sPort), ":%u", pSettings->uPort);
		}
		printf("\nWEBSERV on http://%s%s/ with the files of %s. CTRL+C stops.\n\n", sIp, sPort, pSettings->sRoot);
		pServer->Run();
		printf("Stopped.\n");
	}
	else{
		printf("Port %u is in use.\n", pSettings->uPort);
	}
	delete pServer;
	delete pSettings;
	return bStarted ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

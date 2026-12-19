////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_ENTRY_CPP_
#define _WEBSERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    WEBSERV: a web server for files. What it serves and how is in AppData\WebServ\Settings.yaml, see WebSettings.h. It
        runs until CTRL+C. To have it in the background, use "start webserv", also in AUTOEXEC.BAT.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "WebServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NETWORK_RETRY	5000	//Milliseconds before it asks DHCP again.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//At the start of the computer there can be no address yet, or the cable is not plugged in: it goes on asking.
static bool WaitForAddress(SYSNETINFO *pInfo)
{
	if(!Network::GetInfo(pInfo))
	{
		printf("There is no network card.\n");
		return false;
	}
	bool bTold = false;
	while(!pInfo->bConfigured)
	{
		if(!bTold)
		{
			printf("Waiting for an address from DHCP...\n");
			bTold = true;
		}
		if(!Network::UseDhcp())
		{
			Sleep(NETWORK_RETRY);
		}
		if(Keyboard::KillCommand() || !Network::GetInfo(pInfo))
		{
			return false;
		}
	}
	return true;
}

extern "C" int ProgramMain(void)
{
	WebSettings *pSettings = new WebSettings(); //Too large for the stack.
	SYSNETINFO Info;
	if(!pSettings->Load() || !WaitForAddress(&Info))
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_ENTRY_CPP_
#define _RDPSERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RDPSERV: a Remote Desktop server, to use this system from another one with the Remote Desktop Connection of Windows, or another client
        for RDP.
        RdpServ                     runs the server until CTRL+C. To have it in the background: "start rdpserv", or always, by
                                    enabling it in the application Startup.
        RdpServ password            asks for the password that clients need, and stores it.
        RdpServ password <text>     stores this one, for a startup file.

    What it keeps is in AppData\RdpServ, see RdpSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "RdpServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int RunServer(void)
{
	RdpSettings Settings;
	if(!Settings.Load())
	{
		return 1;
	}
	if(!ServicePassword(RDP_NAME).IsSet())
	{
		printf("Nobody could log in. Choose a password first:\n\n    rdpserv password\n");
		return 1;
	}
	SYSNETINFO Info;
	TlsCertificate Certificate;
	if(!RdpSettings::LoadCertificate(&Certificate) || !Network::WaitForAddress(&Info))
	{
		return 1;
	}

	RdpServer *pServer = new RdpServer(&Settings, &Certificate);
	const bool bStarted = pServer->Start();
	if(bStarted)
	{
		char sIp[IP_TEXT_SIZE];
		char sThumbprint[TLS_THUMBPRINT_SIZE];
		Network::FormatIp(Info.uIp, sIp);
		Certificate.GetThumbprint(sThumbprint);
		printf("\nRDPSERV on %s port %u. CTRL+C stops.\nThumbprint of the certificate: %s\n\n", sIp, Settings.uPort, sThumbprint);
		pServer->Run();
		printf("Stopped.\n");
	}
	delete pServer;
	return bStarted ? 0 : 1;
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[16];
	printf("\n");
	if(!NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		return RunServer();
	}
	if(strcmpi(sWord, "password") != 0)
	{
		printf("Usage: RDPSERV                  runs the server\n"
			"       RDPSERV password         asks for the password that clients need\n"
			"       RDPSERV password <text>  sets it\n");
		return 1;
	}
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	return ServicePassword(RDP_NAME).Change(sArguments);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

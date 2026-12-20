////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILESERV_ENTRY_CPP_
#define _FILESERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FILESERV: lets other systems manage the files of this one over the network, like FileTransfer on Windows. It runs
        until CTRL+C:

        FILESERV                    On port 2424, without a password.
        FILESERV <port> [password]  Like "FILESERV 2424 secret".

    Up to FILESERV_MAX_CLIENTS clients at once, each on a thread of its own. What they change is printed.
    The messages are in Protocol.h, the library in Common/Packets.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "FileServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	//The port, then the password.
	char sArguments[128];
	strncpy(sArguments, GetArguments(), sizeof(sArguments) - 1);
	sArguments[sizeof(sArguments) - 1] = '\0';
	char *sPassword = sArguments;
	while(*sPassword && *sPassword != ' ')
	{
		sPassword++;
	}
	if(*sPassword)
	{
		*sPassword++ = '\0';
		while(*sPassword == ' ')
		{
			sPassword++;
		}
	}
	const uint uPort = sArguments[0] ? atoi(sArguments) : FILESERV_PORT;
	if(uPort == 0 || uPort > 65535)
	{
		printf("Usage: FILESERV [port] [password]\n");
		return 1;
	}

	SYSNETINFO Info;
	if(!Network::GetInfo(&Info))
	{
		printf("There is no network card.\n");
		return 1;
	}
	if(!Info.bConfigured)
	{
		printf("Asking DHCP for an address...\n");
		if(!Network::UseDhcp() || !Network::GetInfo(&Info) || !Info.bConfigured)
		{
			printf("There is no address, see IPCONFIG.\n");
			return 1;
		}
	}

	FileServer *pServer = new FileServer(); //Too large for the stack.
	pServer->SetPassword(sPassword);
	if(!pServer->Start(uPort, FILESERV_MAX_CLIENTS))
	{
		printf("Port %u is in use.\n", uPort);
		delete pServer;
		return 1;
	}

	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(Info.uIp, sIp);
	printf("\nFILESERV on %s port %u, %s. Up to %u clients. CTRL+C stops.\n\n", sIp, uPort,
		*sPassword ? "with a password" : "without a password", FILESERV_MAX_CLIENTS);

	pServer->Run();
	delete pServer;
	printf("Stopped.\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

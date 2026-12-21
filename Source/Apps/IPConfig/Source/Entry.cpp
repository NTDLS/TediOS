////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IPCONFIG_ENTRY_CPP_
#define _IPCONFIG_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays and sets the network address.

        IPCONFIG                                    Displays the card and the addresses.
        IPCONFIG /RENEW                             Asks DHCP for an address.
        IPCONFIG /RELOAD                            Uses C:\System\Network.yaml again, after changing it.
        IPCONFIG /STATIC ip [mask [gateway [dns...]]]  Sets a fixed address until TediOS starts again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/NetworkSettings.h"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Copies the next word of the arguments, and moves past it. Returns false if there is none.
static bool NextWord(const char **psText, char *sOut, uint uMaxSize)
{
	const char *sText = *psText;
	while(*sText == ' ')
	{
		sText++;
	}
	uint uLength = 0;
	while(*sText && *sText != ' ')
	{
		if(uLength < uMaxSize - 1)
		{
			sOut[uLength++] = *sText;
		}
		sText++;
	}
	sOut[uLength] = '\0';
	*psText = sText;
	return uLength > 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads System\Network.yaml. False after displaying what is wrong in it. Without the file, it is DHCP.
static bool ReadSettings(NETWORKSETTINGS *pOut)
{
	memset(pOut, 0, sizeof(NETWORKSETTINGS));
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(NETWORK_SETTINGS_FILE, &Info))
	{
		return true;
	}
	static char sText[NETWORK_SETTINGS_SIZE + 4];
	memset(sText, 0, sizeof(sText));
	File Settings(NETWORK_SETTINGS_FILE, FILE_READ);
	if(Info.uSize > NETWORK_SETTINGS_SIZE || !Settings.IsOpen() || Settings.Read(sText, (uint)Info.uSize) != Info.uSize)
	{
		pOut->sError = "the file could not be read";
	}
	else{
		(void)ParseNetworkSettings(sText, pOut);
	}
	if(pOut->sError)
	{
		printf("%s, line %u: %s.\n", NETWORK_SETTINGS_FILE, pOut->uErrorLine, pOut->sError);
	}
	return !pOut->sError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void PrintAddress(const char *sLabel, uint uIp)
{
	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(uIp, sIp);
	printf("   %s%s\n", sLabel, uIp ? sIp : "(none)");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Show(void)
{
	SYSNETINFO Info;
	if(!Network::GetInfo(&Info))
	{
		printf("There is no network card.\n");
		return 1;
	}

	printf("\n%s\n", Info.sCard);
	printf("   MAC address . . . : %02X-%02X-%02X-%02X-%02X-%02X\n",
		Info.uMac[0], Info.uMac[1], Info.uMac[2], Info.uMac[3], Info.uMac[4], Info.uMac[5]);
	if(!Info.bConfigured)
	{
		printf("   Address . . . . . : %s\n", Info.bDhcp ? "(waiting for DHCP)" : "(none)");
	}
	else{
		PrintAddress(Info.bDhcp ? "Address (DHCP) . . : " : "Address (static) . : ", Info.uIp);
		PrintAddress("Subnet mask . . . : ", Info.uMask);
		PrintAddress("Gateway . . . . . : ", Info.uGateway);
		PrintAddress("DNS server  . . . : ", Info.uDns[0]);
		for(uint uServer = 1; uServer < NET_DNS_SERVERS && Info.uDns[uServer]; uServer++)
		{
			PrintAddress("                    ", Info.uDns[uServer]);
		}
	}
	printf("   Frames  . . . . . : %u received, %u sent\n", Info.uFramesIn, Info.uFramesOut);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int SetStatic(const char *sArguments)
{
	SYSNETINFO Info;
	memset(&Info, 0, sizeof(Info));
	uint *pValues[3 + NET_DNS_SERVERS] = { &Info.uIp, &Info.uMask, &Info.uGateway };
	for(uint uServer = 0; uServer < NET_DNS_SERVERS; uServer++)
	{
		pValues[3 + uServer] = &Info.uDns[uServer];
	}
	char sWord[32];
	uint uCount = 0;

	while(NextWord(&sArguments, sWord, sizeof(sWord)))
	{
		if(uCount >= 3 + NET_DNS_SERVERS || !Network::ParseIp(sWord, pValues[uCount]))
		{
			printf("Not an address: %s\n", sWord);
			return 1;
		}
		uCount++;
	}
	if(!Info.uIp)
	{
		printf("Usage: IPCONFIG /STATIC ip [mask [gateway [dns...]]]\n");
		return 1;
	}
	if(!Info.uMask)
	{
		Info.uMask = 0x00FFFFFFu; //255.255.255.0
	}
	if(!Network::Configure(&Info))
	{
		printf("There is no network card.\n");
		return 1;
	}
	return Show();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sCommand[16];

	NETWORKSETTINGS Settings;
	if(!NextWord(&sArguments, sCommand, sizeof(sCommand)))
	{
		const int iResult = Show();
		(void)ReadSettings(&Settings); //For its error, which made the system use DHCP.
		return iResult;
	}
	if(!strcmpi(sCommand, "/RENEW"))
	{
		printf("Asking DHCP for an address...\n");
		Keyboard::KillCommand(false);
		if(!Network::UseDhcp())
		{
			printf("No answer yet, it goes on asking.\n");
		}
		return Show();
	}
	if(!strcmpi(sCommand, "/RELOAD"))
	{
		if(!ReadSettings(&Settings))
		{
			return 1;
		}
		if(!Settings.Info.uIp)
		{
			printf("Asking DHCP for an address...\n");
		}
		Keyboard::KillCommand(false);
		if(!Network::Configure(&Settings.Info) && !Settings.Info.uIp)
		{
			printf("No answer yet, it goes on asking.\n");
		}
		return Show();
	}
	if(!strcmpi(sCommand, "/STATIC"))
	{
		return SetStatic(sArguments);
	}

	printf("Usage: IPCONFIG [/RENEW | /RELOAD | /STATIC ip [mask [gateway [dns...]]]]\n");
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IPCONFIG_ENTRY_CPP_
#define _IPCONFIG_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Shows and sets the network address.

        IPCONFIG                                    Shows the card and the addresses.
        IPCONFIG /RENEW                             Asks DHCP for an address.
        IPCONFIG /STATIC ip [mask [gateway [dns]]]  Sets a fixed address, like in C:\System\AUTOEXEC.BAT.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Program/API.h"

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
		PrintAddress("DNS server  . . . : ", Info.uDns);
	}
	printf("   Frames  . . . . . : %u received, %u sent\n", Info.uFramesIn, Info.uFramesOut);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int SetStatic(const char *sArguments)
{
	SYSNETINFO Info;
	memset(&Info, 0, sizeof(Info));
	uint *pValues[4] = { &Info.uIp, &Info.uMask, &Info.uGateway, &Info.uDns };
	char sWord[32];
	uint uCount = 0;

	while(NextWord(&sArguments, sWord, sizeof(sWord)))
	{
		if(uCount >= 4 || !Network::ParseIp(sWord, pValues[uCount]))
		{
			printf("Not an address: %s\n", sWord);
			return 1;
		}
		uCount++;
	}
	if(!Info.uIp)
	{
		printf("Usage: IPCONFIG /STATIC ip [mask [gateway [dns]]]\n");
		return 1;
	}
	if(!Info.uMask)
	{
		Info.uMask = 0x00FFFFFFul; //255.255.255.0
	}
	if(!Network::Configure(&Info))
	{
		printf("There is no network card.\n");
		return 1;
	}
	return Show();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ProgramMain(void)
{
	const char *sArguments = GetArguments();
	char sCommand[16];

	if(!NextWord(&sArguments, sCommand, sizeof(sCommand)))
	{
		return Show();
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
	if(!strcmpi(sCommand, "/STATIC"))
	{
		return SetStatic(sArguments);
	}

	printf("Usage: IPCONFIG [/RENEW | /STATIC ip [mask [gateway [dns]]]]\n");
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

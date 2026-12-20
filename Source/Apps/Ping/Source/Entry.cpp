////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PING_ENTRY_CPP_
#define _PING_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sends pings: "PING name [count]". Four by default, 0 goes on until CTRL+C.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PING_TIMEOUT	2000
#define PING_INTERVAL	1000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sName[256];
	uint uCount = 4;

	const char *sArguments = GetArguments();
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	uint uLength = 0;
	while(*sArguments && *sArguments != ' ' && uLength < sizeof(sName) - 1)
	{
		sName[uLength++] = *sArguments++;
	}
	sName[uLength] = '\0';
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	if(*sArguments)
	{
		uCount = atoi(sArguments);
	}
	if(!uLength)
	{
		printf("Usage: PING name [count], a count of 0 goes on until CTRL+C.\n");
		return 1;
	}

	Keyboard::KillCommand(false);
	uint uIp = 0;
	if(!Network::Resolve(sName, &uIp))
	{
		SYSNETINFO Info;
		if(!Network::GetInfo(&Info))
		{
			printf("There is no network card.\n");
		}
		else if(!Info.bConfigured)
		{
			printf("There is no address yet, see IPCONFIG.\n");
		}
		else{
			printf("Could not find %s.\n", sName);
		}
		return 1;
	}

	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(uIp, sIp);
	printf("\nPinging %s [%s] with 32 bytes of data:\n", sName, sIp);

	uint uSent = 0, uReceived = 0, uMin = 0xFFFFFFFFu, uMax = 0, uTotal = 0;
	for(uint uSequence = 1; (uCount == 0 || uSequence <= uCount) && !Keyboard::KillCommand(); uSequence++)
	{
		const uint uStart = GetTickCount();
		const uint uTime = Network::Ping(uIp, PING_TIMEOUT, uSequence);
		if(Keyboard::KillCommand())
		{
			break;
		}
		uSent++;
		if(uTime == NET_TIMEOUT || uTime == NET_ERROR)
		{
			printf("Request timed out.\n");
		}
		else{
			printf("Reply from %s: time%s%ums\n", sIp, uTime ? "=" : "<", uTime ? uTime : 1);
			uReceived++;
			uTotal += uTime;
			uMin = (uTime < uMin) ? uTime : uMin;
			uMax = (uTime > uMax) ? uTime : uMax;
		}

		//The next one a second after this one started.
		const uint uPassed = GetTickCount() - uStart;
		if((uCount == 0 || uSequence < uCount) && uPassed < PING_INTERVAL && !Sleep(PING_INTERVAL - uPassed))
		{
			break; //CTRL+C
		}
	}

	printf("\nPing statistics for %s:\n", sIp);
	printf("    Packets: Sent = %u, Received = %u, Lost = %u\n", uSent, uReceived, uSent - uReceived);
	if(uReceived)
	{
		printf("    Round trip: Minimum = %ums, Maximum = %ums, Average = %ums\n", uMin, uMax, uTotal / uReceived);
	}
	return uReceived ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

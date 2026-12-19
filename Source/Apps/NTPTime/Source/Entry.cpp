////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NTPTIME_ENTRY_CPP_
#define _NTPTIME_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Asks a time server for the time, over UDP with NTP: "NTPTIME [server]", pool.ntp.org by default. Shows it in UTC,
        next to the clock of this computer.

    The question is 48 bytes, with the version and mode in the first one. The answer has the time at which the server
        sent it at byte 40: seconds since 1900, big endian.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Program/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NTP_PORT			123
#define NTP_PACKET_SIZE		48
#define NTP_TO_UNIX			2208988800ul	//Seconds from 1900 to 1970.
#define NTP_TIMEOUT			3000
#define NTP_TRIES			3

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The date of a day number since 1970-01-01, without 64-bit numbers.
static void DaysToDate(uint uDays, uint *pYear, uint *pMonth, uint *pDay)
{
	const uint uEra = (uDays + 719468) / 146097;				//400-year periods since 0000-03-01.
	const uint uDayOfEra = uDays + 719468 - uEra * 146097;
	const uint uYearOfEra = (uDayOfEra - uDayOfEra / 1460 + uDayOfEra / 36524 - uDayOfEra / 146096) / 365;
	const uint uDayOfYear = uDayOfEra - (365 * uYearOfEra + uYearOfEra / 4 - uYearOfEra / 100);
	const uint uMonthIndex = (5 * uDayOfYear + 2) / 153;		//March is 0.
	*pDay = uDayOfYear - (153 * uMonthIndex + 2) / 5 + 1;
	*pMonth = (uMonthIndex < 10) ? uMonthIndex + 3 : uMonthIndex - 9;
	*pYear = uYearOfEra + uEra * 400 + (*pMonth <= 2 ? 1 : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ProgramMain(void)
{
	const char *sServer = GetArguments();
	while(*sServer == ' ')
	{
		sServer++;
	}
	if(!*sServer)
	{
		sServer = "pool.ntp.org";
	}

	Keyboard::KillCommand(false);
	uint uIp;
	if(!Network::Resolve(sServer, &uIp))
	{
		printf("Could not find %s.\n", sServer);
		return 1;
	}
	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(uIp, sIp);

	UdpSocket Socket;
	if(!Socket.Open(0))
	{
		printf("Could not open a UDP port.\n");
		return 1;
	}

	byte Packet[NTP_PACKET_SIZE];
	bool bAnswered = false;
	uint uRoundTrip = 0;
	for(uint uTry = 0; uTry < NTP_TRIES && !bAnswered && !Keyboard::KillCommand(); uTry++)
	{
		printf("Asking %s [%s]...\n", sServer, sIp);
		memset(Packet, 0, sizeof(Packet));
		Packet[0] = 0x1B; //No leap second warning, version 3, mode 3 (a client).
		const uint uStart = GetTickCount();
		if(Socket.Send(uIp, NTP_PORT, Packet, sizeof(Packet)) != sizeof(Packet))
		{
			continue;
		}

		//Other datagrams can come to this port, only an answer from the server counts.
		SYSNETPEER From;
		uint uBytes;
		while((uBytes = Socket.Receive(Packet, sizeof(Packet), NTP_TIMEOUT, &From)) != NET_TIMEOUT && uBytes != NET_ERROR)
		{
			if(From.uRemoteIp == uIp && From.uRemotePort == NTP_PORT && uBytes == NTP_PACKET_SIZE && (Packet[0] & 7) == 4)
			{
				bAnswered = true;
				uRoundTrip = GetTickCount() - uStart;
				break;
			}
		}
	}
	Socket.Close();

	if(!bAnswered)
	{
		printf("No answer.\n");
		return 1;
	}

	const uint uNtp = (Packet[40] << 24) | (Packet[41] << 16) | (Packet[42] << 8) | Packet[43];
	if(Packet[1] == 0 || uNtp < NTP_TO_UNIX) //Stratum 0 is a "kiss of death": the server refuses.
	{
		printf("The server did not give the time.\n");
		return 1;
	}
	const uint uUnix = uNtp - NTP_TO_UNIX;
	const uint uSeconds = uUnix % 86400;
	uint uYear, uMonth, uDay;
	DaysToDate(uUnix / 86400, &uYear, &uMonth, &uDay);

	printf("\nTime server : %u-%02u-%02u %02u:%02u:%02u UTC (stratum %u, %u ms round trip)\n", uYear, uMonth, uDay,
		uSeconds / 3600, (uSeconds / 60) % 60, uSeconds % 60, Packet[1], uRoundTrip);
	printf("This computer: ");
	PrintDate();
	printf(" ");
	PrintTime();
	printf("\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

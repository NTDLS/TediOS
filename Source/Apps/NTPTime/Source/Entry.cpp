////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NTPTIME_ENTRY_CPP_
#define _NTPTIME_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Asks a time server for the time, over UDP with NTP: "NTPTIME [server]". Without one, it is the server of
        AppData\NTPTime\Settings.yaml. Displays it in the time zone of System\Preferences.yaml, next to the clock of this
        system.

    The question is 48 bytes, with the version and mode in the first one. The answer has the time at which the server
        sent it at byte 40: seconds since 1900, big endian.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Data/Data.h"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NTP_PORT			123
#define NTP_PACKET_SIZE		48
#define NTP_TO_UNIX			2208988800u	//Seconds from 1900 to 1970.
#define NTP_TIMEOUT			3000
#define NTP_TRIES			3
#define DEFAULT_SERVER		"pool.ntp.org"
#define SERVER_SIZE			256

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Copies the server of the settings. False after displaying what is wrong in them.
static bool ReadServer(char *sOut, uint uSize)
{
	DataDocument Settings;
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("NTPTime", "Settings.yaml", sPath);
	if(!Settings.Load(sPath) && Settings.Error() != DATA_ERROR_FILE)
	{
		printf("%s, line %u: %s\n", sPath, Settings.ErrorLine(), Settings.ErrorText());
		return false;
	}
	const char *sServer = Settings.GetText("server", DEFAULT_SERVER);
	snprintf(sOut, uSize, "%s", *sServer ? sServer : DEFAULT_SERVER);
	return true;
}

static void PrintServerTime(uint uUnix)
{
	const Preferences Prefs;
	const int iOffset = Prefs.UtcOffset(uUnix);
	const uint uLocal = uUnix + iOffset * 60;
	SystemDate Date;
	DateOfDay(uLocal / 86400, &Date);
	const SystemTime Time = { (int)(uLocal / 3600 % 24), (int)(uLocal / 60 % 60), (int)(uLocal % 60) };

	char sDate[PREFERENCES_TEXT_SIZE];
	char sTime[PREFERENCES_TEXT_SIZE];
	Prefs.FormatDate(&Date, true, sDate, sizeof(sDate));
	Prefs.FormatTime(&Time, true, sTime, sizeof(sTime));
	printf("%s %s UTC", sDate, sTime);
	if(iOffset)
	{
		const int iMinutes = (iOffset < 0) ? -iOffset : iOffset;
		printf("%c%02d:%02d", (iOffset < 0) ? '-' : '+', iMinutes / 60, iMinutes % 60);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sSaved[SERVER_SIZE];
	const char *sServer = GetArguments();
	while(*sServer == ' ')
	{
		sServer++;
	}
	if(!*sServer)
	{
		if(!ReadServer(sSaved, sizeof(sSaved)))
		{
			return 1;
		}
		sServer = sSaved;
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

	printf("\nTime server  : ");
	PrintServerTime(uNtp - NTP_TO_UNIX);
	printf(" (stratum %u, %u ms round trip)\n", Packet[1], uRoundTrip);
	printf("This system: ");
	PrintDate();
	printf(" ");
	PrintTime();
	printf("\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

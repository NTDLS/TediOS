////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPHANDSHAKE_CPP_
#define _RDPSERV_RDPHANDSHAKE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpHandshake.h. The names in quotes are those of the documents MS-RDPBCGR and T.125.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RdpClipboard.h"
#include "RdpDevices.h"
#include "RdpHandshake.h"
#include "RdpSound.h"
#include "RdpWindowSize.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Messages of T.125, without the low two bits.
#define MCS_ERECT_DOMAIN		0x04
#define MCS_ATTACH_USER			0x28
#define MCS_JOIN_CHANNEL		0x38
#define MCS_SEND_DATA			0x64
#define MCS_CONNECT_INITIAL		0x7F65
#define MCS_CONNECT_RESPONSE	0x7F66
#define MCS_ATTACH_CONFIRM		0x2E
#define MCS_JOIN_CONFIRM		0x3E
#define MCS_FIRST_USER			1001

//Blocks of the client and the server.
#define BLOCK_CLIENT_CORE		0xC001
#define BLOCK_CLIENT_NET		0xC003
#define BLOCK_SERVER_CORE		0x0C01
#define BLOCK_SERVER_SECURITY	0x0C02
#define BLOCK_SERVER_NET		0x0C03
#define RDP_VERSION				0x00080004

#define CHANNEL_NAME			8			//Bytes
#define CHANNEL_SHOWS_PIECES	0x00200000	//"CHANNEL_OPTION_SHOW_PROTOCOL"
#define CORE_NAME				32			//Bytes
#define DEPTH_24				0x0001		//"supportedColorDepths"
#define DEPTH_32				0x0008
#define CLIENT_TELLS_ERRORS		0x0001		//"earlyCapabilityFlags"
#define CLIENT_WANTS_32			0x0002

#define SECURITY_INFO			0x0040		//The security header of a message.
#define SECURITY_LICENSE		0x0080
#define INFO_UNICODE			0x0010
#define INFO_COMPRESSION		0x0080
#define INFO_NO_SOUND			0x00080000
#define INFO_COMPRESSION_KIND	0x1E00		//0 is the oldest one, with a smaller memory.

#define MAX_MESSAGE				4096
#define ZONE_NAME				64			//Bytes

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Two bytes for each character. False if one of them is not ASCII: TediOS has no way to type those, or it is too long.
static bool ToAscii(RdpReader Text, char *sOut, uint uSize)
{
	uint uLength = 0;
	while(Text.Left() >= 2)
	{
		const uint uCharacter = Text.Word();
		if(!uCharacter)
		{
			break;
		}
		if(uCharacter < ' ' || uCharacter > '~' || uLength + 1 == uSize)
		{
			sOut[uLength] = '\0';
			return false;
		}
		sOut[uLength++] = (char)uCharacter;
	}
	sOut[uLength] = '\0';
	return true;
}

static uint Limit(uint uValue, uint uLowest, uint uHighest)
{
	return (uValue < uLowest) ? uLowest : (uValue > uHighest) ? uHighest : uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"Client Core Data"
static void ReadCore(RdpReader Core, RDPCLIENT *pOut)
{
	Core.Skip(4);
	pOut->uWidth = Limit(Core.Word(), RDP_MIN_SIZE, RDP_MAX_WIDTH);
	pOut->uHeight = Limit(Core.Word(), RDP_MIN_SIZE, RDP_MAX_HEIGHT);
	Core.Skip(12);
	ToAscii(Core.Part(CORE_NAME), pOut->sName, sizeof(pOut->sName));
	Core.Skip(84); //The keyboard. What follows is not there in very old clients, it is 0 then.
	const uint uDepth = Core.Word();
	const uint uDepths = Core.Word();
	const uint uFlags = Core.Word();
	pOut->uBits = ((uDepths & DEPTH_32) && (uFlags & CLIENT_WANTS_32)) ? 32 : ((uDepths & DEPTH_24) && uDepth >= 24) ? 24 : 16;
	pOut->bTellsErrors = (uFlags & CLIENT_TELLS_ERRORS) != 0;
}

//"Client Network Data", after the number of channels: a name and options for each.
static void ReadChannels(RdpReader Channels, RDPCLIENT *pOut)
{
	pOut->uClipboard = 0;
	pOut->uDynamic = 0;
	pOut->uSound = 0;
	pOut->uDevices = 0;
	for(uint uChannel = 0; uChannel < pOut->uChannels && Channels.Left() >= CHANNEL_NAME + 4; uChannel++)
	{
		const char *pName = (const char *)Channels.Bytes(CHANNEL_NAME);
		const uint uOptions = Channels.Dword();
		if(strncmp(pName, CLIPBOARD_CHANNEL, CHANNEL_NAME) == 0)
		{
			pOut->uClipboard = RDP_CHANNEL + 1 + uChannel;
			pOut->bShowClipboard = (uOptions & CHANNEL_SHOWS_PIECES) != 0;
		}
		else if(strncmp(pName, DYNAMIC_CHANNEL, CHANNEL_NAME) == 0)
		{
			pOut->uDynamic = RDP_CHANNEL + 1 + uChannel;
			pOut->bShowDynamic = (uOptions & CHANNEL_SHOWS_PIECES) != 0;
		}
		else if(strncmp(pName, SOUND_CHANNEL, CHANNEL_NAME) == 0)
		{
			pOut->uSound = RDP_CHANNEL + 1 + uChannel;
			pOut->bShowSound = (uOptions & CHANNEL_SHOWS_PIECES) != 0;
		}
		else if(strncmp(pName, DEVICES_CHANNEL, CHANNEL_NAME) == 0)
		{
			pOut->uDevices = RDP_CHANNEL + 1 + uChannel;
			pOut->bShowDevices = (uOptions & CHANNEL_SHOWS_PIECES) != 0;
		}
	}
}

//"MCS Connect Initial": three layers, and then blocks with what the client is.
static bool ReadConnect(RdpReader *pIn, RDPCLIENT *pOut)
{
	pIn->TagLength(MCS_CONNECT_INITIAL);
	pIn->Skip(pIn->TagLength(0x04));		//Domains, which RDP does not use.
	pIn->Skip(pIn->TagLength(0x04));
	pIn->Skip(pIn->TagLength(0x01));
	for(uint uParameters = 0; uParameters < 3; uParameters++)
	{
		pIn->Skip(pIn->TagLength(0x30));	//How many channels and users there could be.
	}
	RdpReader User = pIn->Part(pIn->TagLength(0x04));
	User.Skip(7);							//"Generic Conference Control"
	(void)User.PackedLength();
	User.Skip(8);
	const byte *pKey = User.Bytes(4);
	if(pIn->Failed() || !pKey || memcmp((void *)pKey, (void *)"Duca", 4) != 0)
	{
		return false;
	}
	(void)User.PackedLength();

	bool bCore = false;
	while(User.Left() >= 4)
	{
		const uint uType = User.Word();
		const uint uLength = User.Word();
		if(uLength < 4)
		{
			return false;
		}
		RdpReader Block = User.Part(uLength - 4);
		if(uType == BLOCK_CLIENT_CORE)
		{
			ReadCore(Block, pOut);
			bCore = true;
		}
		else if(uType == BLOCK_CLIENT_NET)
		{
			pOut->uChannels = Limit(Block.Dword(), 0, RDP_MAX_CHANNELS);
			ReadChannels(Block, pOut);
		}
	}
	return bCore && !User.Failed();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"MCS Connect Response": the same layers, with the numbers of the channels.
static bool SendConnect(RdpTransport *pTransport, const RDPCLIENT *pClient)
{
	byte Blocks[256];
	RdpWriter Data(Blocks, sizeof(Blocks));
	Data.Word(BLOCK_SERVER_CORE);
	Data.Word(16);
	Data.Dword(RDP_VERSION);
	Data.Dword(pTransport->Protocols());
	Data.Dword(0);
	Data.Word(BLOCK_SERVER_SECURITY);		//TLS does the encryption.
	Data.Word(12);
	Data.Dword(0);
	Data.Dword(0);
	Data.Word(BLOCK_SERVER_NET);
	Data.Word(8 + (pClient->uChannels + 1) / 2 * 4);
	Data.Word(RDP_CHANNEL);
	Data.Word(pClient->uChannels);
	for(uint uChannel = 0; uChannel < pClient->uChannels; uChannel++)
	{
		Data.Word(RDP_CHANNEL + 1 + uChannel);
	}
	Data.Zeros((pClient->uChannels % 2) * 2);

	static const byte uParameters[] = { 0x0A, 1, 0, 0x02, 1, 0,		//It worked.
		0x30, 0x1A, 2, 1, 34, 2, 1, 3, 2, 1, 0, 2, 1, 1, 2, 1, 0, 2, 1, 1, 2, 3, 0, 0xFF, 0xF8, 2, 1, 2 };
	static const byte uConference[] = { 0x00, 0x05, 0x00, 0x14, 0x7C, 0x00, 0x01 };
	static const byte uCreated[] = { 0x14, 0x76, 0x0A, 0x01, 0x01, 0x00, 0x01, 0xC0, 0x00, 'M', 'c', 'D', 'n' };
	const uint uInner = sizeof(uCreated) + 2 + Data.Length();
	const uint uUser = sizeof(uConference) + 2 + uInner;

	byte Message[512];
	RdpWriter Writer(Message, sizeof(Message));
	RdpTransport::Begin(&Writer);
	Writer.BigWord(MCS_CONNECT_RESPONSE);
	Writer.Byte(0x82);
	Writer.BigWord(sizeof(uParameters) + 4 + uUser);
	Writer.Bytes(uParameters, sizeof(uParameters));
	Writer.Byte(0x04);
	Writer.Byte(0x82);
	Writer.BigWord(uUser);
	Writer.Bytes(uConference, sizeof(uConference));
	Writer.BigWord(0x8000 | uInner);
	Writer.Bytes(uCreated, sizeof(uCreated));
	Writer.BigWord(0x8000 | Data.Length());
	Writer.Bytes(Data.Data(), Data.Length());
	RdpTransport::End(&Writer);
	return !Data.Failed() && pTransport->Send(&Writer);
}

//"Attach User Confirm", and "Channel Join Confirm" with a channel.
static bool SendConfirm(RdpTransport *pTransport, uint uKind, uint uUser, uint uChannel)
{
	byte Message[32];
	RdpWriter Writer(Message, sizeof(Message));
	RdpTransport::Begin(&Writer);
	Writer.Byte(uKind);
	Writer.Byte(0); //It worked.
	Writer.BigWord(uUser - MCS_FIRST_USER);
	if(uKind == MCS_JOIN_CONFIRM)
	{
		Writer.BigWord(uChannel);
		Writer.BigWord(uChannel);
	}
	RdpTransport::End(&Writer);
	return pTransport->Send(&Writer);
}

//"TS_TIME_ZONE_INFORMATION". An old client does not have it, then all is 0: UTC.
static void ReadZone(RdpReader *pIn, RDPTIMEZONE *pOut)
{
	pOut->iBias = (int)pIn->Dword();
	pIn->Skip(ZONE_NAME);
	for(uint uWord = 0; uWord < ZONE_DATE_WORDS; uWord++)
	{
		pOut->Standard[uWord] = (ushort)pIn->Word();
	}
	pOut->iStandardBias = (int)pIn->Dword();
	pIn->Skip(ZONE_NAME);
	for(uint uWord = 0; uWord < ZONE_DATE_WORDS; uWord++)
	{
		pOut->Daylight[uWord] = (ushort)pIn->Word();
	}
	pOut->iDaylightBias = (int)pIn->Dword();
	const int iMost = 24 * 60;
	if(pIn->Failed() || pOut->iBias < -iMost || pOut->iBias > iMost || pOut->iStandardBias < -iMost || pOut->iStandardBias > iMost
		|| pOut->iDaylightBias < -iMost || pOut->iDaylightBias > iMost)
	{
		memset(pOut, 0, sizeof(*pOut));
	}
}

//"Client Info": who logs in. Texts are Unicode in every client since Windows 2000.
static bool ReadInfo(RdpReader *pIn, RDPCLIENT *pOut)
{
	if(!(pIn->Word() & SECURITY_INFO))
	{
		return false;
	}
	pIn->Skip(2);
	pIn->Skip(4);
	const uint uFlags = pIn->Dword();
	const uint uDomain = pIn->Word();
	const uint uUser = pIn->Word();
	const uint uPassword = pIn->Word();
	const uint uRun = pIn->Word();		//What to run, and where. Only the shell or the desktop runs here.
	const uint uWhere = pIn->Word();
	pIn->Skip(uDomain + 2);		//Each text also has a null, which its length leaves out.
	pIn->Skip(uUser + 2);
	RdpReader Password = pIn->Part(uPassword);
	if(pIn->Failed() || !(uFlags & INFO_UNICODE))
	{
		return false;
	}
	pOut->bBulk = (uFlags & INFO_COMPRESSION) && (uFlags & INFO_COMPRESSION_KIND);
	pOut->uSound = (uFlags & INFO_NO_SOUND) ? 0 : pOut->uSound;
	pOut->bPassword = uPassword > 0;
	if(!ToAscii(Password, pOut->sPassword, sizeof(pOut->sPassword)))
	{
		pOut->sPassword[0] = '\0'; //It can not be the right one.
	}
	pIn->Skip(2 + uRun + 2 + uWhere + 2);
	pIn->Skip(2);
	pIn->Skip(pIn->Word());		//The address of the client, and its directory.
	pIn->Skip(pIn->Word());
	ReadZone(pIn, &pOut->Zone);
	return true;
}

//Windows can ask for a license. This says that there is no need for one.
static bool SendLicense(RdpTransport *pTransport)
{
	byte Message[64];
	RdpWriter Writer(Message, sizeof(Message));
	RdpTransport::BeginData(&Writer, RDP_CHANNEL);
	Writer.Word(SECURITY_LICENSE);
	Writer.Word(0);
	Writer.Byte(0xFF);	//"ERROR_ALERT"
	Writer.Byte(3);
	Writer.Word(16);
	Writer.Dword(7);	//"STATUS_VALID_CLIENT"
	Writer.Dword(2);	//"ST_NO_TRANSITION"
	Writer.Word(4);
	Writer.Word(0);
	RdpTransport::EndData(&Writer);
	return pTransport->Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RdpHandshake::Run(RdpTransport *pTransport, RDPCLIENT *pOut, uint uTimeout, const char **psError)
{
	const uint uStarted = GetTickCount();
	bool bConnected = false;
	memset(pOut, 0, sizeof(*pOut));
	*psError = "";
	for(;;)
	{
		RdpReader Reader;
		byte uFirst;
		const uint uPassed = GetTickCount() - uStarted;
		const uint uResult = pTransport->Receive(&Reader, &uFirst, (uPassed < uTimeout) ? uTimeout - uPassed : 0);
		if(uResult == RDP_CLOSED)
		{
			return false;
		}
		if(uResult != RDP_PACKET)
		{
			*psError = (uResult == RDP_NOTHING) ? "It stopped answering." : "It sent something that does not belong there.";
			return false;
		}
		if(!bConnected)
		{
			bConnected = ReadConnect(&Reader, pOut);
			pOut->uUser = RDP_CHANNEL + 1 + pOut->uChannels;
			if(!bConnected)
			{
				*psError = "Its first message can not be read.";
				return false;
			}
			if(!SendConnect(pTransport, pOut))
			{
				return false;
			}
			continue;
		}

		const uint uKind = Reader.Byte() & 0xFC;
		bool bSent = true;
		if(uKind == MCS_ATTACH_USER)
		{
			bSent = SendConfirm(pTransport, MCS_ATTACH_CONFIRM, pOut->uUser, 0);
		}
		else if(uKind == MCS_JOIN_CHANNEL)
		{
			Reader.Skip(2);
			bSent = SendConfirm(pTransport, MCS_JOIN_CONFIRM, pOut->uUser, Reader.BigWord());
		}
		else if(uKind == MCS_SEND_DATA)
		{
			Reader.Skip(5);
			(void)Reader.PackedLength();
			if(!ReadInfo(&Reader, pOut))
			{
				*psError = "What it says about the user can not be read.";
				return false;
			}
			return SendLicense(pTransport);
		}
		else if(uKind != MCS_ERECT_DOMAIN)
		{
			*psError = "It sent something that does not belong there.";
			return false;
		}
		if(!bSent)
		{
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Each capability starts with its number and its length.
static void Capability(RdpWriter *pWriter, uint uNumber, uint uLength)
{
	pWriter->Word(uNumber);
	pWriter->Word(uLength);
}

bool RdpHandshake::SendCapabilities(RdpTransport *pTransport, const RDPCLIENT *pClient)
{
	byte Sets[512];
	RdpWriter Data(Sets, sizeof(Sets));
	Capability(&Data, 1, 24);		//"General"
	Data.Word(1);
	Data.Word(3);
	Data.Word(0x0200);
	Data.Word(0);
	Data.Word(0);
	Data.Word(0x0405);				//Fast packets for the picture, long names, no extra header for compressed pictures.
	Data.Zeros(6);
	Data.Byte(1);					//It can ask for a part of the picture again, and say that nobody looks at it.
	Data.Byte(1);

	Capability(&Data, 2, 28);		//"Bitmap"
	Data.Word(pClient->uBits);
	Data.Word(1);
	Data.Word(1);
	Data.Word(1);
	Data.Word(pClient->uWidth);
	Data.Word(pClient->uHeight);
	Data.Word(0);
	Data.Word(1);
	Data.Word(1);
	Data.Byte(0);
	Data.Byte(0x08);				//Pictures without the fourth byte of a pixel.
	Data.Word(1);
	Data.Word(0);

	Capability(&Data, 3, 88);		//"Order": lines and texts to draw by itself, which are not used.
	Data.Zeros(20);
	Data.Word(1);
	Data.Word(20);
	Data.Word(0);
	Data.Word(1);
	Data.Word(0);
	Data.Word(0x0022);
	Data.Zeros(32);
	Data.Word(0);
	Data.Word(0);
	Data.Dword(0);
	Data.Dword(480 * 480);
	Data.Zeros(8);

	Capability(&Data, 8, 10);		//"Pointer"
	Data.Word(1);
	Data.Word(25);
	Data.Word(25);

	Capability(&Data, 9, 8);		//"Share"
	Data.Word(RDP_SERVER_USER);
	Data.Word(0);

	Capability(&Data, 13, 88);		//"Input": keys by their number or as Unicode, all buttons of a mouse, fast packets.
	Data.Word(0x0035);
	Data.Zeros(82);

	Capability(&Data, 20, 12);		//"Virtual Channel"
	Data.Dword(0);
	Data.Dword(1600);
	const uint uSets = 7;

	byte Message[MAX_MESSAGE];
	RdpWriter Writer(Message, sizeof(Message));
	RdpTransport::BeginData(&Writer, RDP_CHANNEL);
	const uint uStart = Writer.Length();
	Writer.Word(0);
	Writer.Word(0x11);				//"Demand Active"
	Writer.Word(RDP_SERVER_USER);
	Writer.Dword(RDP_SHARE);
	Writer.Word(4);
	Writer.Word(4 + Data.Length());
	Writer.Text("RDP");
	Writer.Byte(0);
	Writer.Word(uSets);
	Writer.Word(0);
	Writer.Bytes(Data.Data(), Data.Length());
	Writer.Dword(0);
	Writer.SetWord(uStart, Writer.Length() - uStart);
	RdpTransport::EndData(&Writer);
	return !Data.Failed() && pTransport->Send(&Writer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

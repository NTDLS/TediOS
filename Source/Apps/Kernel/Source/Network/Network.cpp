////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETWORK_CPP_
#define _NETWORK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network stack, except TCP (TCP.cpp): Ethernet, ARP, IPv4, ICMP (ping), UDP, DHCP and DNS. See Network.h.

    Simplifications: no IP fragments (they are dropped, and sent packets have "don't fragment"), no routing table (one
        gateway), and one ping and one DNS question at a time, which is all that one process can ask for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"

#include "../../../../Common/IpAddress.h"
#include "../../../../Common/NetworkSettings.h"

#include "../Core/IRQ.H"
#include "../Core/IoApic.h"
#include "../Core/Loader.H"
#include "../Core/Locks.h"
#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/FileManager.h"

#include "Network.h"
#include "NetStack.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ARP_ENTRIES			16
#define ARP_LIFETIME		600000	//Forget addresses after 10 minutes, in case a system got a new card or address.

#define DHCP_SERVER_PORT	67
#define DHCP_CLIENT_PORT	68
#define DHCP_DISCOVER		1
#define DHCP_OFFER			2
#define DHCP_REQUEST		3
#define DHCP_ACK			5
#define DHCP_NAK			6
#define DHCP_MAGIC			0x63825363u
#define DHCP_RETRY			3000
#define DHCP_MAX_LEASE		604800	//Seconds. Longer leases are renewed after half a week anyway.

#define DNS_PORT			53
#define DNS_NO_SUCH_NAME	3

typedef struct _tag_Arp_Entry {
	uint uIp;
	byte uMac[6];
	uint uTime;
} ARPENTRY;

typedef struct _tag_DHCP_Packet {
	byte uOperation;
	byte uHardware;
	byte uHardwareSize;
	byte uHops;
	uint uTransaction;
	ushort uSeconds;
	ushort uFlags;
	uint uClientIp;
	uint uYourIp;
	uint uServerIp;
	uint uRelayIp;
	byte uClientMac[16];
	byte sServerName[64];
	byte sBootFile[128];
	uint uMagic;
	byte uOptions[64];
} PACKED DHCPPACKET;

typedef struct _tag_DNS_Header {
	ushort uId;
	ushort uFlags;
	ushort uQuestions;
	ushort uAnswers;
	ushort uAuthorities;
	ushort uAdditional;
} PACKED DNSHEADER;

enum {
	DHCPSTATE_OFF,			//Static address.
	DHCPSTATE_DISCOVER,		//Looking for a server.
	DHCPSTATE_REQUEST,		//Asked for the offered address.
	DHCPSTATE_BOUND
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NetStack::uIp;
uint NetStack::uMask;
uint NetStack::uGateway;
uint NetStack::uDns[NET_DNS_SERVERS];

MUTEX gNetworkLock;
MUTEX gNetQuestionLock;

static NETDEVICE gDevice;
static bool gHaveDevice;
static THREAD *gThread;
static WAITQUEUE gWake;				//For the network thread: the card interrupted.
static WAITQUEUE gEvent;			//For the system calls: the network thread handled something.
static volatile uint gInterrupts;
static bool gPolling;				//The card has no interrupt, or it never came.
static uint gLastTimers;
static uint gFramesIn;
static uint gFramesOut;
static ushort gIpId;

static byte gRxFrame[ETH_MAX_FRAME + 2];
static byte gTxFrame[ETH_MAX_FRAME + 2];
static byte gArpFrame[ETH_MIN_FRAME];
static ARPENTRY gArp[ARP_ENTRIES];

static uint gDhcpState;
static uint gDhcpTransaction;
static uint gDhcpTime;
static uint gDhcpOffer;
static uint gDhcpServer;
static uint gDhcpLease;
static bool gOwnDns;				//uDns was set, DHCP does not change it.
static char gSettingsError[160];

static ushort gPingSequence;
static bool gPingReplied;
static uint gPingTime;

static ushort gDnsId;
static ushort gDnsPort;
static bool gDnsDone;
static bool gDnsFailed;				//The server could not find it out, another one may.
static uint gDnsServer;				//Who was asked.
static uint gDnsResult;

static const byte gBroadcastMac[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

#define PING_ID		0x7ED1

//Packets of this system to itself do not go to the card: they wait here until the network thread takes them. More than
//	fit are lost, like on any network.
#define LOOP_FRAMES	64
static byte *gLoopFrames;			//LOOP_FRAMES of ETH_MAX_FRAME, made when they are needed the first time.
static uint gLoopBytes[LOOP_FRAMES];
static uint gLoopFirst;
static uint gLoopCount;

using namespace NetStack;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NetStack::Now(void)
{
	return GetTickCount();
}

byte *NetStack::TxFrame(void)
{
	return gTxFrame;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NetStack::ChecksumAdd(uint uSum, const void *pData, uint uBytes)
{
	const byte *pByte = (const byte *)pData;
	for(; uBytes > 1; uBytes -= 2, pByte += 2)
	{
		uSum += ((uint)pByte[0] << 8) | pByte[1];
	}
	if(uBytes)
	{
		uSum += (uint)pByte[0] << 8;
	}
	return uSum;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns it in the order of a packet.
ushort NetStack::ChecksumEnd(uint uSum)
{
	while(uSum >> 16)
	{
		uSum = (uSum & 0xFFFF) + (uSum >> 16);
	}
	return Swap16((ushort)~uSum);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FormatIp(char *sOut, uint uAddress)
{
	snprintf(sOut, 16, "%u.%u.%u.%u", uAddress & 0xFF, (uAddress >> 8) & 0xFF, (uAddress >> 16) & 0xFF, uAddress >> 24);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SendFrame(byte *pFrame, const byte *pTo, ushort uType, uint uBytes)
{
	ETHHEADER *pEth = (ETHHEADER *)pFrame;
	memcpy(pEth->uTo, pTo, 6);
	memcpy(pEth->uFrom, gDevice.uMac, 6);
	pEth->uType = Swap16(uType);
	if(gDevice.Send(pFrame, uBytes))
	{
		gFramesOut++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//ARP: which MAC address belongs to an IP address in the local network.

static ARPENTRY *FindArp(uint uAddress)
{
	for(uint uEntry = 0; uEntry < ARP_ENTRIES; uEntry++)
	{
		if(gArp[uEntry].uIp == uAddress && uAddress && Now() - gArp[uEntry].uTime < ARP_LIFETIME)
		{
			return &gArp[uEntry];
		}
	}
	return NULL;
}

static void LearnArp(uint uAddress, const byte *pMac)
{
	if(!uAddress || uAddress == IP_BROADCAST || (pMac[0] & 1))
	{
		return;
	}

	ARPENTRY *pEntry = NULL;
	for(uint uEntry = 0; uEntry < ARP_ENTRIES && !pEntry; uEntry++)
	{
		if(gArp[uEntry].uIp == uAddress)
		{
			pEntry = &gArp[uEntry];
		}
	}
	for(uint uEntry = 0; uEntry < ARP_ENTRIES && !pEntry; uEntry++)
	{
		if(!gArp[uEntry].uIp || Now() - gArp[uEntry].uTime >= ARP_LIFETIME)
		{
			pEntry = &gArp[uEntry];
		}
	}
	if(!pEntry) //Full: replace the oldest.
	{
		pEntry = &gArp[0];
		for(uint uEntry = 1; uEntry < ARP_ENTRIES; uEntry++)
		{
			if(Now() - gArp[uEntry].uTime > Now() - pEntry->uTime)
			{
				pEntry = &gArp[uEntry];
			}
		}
	}
	pEntry->uIp = uAddress;
	memcpy(pEntry->uMac, pMac, 6);
	pEntry->uTime = Now();
}

static void SendArp(ushort uOperation, const byte *pToMac, uint uToIp)
{
	memset(gArpFrame, 0, sizeof(gArpFrame));
	ARPPACKET *pArp = (ARPPACKET *)(gArpFrame + sizeof(ETHHEADER));
	pArp->uHardware = Swap16(1);
	pArp->uProtocol = Swap16(ETHERTYPE_IP);
	pArp->uHardwareSize = 6;
	pArp->uProtocolSize = 4;
	pArp->uOperation = Swap16(uOperation);
	memcpy(pArp->uSenderMac, gDevice.uMac, 6);
	pArp->uSenderIp = uIp;
	memcpy(pArp->uTargetMac, (uOperation == 1) ? (const byte *)"\0\0\0\0\0\0" : pToMac, 6);
	pArp->uTargetIp = uToIp;
	SendFrame(gArpFrame, pToMac, ETHERTYPE_ARP, ETH_MIN_FRAME);
}

static void ReceiveArp(const byte *pData, uint uBytes)
{
	const ARPPACKET *pArp = (const ARPPACKET *)pData;
	if(uBytes < sizeof(ARPPACKET) || pArp->uHardware != Swap16(1) || pArp->uProtocol != Swap16(ETHERTYPE_IP)
		|| pArp->uHardwareSize != 6 || pArp->uProtocolSize != 4)
	{
		return;
	}

	const ushort uOperation = Swap16(pArp->uOperation);
	if(uOperation == 1 && uIp && pArp->uTargetIp == uIp)
	{
		LearnArp(pArp->uSenderIp, pArp->uSenderMac); //It will talk to us, so we will answer it.
		SendArp(2, pArp->uSenderMac, pArp->uSenderIp);
	}
	else if(uOperation == 2 || FindArp(pArp->uSenderIp))
	{
		LearnArp(pArp->uSenderIp, pArp->uSenderMac);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsBroadcast(uint uAddress)
{
	return uAddress == IP_BROADCAST || (uMask && uAddress == (uIp | ~uMask));
}

static bool IsLocal(uint uAddress)
{
	return uMask && !((uAddress ^ uIp) & uMask);
}

//The system that gets the packet: the destination in the local network, else the gateway. 0 if there is none.
static uint NextHop(uint uAddress)
{
	return IsLocal(uAddress) ? uAddress : uGateway;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts a frame for this system itself in the queue.
static bool SendToSelf(const byte *pFrame, uint uBytes)
{
	if(!gLoopFrames)
	{
		gLoopFrames = (byte *)malloc(LOOP_FRAMES * ETH_MAX_FRAME);
	}
	if(!gLoopFrames || gLoopCount == LOOP_FRAMES || uBytes > ETH_MAX_FRAME)
	{
		return false;
	}
	const uint uFrame = (gLoopFirst + gLoopCount) % LOOP_FRAMES;
	memcpy(gLoopFrames + uFrame * ETH_MAX_FRAME, pFrame, uBytes);
	gLoopBytes[uFrame] = uBytes;
	gLoopCount++;
	Scheduler::WakeAll(&gWake);
	return true;
}

//The next frame of the queue. 0 if there is none.
static uint ReceiveFromSelf(byte *pOut)
{
	if(!gLoopCount)
	{
		return 0;
	}
	const uint uBytes = gLoopBytes[gLoopFirst];
	memcpy(pOut, gLoopFrames + gLoopFirst * ETH_MAX_FRAME, uBytes);
	gLoopFirst = (gLoopFirst + 1) % LOOP_FRAMES;
	gLoopCount--;
	return uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::SendIp(byte *pFrame, uint uTo, byte uProtocol, uint uDataBytes)
{
	const byte *pMac = gBroadcastMac;
	const bool bToSelf = uIp && uTo == uIp;
	if(!bToSelf && !IsBroadcast(uTo))
	{
		const uint uHop = NextHop(uTo);
		const ARPENTRY *pEntry = FindArp(uHop);
		if(!pEntry)
		{
			if(uHop)
			{
				SendArp(1, gBroadcastMac, uHop);
			}
			return false;
		}
		pMac = pEntry->uMac;
	}

	IPHEADER *pIp = (IPHEADER *)(pFrame + sizeof(ETHHEADER));
	pIp->uVersionLength = 0x45;
	pIp->uService = 0;
	pIp->uTotalLength = Swap16(sizeof(IPHEADER) + uDataBytes);
	pIp->uId = Swap16(gIpId++);
	pIp->uFragment = Swap16(0x4000); //Don't fragment.
	pIp->uTtl = 64;
	pIp->uProtocol = uProtocol;
	pIp->uChecksum = 0;
	pIp->uFrom = uIp;
	pIp->uTo = uTo;
	pIp->uChecksum = ChecksumEnd(ChecksumAdd(0, pIp, sizeof(IPHEADER)));

	if(bToSelf)
	{
		ETHHEADER *pEth = (ETHHEADER *)pFrame;
		memcpy(pEth->uTo, gDevice.uMac, 6);
		memcpy(pEth->uFrom, gDevice.uMac, 6);
		pEth->uType = Swap16(ETHERTYPE_IP);
		return SendToSelf(pFrame, IP_DATA_OFFSET + uDataBytes);
	}
	SendFrame(pFrame, pMac, ETHERTYPE_IP, IP_DATA_OFFSET + uDataBytes);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::Resolve(uint uAddress, uint uTimeout)
{
	if(IsBroadcast(uAddress) || (uIp && uAddress == uIp))
	{
		return true;
	}
	const uint uHop = NextHop(uAddress);
	if(!uHop)
	{
		return false;
	}

	const uint uStart = Now();
	uint uAsked = 0;
	for(uint uTry = 0; ; uTry++)
	{
		if(FindArp(uHop))
		{
			return true;
		}
		if(uTry == 0 || Now() - uAsked >= 1000)
		{
			SendArp(1, gBroadcastMac, uHop);
			uAsked = Now();
		}
		if(!WaitPoll(uStart, uTimeout))
		{
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//ICMP: answers pings, and receives the answers to ours.

static void ReceiveIcmp(const IPHEADER *pIp, const byte *pData, uint uBytes)
{
	if(uBytes < sizeof(ICMPHEADER) || ChecksumEnd(ChecksumAdd(0, pData, uBytes)) != 0)
	{
		return;
	}
	const ICMPHEADER *pIcmp = (const ICMPHEADER *)pData;

	if(pIcmp->uType == 8 && pIcmp->uCode == 0 && pIp->uTo == uIp && uBytes <= IP_MAX_DATA)
	{
		byte *pReply = gTxFrame + IP_DATA_OFFSET;
		memcpy(pReply, pData, uBytes);
		ICMPHEADER *pHeader = (ICMPHEADER *)pReply;
		pHeader->uType = 0;
		pHeader->uChecksum = 0;
		pHeader->uChecksum = ChecksumEnd(ChecksumAdd(0, pReply, uBytes));
		SendIp(gTxFrame, pIp->uFrom, IPPROTO_ICMP, uBytes);
	}
	else if(pIcmp->uType == 0 && pIcmp->uId == Swap16(PING_ID) && pIcmp->uSequence == Swap16(gPingSequence) && !gPingReplied)
	{
		gPingReplied = true;
		gPingTime = GetTickCount();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::SendUdp(uint uTo, ushort uFromPort, ushort uToPort, uint uBytes)
{
	UDPHEADER *pUdp = (UDPHEADER *)(gTxFrame + IP_DATA_OFFSET);
	const uint uLength = sizeof(UDPHEADER) + uBytes;
	pUdp->uFromPort = Swap16(uFromPort);
	pUdp->uToPort = Swap16(uToPort);
	pUdp->uLength = Swap16(uLength);
	pUdp->uChecksum = 0;

	uint uSum = ChecksumAdd(0, &uIp, 4);
	uSum = ChecksumAdd(uSum, &uTo, 4);
	uSum += IPPROTO_UDP + uLength;
	const ushort uChecksum = ChecksumEnd(ChecksumAdd(uSum, pUdp, uLength));
	pUdp->uChecksum = uChecksum ? uChecksum : 0xFFFF; //0 means "no checksum".

	return SendIp(gTxFrame, uTo, IPPROTO_UDP, uLength);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//DHCP: gets an address, the mask, the gateway and the DNS server.

static void SendDhcp(byte uType)
{
	DHCPPACKET *pDhcp = (DHCPPACKET *)(gTxFrame + IP_DATA_OFFSET + sizeof(UDPHEADER));
	memset(pDhcp, 0, sizeof(DHCPPACKET));
	pDhcp->uOperation = 1;
	pDhcp->uHardware = 1;
	pDhcp->uHardwareSize = 6;
	pDhcp->uTransaction = gDhcpTransaction;
	pDhcp->uFlags = Swap16(0x8000); //Answer with broadcasts, we can not receive anything else without an address.
	memcpy(pDhcp->uClientMac, gDevice.uMac, 6);
	pDhcp->uMagic = Swap32(DHCP_MAGIC);

	byte *pOption = pDhcp->uOptions;
	*pOption++ = 53; *pOption++ = 1; *pOption++ = uType;
	if(uType == DHCP_REQUEST)
	{
		*pOption++ = 50; *pOption++ = 4; memcpy(pOption, &gDhcpOffer, 4); pOption += 4;
		if(gDhcpServer)
		{
			*pOption++ = 54; *pOption++ = 4; memcpy(pOption, &gDhcpServer, 4); pOption += 4;
		}
	}
	*pOption++ = 55; *pOption++ = 3; *pOption++ = 1; *pOption++ = 3; *pOption++ = 6; //Mask, gateway and DNS.
	*pOption++ = 12; *pOption++ = 6; memcpy(pOption, "TediOS", 6); pOption += 6; //Our name.
	*pOption++ = 255;

	const uint uSavedIp = uIp;
	uIp = 0; //DHCP always comes from 0.0.0.0, also when it renews.
	SendUdp(IP_BROADCAST, DHCP_CLIENT_PORT, DHCP_SERVER_PORT, sizeof(DHCPPACKET));
	uIp = uSavedIp;
	gDhcpTime = Now();
}

static void StartDhcp(void)
{
	gDhcpTransaction = (GetTickCount() * 2654435761u) ^ ((uint)gDevice.uMac[5] << 24);
	gDhcpState = DHCPSTATE_DISCOVER;
	gDhcpServer = 0;
	SendDhcp(DHCP_DISCOVER);
}

static void ReceiveDhcp(const byte *pData, uint uBytes)
{
	const DHCPPACKET *pDhcp = (const DHCPPACKET *)pData;
	const uint uFixed = sizeof(DHCPPACKET) - sizeof(pDhcp->uOptions);
	if(uBytes < uFixed || pDhcp->uOperation != 2 || pDhcp->uTransaction != gDhcpTransaction
		|| pDhcp->uMagic != Swap32(DHCP_MAGIC) || memcmp((void *)pDhcp->uClientMac, gDevice.uMac, 6))
	{
		return;
	}

	byte uType = 0;
	uint uNewMask = 0, uRouter = 0, uServer = 0, uLease = 0;
	uint uNameServers[NET_DNS_SERVERS];
	memset(uNameServers, 0, sizeof(uNameServers));
	const byte *pOption = pData + uFixed;
	const byte *pEnd = pData + uBytes;
	while(pOption < pEnd && *pOption != 255)
	{
		if(*pOption == 0)
		{
			pOption++;
			continue;
		}
		if(pOption + 2 > pEnd || pOption + 2 + pOption[1] > pEnd)
		{
			break;
		}
		const byte uLength = pOption[1];
		const byte *pValue = pOption + 2;
		switch(pOption[0])
		{
			case 53: if(uLength >= 1) uType = pValue[0]; break;
			case 1:  if(uLength >= 4) memcpy(&uNewMask, pValue, 4); break;
			case 3:  if(uLength >= 4) memcpy(&uRouter, pValue, 4); break;
			case 6:  memcpy(uNameServers, pValue, (uLength < sizeof(uNameServers)) ? uLength & ~3u : sizeof(uNameServers)); break;
			case 54: if(uLength >= 4) memcpy(&uServer, pValue, 4); break;
			case 51: if(uLength >= 4) { memcpy(&uLease, pValue, 4); uLease = Swap32(uLease); } break;
		}
		pOption += 2 + uLength;
	}

	if(uType == DHCP_OFFER && gDhcpState == DHCPSTATE_DISCOVER)
	{
		gDhcpOffer = pDhcp->uYourIp;
		gDhcpServer = uServer;
		gDhcpState = DHCPSTATE_REQUEST;
		SendDhcp(DHCP_REQUEST);
	}
	else if(uType == DHCP_ACK && gDhcpState == DHCPSTATE_REQUEST)
	{
		const bool bChanged = (uIp != pDhcp->uYourIp);
		uIp = pDhcp->uYourIp;
		uMask = uNewMask ? uNewMask : 0x00FFFFFFu;
		uGateway = uRouter;
		if(!gOwnDns)
		{
			memcpy(uDns, uNameServers, sizeof(uNameServers));
		}
		gDhcpLease = (uLease && uLease < DHCP_MAX_LEASE) ? uLease : DHCP_MAX_LEASE;
		gDhcpState = DHCPSTATE_BOUND;
		gDhcpTime = Now();
		if(bChanged)
		{
			char sIp[16], sGateway[16];
			FormatIp(sIp, uIp);
			FormatIp(sGateway, uGateway);
			Serial->Log("Network: DHCP gave %s, gateway %s", sIp, sGateway);
		}
	}
	else if(uType == DHCP_NAK && gDhcpState == DHCPSTATE_REQUEST)
	{
		uIp = 0;
		StartDhcp();
	}
}

static void DhcpTimers(void)
{
	if((gDhcpState == DHCPSTATE_DISCOVER || gDhcpState == DHCPSTATE_REQUEST) && Now() - gDhcpTime >= DHCP_RETRY)
	{
		if(uIp && gDhcpState == DHCPSTATE_REQUEST && Now() - gDhcpTime < 30000)
		{
			SendDhcp(DHCP_REQUEST); //Renewing, the address works meanwhile.
		}
		else{
			StartDhcp();
		}
	}
	else if(gDhcpState == DHCPSTATE_BOUND && (Now() - gDhcpTime) / 1000 >= gDhcpLease / 2)
	{
		gDhcpOffer = uIp;
		gDhcpState = DHCPSTATE_REQUEST;
		SendDhcp(DHCP_REQUEST);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//DNS: the address of a name.

static const byte *SkipName(const byte *pName, const byte *pEnd)
{
	while(pName < pEnd)
	{
		if(*pName == 0)
		{
			return pName + 1;
		}
		if((*pName & 0xC0) == 0xC0)
		{
			return pName + 2; //A pointer to the rest of the name, elsewhere in the packet.
		}
		pName += *pName + 1;
	}
	return NULL;
}

static void ReceiveDns(const byte *pData, uint uBytes)
{
	const DNSHEADER *pDns = (const DNSHEADER *)pData;
	if(uBytes < sizeof(DNSHEADER) || gDnsDone || pDns->uId != Swap16(gDnsId) || !(Swap16(pDns->uFlags) & 0x8000))
	{
		return;
	}
	gDnsDone = true; //Also when it has no address: the name does not exist.
	const uint uError = Swap16(pDns->uFlags) & 0x000F;
	if(uError)
	{
		gDnsFailed = (uError != DNS_NO_SUCH_NAME);
		return;
	}

	const byte *pEnd = pData + uBytes;
	const byte *pRecord = pData + sizeof(DNSHEADER);
	for(uint uQuestion = Swap16(pDns->uQuestions); uQuestion > 0 && pRecord; uQuestion--)
	{
		pRecord = SkipName(pRecord, pEnd);
		pRecord = pRecord ? pRecord + 4 : NULL;
	}
	for(uint uAnswer = Swap16(pDns->uAnswers); uAnswer > 0 && pRecord; uAnswer--)
	{
		pRecord = SkipName(pRecord, pEnd);
		if(!pRecord || pRecord + 10 > pEnd)
		{
			return;
		}
		const uint uType = (pRecord[0] << 8) | pRecord[1];
		const uint uClass = (pRecord[2] << 8) | pRecord[3];
		const uint uLength = (pRecord[8] << 8) | pRecord[9];
		pRecord += 10;
		if(pRecord + uLength > pEnd)
		{
			return;
		}
		if(uType == 1 && uClass == 1 && uLength == 4) //An IPv4 address. Other answers, like aliases, come before it.
		{
			memcpy(&gDnsResult, pRecord, 4);
			return;
		}
		pRecord += uLength;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ReceiveUdp(const IPHEADER *pIp, const byte *pData, uint uBytes)
{
	const UDPHEADER *pUdp = (const UDPHEADER *)pData;
	if(uBytes < sizeof(UDPHEADER) || Swap16(pUdp->uLength) > uBytes || Swap16(pUdp->uLength) < sizeof(UDPHEADER))
	{
		return;
	}
	const ushort uToPort = Swap16(pUdp->uToPort);
	const ushort uFromPort = Swap16(pUdp->uFromPort);
	pData += sizeof(UDPHEADER);
	uBytes = Swap16(pUdp->uLength) - sizeof(UDPHEADER);

	if(uToPort == DHCP_CLIENT_PORT && uFromPort == DHCP_SERVER_PORT)
	{
		ReceiveDhcp(pData, uBytes);
	}
	else if(uToPort == gDnsPort && uFromPort == DNS_PORT && pIp->uFrom == gDnsServer)
	{
		ReceiveDns(pData, uBytes);
	}
	else{
		ReceiveUdpSocket(pIp->uFrom, uFromPort, uToPort, pData, uBytes);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ReceiveIp(const byte *pFrame, const byte *pData, uint uBytes)
{
	const IPHEADER *pIp = (const IPHEADER *)pData;
	if(uBytes < sizeof(IPHEADER) || (pIp->uVersionLength >> 4) != 4)
	{
		return;
	}
	const uint uHeader = (pIp->uVersionLength & 0x0F) * 4;
	const uint uTotal = Swap16(pIp->uTotalLength);
	if(uHeader < sizeof(IPHEADER) || uTotal < uHeader || uTotal > uBytes
		|| ChecksumEnd(ChecksumAdd(0, pIp, uHeader)) != 0
		|| (Swap16(pIp->uFragment) & 0x3FFF)) //A fragment.
	{
		return;
	}
	//Without an address, everything could be the answer of DHCP.
	if(uIp && pIp->uTo != uIp && !IsBroadcast(pIp->uTo))
	{
		return;
	}

	if(IsLocal(pIp->uFrom) && FindArp(pIp->uFrom))
	{
		LearnArp(pIp->uFrom, ((const ETHHEADER *)pFrame)->uFrom); //Keeps it fresh.
	}

	switch(pIp->uProtocol)
	{
		case IPPROTO_ICMP: ReceiveIcmp(pIp, pData + uHeader, uTotal - uHeader); break;
		case IPPROTO_UDP:  ReceiveUdp(pIp, pData + uHeader, uTotal - uHeader); break;
		case IPPROTO_TCP:  if(pIp->uTo == uIp && uIp) ReceiveTcp(pIp, pData + uHeader, uTotal - uHeader); break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Timers(void)
{
	if(Now() - gLastTimers >= 10) //The timers count in seconds, more often is not needed.
	{
		gLastTimers = Now();
		DhcpTimers();
		TcpTimers();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::Poll(void)
{
	uint uBytes = ReceiveFromSelf(gRxFrame);
	if(!uBytes)
	{
		uBytes = gDevice.Receive(gRxFrame);
		if(uBytes < sizeof(ETHHEADER))
		{
			return false;
		}
		gFramesIn++;
	}

	const ETHHEADER *pEth = (const ETHHEADER *)gRxFrame;
	const ushort uType = Swap16(pEth->uType);
	if(uType == ETHERTYPE_ARP)
	{
		ReceiveArp(gRxFrame + sizeof(ETHHEADER), uBytes - sizeof(ETHHEADER));
	}
	else if(uType == ETHERTYPE_IP)
	{
		ReceiveIp(gRxFrame, gRxFrame + sizeof(ETHHEADER), uBytes - sizeof(ETHHEADER));
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::WaitPoll(uint uStart, uint uTimeout)
{
	const uint uPassed = Now() - uStart;
	if(KBD->KillCommand() || CurrentProcess()->bKilled || uPassed >= uTimeout)
	{
		return false;
	}

	//The caller has had the lock since it checked what it waits for, and the network thread needs the lock to change it. So reading
	//	the generation before the lock is given back can not miss its wake.
	const uint uSeen = gEvent.uGeneration;
	Scheduler::Unlock(&gNetworkLock);
	(void)Scheduler::Wait(&gEvent, uSeen, uTimeout - uPassed, true);
	Scheduler::Lock(&gNetworkLock);
	return !KBD->KillCommand() && !CurrentProcess()->bKilled && Now() - uStart < uTimeout;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static volatile bool gLineMasked; //The line of the card, by IRQ_Mask().

//The interrupt of the card only wakes the network thread, which takes the frames. The card may not interrupt again until the thread has
//	taken everything. It is told that itself, and its line is not masked: when the input of the I/O APIC is masked at the end of a level
//	triggered interrupt, Hyper-V does not see that end, and never delivers another one. It runs on any CPU and without the kernel lock: the card
//	is silent before the wake, so the thread always turns it on again after that.
void Network::Interrupt(void)
{
	if(gDevice.DisableInterrupts)
	{
		gDevice.DisableInterrupts();
	}
	else{
		gLineMasked = true;
		IRQ_Mask(gDevice.uIrq, true);
	}
	gInterrupts++;
	Scheduler::WakeAll(&gWake);
}

static void NetworkIrq(struct regs *r)
{
	Network::Interrupt();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NET_WAIT_INTERRUPT	100		//Milliseconds between looks without an interrupt, for the timers and lost interrupts.
#define NET_WAIT_POLLING	5		//For a card without interrupts.
#define NET_MAX_SILENT		10		//Times in a row that frames were there without an interrupt.

static void NetworkThread(void *pArgument)
{
	uint uMissed = 0; //Frames found without an interrupt before one ever came.
	uint uSilent = 0; //The same after that: how often in a row.
	uint uLastInterrupts = 0;
	(void)Bkl::ReleaseAll(); //gNetworkLock is enough.
	for(;;)
	{
		const uint uSeen = gWake.uGeneration;
		Scheduler::Lock(&gNetworkLock);

		if(gDevice.Acknowledge)
		{
			gDevice.Acknowledge(); //Before taking the frames: a frame that comes after this interrupts again.
		}
		const uint uBefore = gFramesIn;
		while(Poll())
		{
		}
		const uint uFrames = gFramesIn - uBefore; //Of the card.
		Timers();
		if(!gPolling)
		{
			if(gLineMasked)
			{
				gLineMasked = false;
				IRQ_Mask(gDevice.uIrq, false);
			}
			if(gDevice.EnableInterrupts)
			{
				gDevice.EnableInterrupts();
			}
		}
		Scheduler::WakeAll(&gEvent);

		//Everything still works when the interrupts stop, only much slower, so nobody would notice. The log says so.
		uSilent = (uFrames > 0 && gInterrupts > 0 && gInterrupts == uLastInterrupts) ? uSilent + 1 : (gInterrupts != uLastInterrupts) ? 0 : uSilent;
		uLastInterrupts = gInterrupts;
		if(uSilent == NET_MAX_SILENT)
		{
			Serial->Log("Network: the interrupts do not arrive anymore, frames wait for up to %d ms.", NET_WAIT_INTERRUPT);
		}

		if(!gPolling && uFrames > 0 && gInterrupts == 0 && ++uMissed >= 3)
		{
			if(!gDevice.bOwnInterrupts && IoApic::IsRouted(gDevice.uIrq))
			{
				//Not from the I/O APIC: it may be wired to another input than the IRQ says. The PIC gets its turn.
				Serial->Log("Network: IRQ %d never came from the I/O APIC, the PIC takes it.", gDevice.uIrq);
				Bkl::Enter();
				IoApic::Unroute(gDevice.uIrq);
				Bkl::Leave();
				uMissed = 0;
			}
			else
			{
				Serial->Log("Network: the interrupt never came, polling instead.");
				if(!gDevice.bOwnInterrupts)
				{
					IRQ_Mask(gDevice.uIrq, true);
				}
				gPolling = true;
			}
		}

		Scheduler::Unlock(&gNetworkLock);
		(void)Scheduler::Wait(&gWake, uSeen, gPolling ? NET_WAIT_POLLING : NET_WAIT_INTERRUPT, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The rest of the kernel.

//Uses a fixed address, or starts DHCP when uIp is 0. Does not wait.
static void SetAddress(const SYSNETINFO *pIn)
{
	memset(gArp, 0, sizeof(gArp));
	memcpy(uDns, pIn->uDns, sizeof(uDns));
	gOwnDns = (uDns[0] != 0);
	uIp = pIn->uIp;
	uGateway = uIp ? pIn->uGateway : 0;
	if(uIp)
	{
		gDhcpState = DHCPSTATE_OFF;
		uMask = pIn->uMask ? pIn->uMask : 0x00FFFFFFu;
		char sIp[16], sGateway[16];
		FormatIp(sIp, uIp);
		FormatIp(sGateway, uGateway);
		Serial->Log("Network: fixed address %s, gateway %s", sIp, sGateway);
	}
	else{
		uMask = 0;
		StartDhcp();
	}
}

//Reads System\Network.yaml. Without it, or when something in it is wrong, pOut is for DHCP.
static void ReadSettings(SYSNETINFO *pOut)
{
	memset(pOut, 0, sizeof(SYSNETINFO));
	MutexGuard Guard(&gStorageLock);
	SYSFILEINFO File;
	if(!Files->GetFileInfo(NETWORK_SETTINGS_FILE, &File))
	{
		return;
	}
	NETWORKSETTINGS Settings;
	memset(&Settings, 0, sizeof(Settings));
	Settings.sError = "the file could not be read";
	char *sText = (File.uSize <= NETWORK_SETTINGS_SIZE) ? (char *)calloc(File.uSize + 4, 1) : NULL;
	const uint uHandle = sText ? Files->OpenFile(NETWORK_SETTINGS_FILE, FILE_READ) : 0;
	if(uHandle)
	{
		if(Files->ReadFile(uHandle, sText, (uint)File.uSize) == File.uSize)
		{
			(void)ParseNetworkSettings(sText, &Settings);
		}
		Files->CloseFile(uHandle);
	}
	free(sText);
	if(Settings.sError)
	{
		snprintf(gSettingsError, sizeof(gSettingsError), "%s, line %u: %s. DHCP is used.", NETWORK_SETTINGS_FILE,
			Settings.uErrorLine, Settings.sError);
		Serial->Log("Network: %s", gSettingsError);
	}
	*pOut = Settings.Info;
}

const char *Network::SettingsError(void)
{
	return gSettingsError;
}

bool Network::Initialize(BootStatusMsg bootStatusMsg)
{
    char sText[255];

	memset(&gDevice, 0, sizeof(gDevice));
	gHaveDevice = Synthetic_Probe(&gDevice) || Tulip_Probe(&gDevice) || E1000_Probe(&gDevice) || RTL8139_Probe(&gDevice) || NE2000_Probe(&gDevice);
	if(!gHaveDevice)
	{
		Serial->Log("Network: no network card was found.");
		return true; //This is NOT an error.
	}

	const byte *pMac = gDevice.uMac;

	char sPort[24] = "";
	if(gDevice.uIOBase)
	{
		snprintf(sPort, sizeof(sPort), " at port 0x%x", gDevice.uIOBase);
	}
	snprintf(sText, sizeof(sText), "Network: %s%s, MAC %02x:%02x:%02x:%02x:%02x:%02x",
	    gDevice.sName, sPort, pMac[0], pMac[1], pMac[2], pMac[3], pMac[4], pMac[5]);

    bootStatusMsg(BMS_VERBOSE, sText);
	Serial->Log("%s", sText);

	InitializeTcp();
	InitializeUdp();
	gIpId = (ushort)GetTickCount();
	SYSNETINFO Settings;
	ReadSettings(&Settings);

	if(*Network::SettingsError())
	{
        bootStatusMsg(BMS_FAIL, Network::SettingsError());
	}

	SetAddress(&Settings); //The answers of DHCP come while the system starts.

	MutexGuard Guard(&gNetworkLock); //The thread can run on another CPU before this is done.
	gPolling = !gDevice.bOwnInterrupts && (gDevice.uIrq == NO_IRQ || gDevice.uIrq < 3 || gDevice.uIrq > 15 || IRQ_InUse(gDevice.uIrq));
	gThread = Scheduler::CreateThread("Network", NetworkThread, NULL, 32768);
	if(!gThread)
	{
	    bootStatusMsg(BMS_FAIL, "Could not start the network thread.");
		Serial->Log("Network: could not start the network thread.");
		gHaveDevice = false;
		return false;
	}
	if(gPolling)
	{
	    snprintf(sText, sizeof(sText), "Network: no usable interrupt, polling every %d ms.", NET_WAIT_POLLING);
        bootStatusMsg(BMS_FAIL, sText);
        Serial->Log("Network: no usable interrupt, polling every %d ms.", NET_WAIT_POLLING);
	}
	else if(gDevice.bOwnInterrupts)
	{
		gDevice.EnableInterrupts();
	}
	else{
        snprintf(sText, sizeof(sText), "IRQ %d.", gDevice.uIrq);
        bootStatusMsg(BMS_VERBOSE, sText);

		Serial->Log("Network: IRQ %d.", gDevice.uIrq);
		gLineMasked = true; //Until the thread runs.
		IRQ_Mask(gDevice.uIrq, true);
		IRQ_Install_Handler(gDevice.uIrq, "Network", NetworkIrq, false);
		(void)IoApic::Route(bootStatusMsg, gDevice.uIrq, false, true); //PCI: level, active low. The PIC if that fails.
		if(gDevice.EnableInterrupts)
		{
			if(gDevice.Acknowledge)
			{
				gDevice.Acknowledge(); //What came before.
			}
			gDevice.EnableInterrupts();
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::GetInfo(SYSNETINFO *pOut)
{
	memset(pOut, 0, sizeof(SYSNETINFO));
	if(!gHaveDevice)
	{
		return false;
	}
	strncpy(pOut->sCard, gDevice.sName, sizeof(pOut->sCard) - 1);
	memcpy(pOut->uMac, gDevice.uMac, 6);
	pOut->bDhcp = (gDhcpState != DHCPSTATE_OFF);
	pOut->bConfigured = (uIp != 0);
	pOut->uIp = uIp;
	pOut->uMask = uMask;
	pOut->uGateway = uGateway;
	memcpy(pOut->uDns, uDns, sizeof(uDns));
	pOut->bOwnDns = gOwnDns;
	pOut->uFramesIn = gFramesIn;
	pOut->uFramesOut = gFramesOut;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::Configure(const SYSNETINFO *pIn)
{
	if(!gHaveDevice)
	{
		return false;
	}
	SetAddress(pIn);
	if(uIp)
	{
		return true;
	}
	const uint uStart = Now();
	while(gDhcpState != DHCPSTATE_BOUND)
	{
		if(!WaitPoll(uStart, 10000))
		{
			return false; //It goes on trying.
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Ping(uint uAddress, uint uTimeout, uint uSequence)
{
	if(!gHaveDevice || !uIp)
	{
		return NET_ERROR;
	}
	if(RealAddress(uAddress) == uIp)
	{
		return 0;
	}

	const uint uStart = Now();
	if(!NetStack::Resolve(uAddress, uTimeout))
	{
		return NET_TIMEOUT;
	}

	static const char sPayload[] = "TediOS ping, 32 bytes of data!!";
	byte *pData = gTxFrame + IP_DATA_OFFSET;
	ICMPHEADER *pIcmp = (ICMPHEADER *)pData;
	pIcmp->uType = 8;
	pIcmp->uCode = 0;
	pIcmp->uChecksum = 0;
	pIcmp->uId = Swap16(PING_ID);
	pIcmp->uSequence = Swap16((ushort)uSequence);
	memcpy(pData + sizeof(ICMPHEADER), sPayload, 32);
	pIcmp->uChecksum = ChecksumEnd(ChecksumAdd(0, pData, sizeof(ICMPHEADER) + 32));

	gPingSequence = (ushort)uSequence;
	gPingReplied = false;
	const uint uSent = GetTickCount();
	SendIp(gTxFrame, uAddress, IPPROTO_ICMP, sizeof(ICMPHEADER) + 32);

	while(WaitPoll(uStart, uTimeout))
	{
		if(gPingReplied)
		{
			return gPingTime - uSent;
		}
	}
	return gPingReplied ? gPingTime - uSent : NET_TIMEOUT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::Resolve(const char *sName, uint *pIp)
{
	if(ParseIpAddress(sName, pIp))
	{
		return true;
	}
	const uint uNameLength = strlen(sName);
	if(!gHaveDevice || !uIp || !uDns[0] || uNameLength == 0 || uNameLength > 250)
	{
		return false;
	}

	//Each server in turn, all of them twice. A single one is asked three times.
	uint uServers = 1;
	while(uServers < NET_DNS_SERVERS && uDns[uServers])
	{
		uServers++;
	}
	const uint uTries = (uServers == 1) ? 3 : uServers * 2;
	for(uint uTry = 0; uTry < uTries; uTry++)
	{
		if(KBD->KillCommand() || CurrentProcess()->bKilled)
		{
			return false;
		}
		gDnsServer = uDns[uTry % uServers];
		if(!NetStack::Resolve(gDnsServer, 1000))
		{
			continue; //It is off, or there is no gateway to it.
		}

		//The question: the name as labels with their length in front, then type A and class IN.
		byte *pData = gTxFrame + IP_DATA_OFFSET + sizeof(UDPHEADER);
		DNSHEADER *pDns = (DNSHEADER *)pData;
		gDnsId = (ushort)(GetTickCount() * 7 + uTry);
		gDnsPort = 49152 + (gDnsId & 0x3FFF);
		memset(pDns, 0, sizeof(DNSHEADER));
		pDns->uId = Swap16(gDnsId);
		pDns->uFlags = Swap16(0x0100); //Recursion desired.
		pDns->uQuestions = Swap16(1);

		byte *pOut = pData + sizeof(DNSHEADER);
		const char *sLabel = sName;
		while(*sLabel)
		{
			const char *sDot = sLabel;
			while(*sDot && *sDot != '.')
			{
				sDot++;
			}
			const uint uLength = sDot - sLabel;
			if(uLength == 0 || uLength > 63)
			{
				return false;
			}
			*pOut++ = (byte)uLength;
			memcpy(pOut, sLabel, uLength);
			pOut += uLength;
			sLabel = *sDot ? sDot + 1 : sDot;
		}
		*pOut++ = 0;
		*pOut++ = 0; *pOut++ = 1;
		*pOut++ = 0; *pOut++ = 1;

		gDnsDone = false;
		gDnsFailed = false;
		gDnsResult = 0;
		SendUdp(gDnsServer, gDnsPort, DNS_PORT, pOut - pData);

		const uint uStart = Now();
		while(!gDnsDone && WaitPoll(uStart, 2000));
		if(gDnsDone && !gDnsFailed)
		{
			*pIp = gDnsResult;
			return gDnsResult != 0;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETSTACK_H_
#define _NETSTACK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the parts of the network stack share: the packet headers and the functions they call in each other. The rest of
        the kernel uses "Network.h".

    IP addresses are a uint with the 4 numbers as its bytes in memory order, which is how they are in a packet. The other
        numbers in packets are big endian, Swap16() and Swap32() turn them around.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "NetDevice.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ETHERTYPE_IP	0x0800
#define ETHERTYPE_ARP	0x0806

#define IPPROTO_ICMP	1
#define IPPROTO_TCP		6
#define IPPROTO_UDP		17

#define IP_BROADCAST	0xFFFFFFFFu

#define PACKED __attribute__((packed))

typedef struct _tag_Eth_Header {
	byte uTo[6];
	byte uFrom[6];
	ushort uType;
} PACKED ETHHEADER;

typedef struct _tag_Arp_Packet {
	ushort uHardware;
	ushort uProtocol;
	byte uHardwareSize;
	byte uProtocolSize;
	ushort uOperation;
	byte uSenderMac[6];
	uint uSenderIp;
	byte uTargetMac[6];
	uint uTargetIp;
} PACKED ARPPACKET;

typedef struct _tag_IP_Header {
	byte uVersionLength;	//0x45: version 4, 5 longwords.
	byte uService;
	ushort uTotalLength;
	ushort uId;
	ushort uFragment;
	byte uTtl;
	byte uProtocol;
	ushort uChecksum;
	uint uFrom;
	uint uTo;
} PACKED IPHEADER;

typedef struct _tag_ICMP_Header {
	byte uType;
	byte uCode;
	ushort uChecksum;
	ushort uId;
	ushort uSequence;
} PACKED ICMPHEADER;

typedef struct _tag_UDP_Header {
	ushort uFromPort;
	ushort uToPort;
	ushort uLength;
	ushort uChecksum;
} PACKED UDPHEADER;

typedef struct _tag_TCP_Header {
	ushort uFromPort;
	ushort uToPort;
	uint uSequence;
	uint uAck;
	byte uOffset;			//The header length in longwords, in the upper 4 bits.
	byte uFlags;
	ushort uWindow;
	ushort uChecksum;
	ushort uUrgent;
} PACKED TCPHEADER;

#define TCP_FIN		0x01
#define TCP_SYN		0x02
#define TCP_RST		0x04
#define TCP_PSH		0x08
#define TCP_ACK		0x10

//Room for the headers in front of the data of a frame that is being built.
#define IP_DATA_OFFSET	(sizeof(ETHHEADER) + sizeof(IPHEADER))
#define IP_MAX_DATA		(ETH_MAX_FRAME - IP_DATA_OFFSET)
#define UDP_MAX_DATA	(IP_MAX_DATA - sizeof(UDPHEADER))	//1472.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

inline ushort Swap16(ushort uValue)
{
	return (ushort)((uValue >> 8) | (uValue << 8));
}

inline uint Swap32(uint uValue)
{
	return (uValue >> 24) | ((uValue >> 8) & 0xFF00) | ((uValue << 8) & 0xFF0000) | (uValue << 24);
}

namespace NetStack {
	extern uint uIp;
	extern uint uMask;
	extern uint uGateway;
	extern uint uDns[NET_DNS_SERVERS];

	uint Now(void);		//Milliseconds, see GetTickCount().

	//127.x.x.x is this system: gives its own address for it, and any other address as it is.
	inline uint RealAddress(uint uAddress) { return ((uAddress & 0xFF) == 127) ? uIp : uAddress; }

	//The internet checksum. uStart is the sum so far, for the pseudo headers of UDP and TCP.
	uint ChecksumAdd(uint uStart, const void *pData, uint uBytes);
	ushort ChecksumEnd(uint uSum);

	//Sends the IP packet in pFrame, whose data starts at pFrame + IP_DATA_OFFSET. Fills in the headers. Returns false if
	//	the MAC address of the next system is not known yet, which also asks for it.
	bool SendIp(byte *pFrame, uint uTo, byte uProtocol, uint uDataBytes);
	byte *TxFrame(void);	//The frame that replies are built in.

	//Waits until the MAC address of the next system on the way to uIp is known. For system calls only.
	bool Resolve(uint uIp, uint uTimeout);
	bool Poll(void);		//Handles one received frame. Returns false if there was none. Network thread only.

	//Waits until the network thread handled something, which may be what the caller waits for. Gives gNetworkLock back meanwhile. False when the time since
	//	uStart is up or CTRL+C was pressed. For system calls only.
	bool WaitPoll(uint uStart, uint uTimeout);

	void ReceiveTcp(const IPHEADER *pIp, const byte *pData, uint uBytes);
	void TcpTimers(void);
	void InitializeTcp(void);

	//Sends the UDP data at TxFrame() + IP_DATA_OFFSET + sizeof(UDPHEADER). False if the MAC address is not known yet.
	bool SendUdp(uint uTo, ushort uFromPort, ushort uToPort, uint uBytes);
	void ReceiveUdpSocket(uint uFrom, ushort uFromPort, ushort uToPort, const byte *pData, uint uBytes);
	void InitializeUdp(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

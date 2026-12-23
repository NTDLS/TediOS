////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETSTACK_H_
#define _NETSTACK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the parts of the network stack share: the packet headers and the functions they call in each other. The rest of
        the kernel uses "Network.h".

    IP addresses are a uint with the 4 numbers as its bytes in memory order, which is how they are in a packet. The other
        numbers in packets are big endian, Swap16() and Swap32() turn them around.

    Lanes: so that several CPUs can work on the network at once, the connections of TCP are divided. A number that is calculated from the
        addresses and ports of a connection (its hash, FlowLane()) says to which lane it belongs, always the same one. A lane has a lock, a thread, and a
        frame to build packets in. Lanes share nothing that changes often, so they do not wait for each other.
    A card with several queues calculates the same hash and puts a frame in the queue of its lane, so that the thread of the lane finds the frames of its
        own connections. That is only faster: a thread that gets a frame of another lane takes that lock instead of its own. With other
        cards, all frames come to the first thread.
    Everything that is not TCP has gNetworkLock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "../Core/Scheduler.h"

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

#define NET_MAX_LANES	16
#define NET_FLOWS		128		//The hash of a connection is one of these, and they are dealt out to the lanes in turn.
#define NET_KEY_BYTES	40		//What the hash starts from. Has the size that network cards want.

//Packets of this system to itself do not go to the card: they wait in their lane until its thread takes them. More than
//	fit are lost, like on any network.
#define LOOP_FRAMES		256

struct _tag_TCP_Socket;

typedef struct _tag_Net_Lane {
	uint uIndex;
	MUTEX Lock;							//For the sockets and TxFrame.
	WAITQUEUE Wake;						//For the thread.
	THREAD *pThread;

	struct _tag_TCP_Socket **pSockets;	//TCP_SOCKETS pointers. Made when first needed, then kept.
	uint uSocketCount;					//How many were made: the loops look at these.
	struct _tag_TCP_Socket *pTouched;	//Something happened to them, see WakeTouched().
	byte TxFrame[ETH_MAX_FRAME + 2];	//The frame that is being built.

	//Only the thread uses these.
	byte RxFrame[ETH_MAX_FRAME + 2];
	uint uLastTimers;
	uint uFreshIp;						//Whose address was used last, and when it was entered in the table.
	uint uFreshTime;
	volatile uint uInterrupts;
	uint uLastInterrupts;
	uint uMissed;						//Frames found without an interrupt before one ever came.
	uint uSilent;						//The same after that: how often in a row.
	uint uFrames;						//For DumpStats().
	uint uForeign;						//Frames that belonged to another lane.

	SPINLOCK LoopLock;					//With interrupts off. For the frames to ourselves.
	byte *pLoopFrames;					//LOOP_FRAMES of ETH_MAX_FRAME, made when they are needed the first time.
	uint uLoopBytes[LOOP_FRAMES];
	uint uLoopFirst;
	uint uLoopCount;
} NETLANE;

extern const byte gFlowKey[NET_KEY_BYTES];

namespace NetStack {
	extern uint uLanes;
	extern NETLANE Lanes[NET_MAX_LANES];

	//The lane of a connection. The ports are in the order of a packet, like the addresses.
	uint FlowLane(uint uRemoteIp, uint uLocalIp, ushort uRemotePort, ushort uLocalPort);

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
	bool SendIp(byte *pFrame, uint uFrom, uint uTo, byte uProtocol, uint uDataBytes, uint uLane);
	byte *TxFrame(void);	//The frame that packets are built in, except those of TCP. With gNetworkLock.

	//Waits until the MAC address of the next system on the way to uIp is known. For system calls only, with gNetworkLock.
	bool Resolve(uint uIp, uint uTimeout);

	//Waits until the queue is woken after uSeen. False when the time since uStart is up or CTRL+C was pressed. For system calls only, without a
	//	lock of the network.
	bool WaitSeen(WAITQUEUE *pQueue, uint uSeen, uint uStart, uint uTimeout);
	//The same until a thread handled something that is not TCP. Gives gNetworkLock back meanwhile.
	bool WaitPoll(uint uStart, uint uTimeout);

	//With the lock of the lane:
	void ReceiveTcp(NETLANE *pLane, const IPHEADER *pIp, const byte *pData, uint uBytes);
	void TcpTimers(NETLANE *pLane);
	void WakeTouched(NETLANE *pLane);	//The system calls that wait for a socket which something happened to. Before the lock is given back.
	bool InitializeTcp(void);			//False without memory.

	//Sends the UDP data at TxFrame() + IP_DATA_OFFSET + sizeof(UDPHEADER). False if the MAC address is not known yet.
	bool SendUdp(uint uFrom, uint uTo, ushort uFromPort, ushort uToPort, uint uBytes);
	void ReceiveUdpSocket(uint uFrom, ushort uFromPort, ushort uToPort, const byte *pData, uint uBytes);
	void InitializeUdp(void);
}

//Has the lock of a lane from here to the end of the block.
class LaneGuard {
public:
	LaneGuard(NETLANE *pLane) : pLane(pLane) { Scheduler::Lock(&pLane->Lock); }
	~LaneGuard()
	{
		NetStack::WakeTouched(this->pLane);
		Scheduler::Unlock(&this->pLane->Lock);
	}
private:
	NETLANE *pLane;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

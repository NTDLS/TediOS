////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _UDP_CPP_
#define _UDP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    UDP for processes, see Network.h. A handle is bound to one local port, and sends to and receives from anyone.

    Received datagrams wait in a ring buffer of the handle, each with a small header: where it came from and its
        length. When the buffer is full, new datagrams are dropped, which UDP allows. The buffers are made once, at the
        start, because the timer interrupt can not use malloc().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"

#include "Network.h"
#include "NetStack.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define UDP_SOCKETS			8
#define UDP_BUFFER_SIZE		8192
#define UDP_FIRST_PORT		40000	//Ports that the kernel picks. DNS uses 49152 and up.
#define UDP_LAST_PORT		49151
#define UDP_RESOLVE_TIME	3000	//To find the MAC address of the receiver.

typedef struct _tag_UDP_Record {	//In front of each datagram in the buffer.
	uint uFrom;
	ushort uFromPort;
	ushort uLength;
} UDPRECORD;

typedef struct _tag_UDP_Socket {
	bool bOpen;
	uint uUse;						//Another number each time that the socket is used, see IsSame().
	uint uProcess;
	uint uPort;
	uint uLastFrom;					//For GetPeer().
	uint uLastFromPort;
	byte *pBuffer;
	uint uHead;
	uint uCount;
} UDPSOCKET;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static UDPSOCKET gUdp[UDP_SOCKETS];
static uint gNextUdpPort;

using namespace NetStack;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void NetStack::InitializeUdp(void)
{
	memset(gUdp, 0, sizeof(gUdp));
	for(uint uSocket = 0; uSocket < UDP_SOCKETS; uSocket++)
	{
		gUdp[uSocket].pBuffer = (byte *)malloc(UDP_BUFFER_SIZE);
	}
	gNextUdpPort = UDP_FIRST_PORT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void RingWrite(UDPSOCKET *pSocket, const void *pIn, uint uBytes)
{
	const byte *pByte = (const byte *)pIn;
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		pSocket->pBuffer[(pSocket->uHead + pSocket->uCount++) % UDP_BUFFER_SIZE] = pByte[uByte];
	}
}

//Takes bytes from the front. pOut can be NULL to skip them.
static void RingRead(UDPSOCKET *pSocket, void *pOut, uint uBytes)
{
	byte *pByte = (byte *)pOut;
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		if(pByte)
		{
			pByte[uByte] = pSocket->pBuffer[pSocket->uHead];
		}
		pSocket->uHead = (pSocket->uHead + 1) % UDP_BUFFER_SIZE;
		pSocket->uCount--;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void NetStack::ReceiveUdpSocket(uint uFrom, ushort uFromPort, ushort uToPort, const byte *pData, uint uBytes)
{
	for(uint uSocket = 0; uSocket < UDP_SOCKETS; uSocket++)
	{
		UDPSOCKET *pSocket = &gUdp[uSocket];
		if(pSocket->bOpen && pSocket->uPort == uToPort)
		{
			if(pSocket->uCount + sizeof(UDPRECORD) + uBytes <= UDP_BUFFER_SIZE)
			{
				UDPRECORD Record;
				Record.uFrom = uFrom;
				Record.uFromPort = uFromPort;
				Record.uLength = (ushort)uBytes;
				RingWrite(pSocket, &Record, sizeof(Record));
				RingWrite(pSocket, pData, uBytes);
			}
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static UDPSOCKET *FromHandle(uint uHandle, uint uProcess)
{
	if(uHandle < UDP_HANDLE_BASE || uHandle >= UDP_HANDLE_BASE + UDP_SOCKETS)
	{
		return NULL;
	}
	UDPSOCKET *pSocket = &gUdp[uHandle - UDP_HANDLE_BASE];
	return (pSocket->bOpen && pSocket->uProcess == uProcess) ? pSocket : NULL;
}

//After WaitPoll(): another thread of the process can have closed the handle, and the socket can belong to another process now.
static bool IsSame(const UDPSOCKET *pSocket, uint uUse)
{
	return pSocket->bOpen && pSocket->uUse == uUse;
}

static bool PortInUse(uint uPort)
{
	for(uint uSocket = 0; uSocket < UDP_SOCKETS; uSocket++)
	{
		if(gUdp[uSocket].bOpen && gUdp[uSocket].uPort == uPort)
		{
			return true;
		}
	}
	return uPort == 68; //DHCP.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::UdpOpen(uint uPort, uint uProcess)
{
	if(uPort > 65535)
	{
		return 0;
	}
	if(!uPort)
	{
		for(uint uTry = 0; uTry <= UDP_LAST_PORT - UDP_FIRST_PORT && PortInUse(gNextUdpPort); uTry++)
		{
			gNextUdpPort = (gNextUdpPort >= UDP_LAST_PORT) ? UDP_FIRST_PORT : gNextUdpPort + 1;
		}
		uPort = gNextUdpPort;
		gNextUdpPort = (gNextUdpPort >= UDP_LAST_PORT) ? UDP_FIRST_PORT : gNextUdpPort + 1;
	}
	if(PortInUse(uPort))
	{
		return 0;
	}

	for(uint uSocket = 0; uSocket < UDP_SOCKETS; uSocket++)
	{
		UDPSOCKET *pSocket = &gUdp[uSocket];
		if(!pSocket->bOpen && pSocket->pBuffer)
		{
			pSocket->bOpen = true;
			pSocket->uUse++;
			pSocket->uProcess = uProcess;
			pSocket->uPort = uPort;
			pSocket->uLastFrom = 0;
			pSocket->uLastFromPort = 0;
			pSocket->uHead = 0;
			pSocket->uCount = 0;
			return UDP_HANDLE_BASE + uSocket;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::UdpSend(uint uHandle, uint uAddress, uint uPort, const void *pIn, uint uBytes, uint uProcess)
{
	UDPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket || !uIp || !uPort || uPort > 65535 || uBytes > UDP_MAX_DATA)
	{
		return NET_ERROR;
	}
	uAddress = RealAddress(uAddress);
	const uint uUse = pSocket->uUse;
	if(!NetStack::Resolve(uAddress, UDP_RESOLVE_TIME))
	{
		return NET_TIMEOUT;
	}
	if(!IsSame(pSocket, uUse) || !IsProcessRange((uintptr_t)pIn, uBytes, false)) //The pixels of a window can be gone.
	{
		return NET_ERROR;
	}

	memcpy(TxFrame() + IP_DATA_OFFSET + sizeof(UDPHEADER), pIn, uBytes);
	return SendUdp(uIp, uAddress, (ushort)pSocket->uPort, (ushort)uPort, uBytes) ? uBytes : NET_ERROR;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::UdpReceive(uint uHandle, void *pOut, uint uBytes, uint uTimeout, SYSNETPEER *pFrom, uint uProcess)
{
	UDPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket)
	{
		return NET_ERROR;
	}

	const uint uStart = Now();
	const uint uUse = pSocket->uUse;
	while(!pSocket->uCount)
	{
		if(!WaitPoll(uStart, uTimeout))
		{
			return NET_TIMEOUT;
		}
		if(!IsSame(pSocket, uUse) || !IsProcessRange((uintptr_t)pOut, uBytes, true)
			|| (pFrom && !IsProcessRange((uintptr_t)pFrom, sizeof(SYSNETPEER), true)))
		{
			return NET_ERROR;
		}
	}

	//A datagram that does not fit is cut off.
	UDPRECORD Record;
	RingRead(pSocket, &Record, sizeof(Record));
	const uint uTake = (Record.uLength > uBytes) ? uBytes : Record.uLength;
	RingRead(pSocket, pOut, uTake);
	RingRead(pSocket, NULL, Record.uLength - uTake);

	pSocket->uLastFrom = Record.uFrom;
	pSocket->uLastFromPort = Record.uFromPort;
	if(pFrom)
	{
		pFrom->uLocalIp = uIp;
		pFrom->uLocalPort = pSocket->uPort;
		pFrom->uRemoteIp = Record.uFrom;
		pFrom->uRemotePort = Record.uFromPort;
	}
	return uTake;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::UdpClose(uint uHandle, uint uProcess)
{
	UDPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket)
	{
		return false;
	}
	pSocket->bOpen = false;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::UdpGetPeer(uint uHandle, SYSNETPEER *pOut, uint uProcess)
{
	UDPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket)
	{
		return false;
	}
	pOut->uLocalIp = uIp;
	pOut->uLocalPort = pSocket->uPort;
	pOut->uRemoteIp = pSocket->uLastFrom;
	pOut->uRemotePort = pSocket->uLastFromPort;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Network::UdpCloseProcess(uint uProcess)
{
	for(uint uSocket = 0; uSocket < UDP_SOCKETS; uSocket++)
	{
		if(gUdp[uSocket].bOpen && gUdp[uSocket].uProcess == uProcess)
		{
			gUdp[uSocket].bOpen = false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

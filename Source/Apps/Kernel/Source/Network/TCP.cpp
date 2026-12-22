////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TCP_CPP_
#define _TCP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TCP connections, see Network.h.

    Simplifications: segments that arrive out of order are dropped (the other side sends them again), a lost segment
        makes everything after it be sent again ("go back N"), and there is no congestion control: it sends as much as
        the window of the other side allows. That is fine in a local network.

    A connection whose process closed it stays until the closing is done, or a while longer if the other side does not
        answer. A socket is made the first time it is needed and kept for the next one, only its buffers are freed when
        it is released: all of this runs in threads, the network thread and system calls, never in an interrupt.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Drivers/Timer.H"

#include "Network.h"
#include "NetStack.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TCP_SOCKETS			16384	//At most, for the whole system. Each one in use has TCP_RX_SIZE + TCP_TX_SIZE.
#define TCP_RX_SIZE			16384
#define TCP_TX_SIZE			16384
#define TCP_MSS				(IP_MAX_DATA - sizeof(TCPHEADER))	//1460.
#define TCP_FIRST_RTO		1000
#define TCP_MAX_RTO			8000
#define TCP_MAX_RETRIES		8
#define TCP_TIME_WAIT		2000	//Much shorter than the standard, there is not much to wait for here.
#define TCP_ORPHAN_LIMIT	30000	//A closed connection that the other side does not finish is reset after this.
#define TCP_MAX_PENDING		16		//Connections that wait for Accept(), per listening handle.

enum {
	TCP_FREE,
	TCP_LISTEN,
	TCP_SYN_SENT,
	TCP_SYN_RECEIVED,
	TCP_ESTABLISHED,
	TCP_FIN_WAIT_1,
	TCP_FIN_WAIT_2,
	TCP_CLOSE_WAIT,
	TCP_CLOSING,
	TCP_LAST_ACK,
	TCP_TIME_WAIT_STATE,
	TCP_CLOSED				//Ended, but the process still has the handle.
};

typedef struct _tag_TCP_Socket {
	uint uState;
	uint uProcess;			//The process that has the handle.
	bool bOpen;				//The process has the handle.
	bool bAccepted;			//Was given out by Accept(), or made by Connect().
	bool bReset;			//Ended because of an error or a reset.
	bool bFinReceived;
	bool bFinQueued;		//The process closed it: send a FIN after the data.
	bool bFinSent;
	uint uParent;			//For connections that came to a listening handle: its index + 1.

	uint uLocalPort;
	uint uRemoteIp;
	uint uRemotePort;

	uint uSendUnacked;		//The first byte that the other side has not confirmed.
	uint uSendNext;			//The next byte to send.
	uint uSendWindow;		//How many bytes after uSendUnacked the other side can take.
	uint uRecvNext;			//The next byte that we expect.
	uint uMss;

	byte *pRx;				//A ring of received bytes that the process has not read.
	uint uRxHead;
	uint uRxCount;
	byte *pTx;				//The bytes from uSendUnacked on, sent or not.
	uint uTxCount;

	bool bTimer;			//Something waits for an ACK.
	uint uTimerStart;
	uint uRto;
	uint uRetries;
	uint uStateTime;		//When the state last changed, for the time limits.
	uint uIndex;			//In gSockets, the handle is this + 1.
	uint uUse;				//Another number each time that the socket is used, see IsSame().
} TCPSOCKET;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static TCPSOCKET *gSockets[TCP_SOCKETS];	//Made when first needed, then kept.
static uint gSocketCount;					//How many were made: the loops look at these.
static uint gNextPort;
static uint gIssCounter;
static uint gLastUse;

using namespace NetStack;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static inline bool Before(uint uA, uint uB) //Sequence numbers wrap around.
{
	return (int)(uA - uB) < 0;
}

static void SetState(TCPSOCKET *pSocket, uint uState)
{
	pSocket->uState = uState;
	pSocket->uStateTime = Now();
}

static void StartTimer(TCPSOCKET *pSocket)
{
	pSocket->bTimer = true;
	pSocket->uTimerStart = Now();
}

static void Release(TCPSOCKET *pSocket)
{
	pSocket->uState = TCP_FREE;
	pSocket->bOpen = false;
	pSocket->bTimer = false;
	if(pSocket->pRx) //The kernel's free() does not take NULL.
	{
		free(pSocket->pRx);
	}
	if(pSocket->pTx)
	{
		free(pSocket->pTx);
	}
	pSocket->pRx = NULL;
	pSocket->pTx = NULL;
}

static uint Index(const TCPSOCKET *pSocket)
{
	return pSocket->uIndex;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void NetStack::InitializeTcp(void)
{
	memset(gSockets, 0, sizeof(gSockets));
	gSocketCount = 0;
	gNextPort = 49152 + (GetTickCount() & 0x0FFF);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A free socket with its buffers, or NULL if all TCP_SOCKETS are in use or there is no memory.
static TCPSOCKET *Allocate(void)
{
	TCPSOCKET *pSocket = NULL;
	for(uint uSocket = 0; uSocket < gSocketCount && !pSocket; uSocket++)
	{
		pSocket = (gSockets[uSocket]->uState == TCP_FREE) ? gSockets[uSocket] : NULL;
	}
	if(!pSocket)
	{
		if(gSocketCount >= TCP_SOCKETS)
		{
			return NULL;
		}
		pSocket = (TCPSOCKET *)malloc(sizeof(TCPSOCKET));
		if(!pSocket)
		{
			return NULL;
		}
		memset(pSocket, 0, sizeof(TCPSOCKET)); //TCP_FREE.
		pSocket->uIndex = gSocketCount;
		gSockets[gSocketCount++] = pSocket;
	}
	byte *pRx = (byte *)malloc(TCP_RX_SIZE);
	byte *pTx = pRx ? (byte *)malloc(TCP_TX_SIZE) : NULL;
	if(!pTx)
	{
		if(pRx)
		{
			free(pRx);
		}
		return NULL;
	}
	const uint uIndex = pSocket->uIndex;
	memset(pSocket, 0, sizeof(TCPSOCKET));
	pSocket->uIndex = uIndex;
	pSocket->uUse = ++gLastUse;
	pSocket->pRx = pRx;
	pSocket->pTx = pTx;
	pSocket->uMss = 536; //The standard when the other side does not say.
	pSocket->uRto = TCP_FIRST_RTO;
	pSocket->uStateTime = Now();
	return pSocket;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint NewIss(void)
{
	gIssCounter += 64000;
	return GetTickCount() * 250 + gIssCounter;
}

static uint NewPort(void)
{
	for(uint uTry = 0; uTry < 1000; uTry++)
	{
		if(++gNextPort > 65535)
		{
			gNextPort = 49152;
		}
		bool bUsed = false;
		for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
		{
			bUsed = bUsed || (gSockets[uSocket]->uState != TCP_FREE && gSockets[uSocket]->uLocalPort == gNextPort);
		}
		if(!bUsed)
		{
			break;
		}
	}
	return gNextPort;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SendRaw(uint uTo, uint uFromPort, uint uToPort, uint uSequence, uint uAck, byte uFlags, uint uWindow,
	const byte *pData, uint uBytes, bool bMssOption)
{
	byte *pFrame = TxFrame();
	TCPHEADER *pTcp = (TCPHEADER *)(pFrame + IP_DATA_OFFSET);
	const uint uHeader = sizeof(TCPHEADER) + (bMssOption ? 4 : 0);

	pTcp->uFromPort = Swap16(uFromPort);
	pTcp->uToPort = Swap16(uToPort);
	pTcp->uSequence = Swap32(uSequence);
	pTcp->uAck = Swap32(uAck);
	pTcp->uOffset = (uHeader / 4) << 4;
	pTcp->uFlags = uFlags;
	pTcp->uWindow = Swap16(uWindow > 65535 ? 65535 : uWindow);
	pTcp->uChecksum = 0;
	pTcp->uUrgent = 0;
	if(bMssOption)
	{
		byte *pOption = (byte *)pTcp + sizeof(TCPHEADER);
		pOption[0] = 2;
		pOption[1] = 4;
		pOption[2] = TCP_MSS >> 8;
		pOption[3] = TCP_MSS & 0xFF;
	}
	if(uBytes)
	{
		memcpy((byte *)pTcp + uHeader, pData, uBytes);
	}

	uint uSum = ChecksumAdd(0, &uIp, 4);
	uSum = ChecksumAdd(uSum, &uTo, 4);
	uSum += IPPROTO_TCP + uHeader + uBytes;
	pTcp->uChecksum = ChecksumEnd(ChecksumAdd(uSum, pTcp, uHeader + uBytes));

	SendIp(pFrame, uTo, IPPROTO_TCP, uHeader + uBytes);
}

static void SendSegment(TCPSOCKET *pSocket, byte uFlags, uint uSequence, const byte *pData, uint uBytes)
{
	SendRaw(pSocket->uRemoteIp, pSocket->uLocalPort, pSocket->uRemotePort, uSequence, pSocket->uRecvNext, uFlags,
		TCP_RX_SIZE - pSocket->uRxCount, pData, uBytes, (uFlags & TCP_SYN) != 0);
}

static void SendAck(TCPSOCKET *pSocket)
{
	SendSegment(pSocket, TCP_ACK, pSocket->uSendNext, NULL, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sends the data that the window allows, then the FIN if the process closed the connection.
static void Output(TCPSOCKET *pSocket)
{
	if(pSocket->uState != TCP_ESTABLISHED && pSocket->uState != TCP_CLOSE_WAIT
		&& pSocket->uState != TCP_FIN_WAIT_1 && pSocket->uState != TCP_LAST_ACK)
	{
		return;
	}

	uint uOffset = pSocket->uSendNext - pSocket->uSendUnacked; //Sent and not confirmed.
	if(pSocket->bFinSent)
	{
		return; //Everything was sent.
	}
	while(uOffset < pSocket->uTxCount && uOffset < pSocket->uSendWindow)
	{
		uint uBytes = pSocket->uTxCount - uOffset;
		uBytes = (uBytes > pSocket->uMss) ? pSocket->uMss : uBytes;
		uBytes = (uBytes > pSocket->uSendWindow - uOffset) ? pSocket->uSendWindow - uOffset : uBytes;
		SendSegment(pSocket, TCP_ACK | TCP_PSH, pSocket->uSendNext, pSocket->pTx + uOffset, uBytes);
		pSocket->uSendNext += uBytes;
		uOffset += uBytes;
		if(!pSocket->bTimer)
		{
			StartTimer(pSocket);
		}
	}

	if(pSocket->bFinQueued && uOffset == pSocket->uTxCount)
	{
		SendSegment(pSocket, TCP_ACK | TCP_FIN, pSocket->uSendNext, NULL, 0);
		pSocket->uSendNext++;
		pSocket->bFinSent = true;
		if(pSocket->uState == TCP_ESTABLISHED)
		{
			SetState(pSocket, TCP_FIN_WAIT_1);
		}
		else if(pSocket->uState == TCP_CLOSE_WAIT)
		{
			SetState(pSocket, TCP_LAST_ACK);
		}
		if(!pSocket->bTimer)
		{
			StartTimer(pSocket);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The connection is gone. The process sees an error if it still has the handle.
static void Reset(TCPSOCKET *pSocket, bool bSendReset)
{
	if(bSendReset)
	{
		SendSegment(pSocket, TCP_RST | TCP_ACK, pSocket->uSendNext, NULL, 0);
	}
	if(pSocket->bOpen)
	{
		pSocket->bReset = true;
		pSocket->bTimer = false;
		SetState(pSocket, TCP_CLOSED);
	}
	else{
		Release(pSocket);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Retransmit(TCPSOCKET *pSocket)
{
	if(++pSocket->uRetries > TCP_MAX_RETRIES)
	{
		Reset(pSocket, true);
		return;
	}
	pSocket->uRto = (pSocket->uRto * 2 > TCP_MAX_RTO) ? TCP_MAX_RTO : pSocket->uRto * 2;
	StartTimer(pSocket);

	switch(pSocket->uState)
	{
		case TCP_SYN_SENT:
			SendSegment(pSocket, TCP_SYN, pSocket->uSendUnacked, NULL, 0);
			return;
		case TCP_SYN_RECEIVED:
			SendSegment(pSocket, TCP_SYN | TCP_ACK, pSocket->uSendUnacked, NULL, 0);
			return;
	}

	if(pSocket->uTxCount)
	{
		//Go back: send the first unconfirmed segment again, the rest follows when it is confirmed.
		uint uBytes = (pSocket->uTxCount > pSocket->uMss) ? pSocket->uMss : pSocket->uTxCount;
		SendSegment(pSocket, TCP_ACK | TCP_PSH, pSocket->uSendUnacked, pSocket->pTx, uBytes);
		pSocket->uSendNext = pSocket->uSendUnacked + uBytes;
		pSocket->bFinSent = false; //Output() sends it again after the data.
	}
	else if(pSocket->bFinSent)
	{
		SendSegment(pSocket, TCP_ACK | TCP_FIN, pSocket->uSendUnacked, NULL, 0);
	}
	else{
		pSocket->bTimer = false; //Nothing waits for an ACK.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void NetStack::TcpTimers(void)
{
	for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
	{
		TCPSOCKET *pSocket = gSockets[uSocket];
		if(pSocket->uState == TCP_FREE)
		{
			continue;
		}
		if(pSocket->bTimer && Now() - pSocket->uTimerStart >= pSocket->uRto)
		{
			Retransmit(pSocket);
		}
		if(pSocket->uState == TCP_TIME_WAIT_STATE && Now() - pSocket->uStateTime >= TCP_TIME_WAIT)
		{
			if(pSocket->bOpen)
			{
				SetState(pSocket, TCP_CLOSED);
			}
			else{
				Release(pSocket);
			}
		}
		else if(!pSocket->bOpen && pSocket->uState != TCP_FREE && pSocket->uState != TCP_LISTEN
			&& pSocket->uState != TCP_ESTABLISHED && pSocket->uState != TCP_SYN_RECEIVED && pSocket->uState != TCP_CLOSE_WAIT
			&& Now() - pSocket->uStateTime >= TCP_ORPHAN_LIMIT)
		{
			Reset(pSocket, true);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ParseMss(const TCPHEADER *pTcp, uint uHeader)
{
	const byte *pOption = (const byte *)pTcp + sizeof(TCPHEADER);
	const byte *pEnd = (const byte *)pTcp + uHeader;
	while(pOption < pEnd && *pOption != 0)
	{
		if(*pOption == 1)
		{
			pOption++;
			continue;
		}
		if(pOption + 1 >= pEnd || pOption[1] < 2)
		{
			break;
		}
		if(pOption[0] == 2 && pOption[1] == 4 && pOption + 4 <= pEnd)
		{
			const uint uMss = (pOption[2] << 8) | pOption[3];
			return (uMss < 64) ? 64 : (uMss > TCP_MSS) ? TCP_MSS : uMss;
		}
		pOption += pOption[1];
	}
	return 536;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Stores received data. Returns false if there was no room for all of it.
static bool StoreData(TCPSOCKET *pSocket, const byte *pData, uint uBytes)
{
	if(!pSocket->bOpen && pSocket->bAccepted)
	{
		pSocket->uRecvNext += uBytes; //The process closed it, nobody will read this.
		return true;
	}
	const uint uFree = TCP_RX_SIZE - pSocket->uRxCount;
	const uint uTake = (uBytes > uFree) ? uFree : uBytes;
	for(uint uByte = 0; uByte < uTake; uByte++)
	{
		pSocket->pRx[(pSocket->uRxHead + pSocket->uRxCount + uByte) % TCP_RX_SIZE] = pData[uByte];
	}
	pSocket->uRxCount += uTake;
	pSocket->uRecvNext += uTake;
	return uTake == uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void NetStack::ReceiveTcp(const IPHEADER *pIp, const byte *pData, uint uBytes)
{
	const TCPHEADER *pTcp = (const TCPHEADER *)pData;
	if(uBytes < sizeof(TCPHEADER))
	{
		return;
	}
	const uint uHeader = (pTcp->uOffset >> 4) * 4;
	if(uHeader < sizeof(TCPHEADER) || uHeader > uBytes)
	{
		return;
	}
	uint uSum = ChecksumAdd(0, &pIp->uFrom, 4);
	uSum = ChecksumAdd(uSum, &pIp->uTo, 4);
	uSum += IPPROTO_TCP + uBytes;
	if(ChecksumEnd(ChecksumAdd(uSum, pData, uBytes)) != 0)
	{
		return;
	}

	const uint uFromPort = Swap16(pTcp->uFromPort);
	const uint uToPort = Swap16(pTcp->uToPort);
	uint uSequence = Swap32(pTcp->uSequence);
	const uint uAck = Swap32(pTcp->uAck);
	const byte uFlags = pTcp->uFlags;
	const uint uWindow = Swap16(pTcp->uWindow);
	const byte *pPayload = pData + uHeader;
	uint uPayload = uBytes - uHeader;

	//Find the connection, or else a listening handle.
	TCPSOCKET *pSocket = NULL;
	TCPSOCKET *pListener = NULL;
	for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
	{
		TCPSOCKET *pCheck = gSockets[uSocket];
		if(pCheck->uState == TCP_FREE || pCheck->uState == TCP_CLOSED || pCheck->uLocalPort != uToPort)
		{
			continue;
		}
		if(pCheck->uState == TCP_LISTEN)
		{
			pListener = pCheck;
		}
		else if(pCheck->uRemoteIp == pIp->uFrom && pCheck->uRemotePort == uFromPort)
		{
			pSocket = pCheck;
		}
	}

	if(!pSocket && pListener && (uFlags & (TCP_SYN | TCP_ACK | TCP_RST)) == TCP_SYN)
	{
		uint uPending = 0;
		for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
		{
			uPending += (gSockets[uSocket]->uState != TCP_FREE && gSockets[uSocket]->uParent == Index(pListener) + 1
				&& !gSockets[uSocket]->bAccepted) ? 1 : 0;
		}
		pSocket = (uPending < TCP_MAX_PENDING) ? Allocate() : NULL;
		if(!pSocket)
		{
			return; //It asks again later.
		}
		pSocket->uParent = Index(pListener) + 1;
		pSocket->uProcess = pListener->uProcess;
		pSocket->uLocalPort = uToPort;
		pSocket->uRemoteIp = pIp->uFrom;
		pSocket->uRemotePort = uFromPort;
		pSocket->uRecvNext = uSequence + 1;
		pSocket->uSendUnacked = NewIss();
		pSocket->uSendNext = pSocket->uSendUnacked + 1;
		pSocket->uSendWindow = uWindow;
		pSocket->uMss = ParseMss(pTcp, uHeader);
		SetState(pSocket, TCP_SYN_RECEIVED);
		SendSegment(pSocket, TCP_SYN | TCP_ACK, pSocket->uSendUnacked, NULL, 0);
		StartTimer(pSocket);
		return;
	}

	if(!pSocket)
	{
		if(!(uFlags & TCP_RST)) //Nothing is there: say so.
		{
			if(uFlags & TCP_ACK)
			{
				SendRaw(pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, false);
			}
			else{
				const uint uLength = uPayload + ((uFlags & TCP_SYN) ? 1 : 0) + ((uFlags & TCP_FIN) ? 1 : 0);
				SendRaw(pIp->uFrom, uToPort, uFromPort, 0, uSequence + uLength, TCP_RST | TCP_ACK, 0, NULL, 0, false);
			}
		}
		return;
	}

	if(pSocket->uState == TCP_SYN_SENT)
	{
		if((uFlags & TCP_ACK) && uAck != pSocket->uSendNext)
		{
			if(!(uFlags & TCP_RST))
			{
				SendRaw(pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, false);
			}
			return;
		}
		if(uFlags & TCP_RST)
		{
			if(uFlags & TCP_ACK)
			{
				Reset(pSocket, false); //Refused.
			}
			return;
		}
		if((uFlags & TCP_SYN) && (uFlags & TCP_ACK))
		{
			pSocket->uRecvNext = uSequence + 1;
			pSocket->uSendUnacked = uAck;
			pSocket->uSendWindow = uWindow;
			pSocket->uMss = ParseMss(pTcp, uHeader);
			pSocket->bTimer = false;
			pSocket->uRetries = 0;
			pSocket->uRto = TCP_FIRST_RTO;
			SetState(pSocket, TCP_ESTABLISHED);
			SendAck(pSocket);
		}
		return;
	}

	if(uFlags & TCP_RST)
	{
		//Only from the other side of this connection: the sequence must be in our window.
		if(!Before(uSequence, pSocket->uRecvNext) && Before(uSequence, pSocket->uRecvNext + TCP_RX_SIZE + 1))
		{
			Reset(pSocket, false);
		}
		return;
	}

	if(uFlags & TCP_SYN)
	{
		//Our SYN+ACK or ACK got lost, it asks again.
		if(pSocket->uState == TCP_SYN_RECEIVED && uSequence + 1 == pSocket->uRecvNext)
		{
			SendSegment(pSocket, TCP_SYN | TCP_ACK, pSocket->uSendUnacked, NULL, 0);
		}
		else{
			SendAck(pSocket);
		}
		return;
	}

	if(!(uFlags & TCP_ACK))
	{
		return;
	}

	if(pSocket->uState == TCP_SYN_RECEIVED)
	{
		if(uAck != pSocket->uSendNext)
		{
			SendRaw(pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, false);
			return;
		}
		pSocket->uSendUnacked = uAck;
		pSocket->bTimer = false;
		pSocket->uRetries = 0;
		pSocket->uRto = TCP_FIRST_RTO;
		SetState(pSocket, TCP_ESTABLISHED);
	}

	//What the other side confirms.
	if(Before(pSocket->uSendUnacked, uAck) && !Before(pSocket->uSendNext, uAck))
	{
		uint uAcked = uAck - pSocket->uSendUnacked;
		const bool bFinAcked = pSocket->bFinSent && uAck == pSocket->uSendNext;
		if(bFinAcked)
		{
			uAcked--;
		}
		uAcked = (uAcked > pSocket->uTxCount) ? pSocket->uTxCount : uAcked;
		memmove(pSocket->pTx, pSocket->pTx + uAcked, pSocket->uTxCount - uAcked);
		pSocket->uTxCount -= uAcked;
		pSocket->uSendUnacked = uAck;
		pSocket->uRetries = 0;
		pSocket->uRto = TCP_FIRST_RTO;
		if(pSocket->uSendUnacked == pSocket->uSendNext)
		{
			pSocket->bTimer = false;
		}
		else{
			StartTimer(pSocket);
		}

		if(bFinAcked)
		{
			switch(pSocket->uState)
			{
				case TCP_FIN_WAIT_1: SetState(pSocket, TCP_FIN_WAIT_2); break;
				case TCP_CLOSING:    SetState(pSocket, TCP_TIME_WAIT_STATE); break;
				case TCP_LAST_ACK:
					if(pSocket->bOpen)
					{
						SetState(pSocket, TCP_CLOSED);
					}
					else{
						Release(pSocket);
					}
					return;
			}
		}
	}
	if(!Before(uAck, pSocket->uSendUnacked))
	{
		pSocket->uSendWindow = uWindow;
	}

	//The data, only in order. A part that we already have is cut off.
	if(uPayload || (uFlags & TCP_FIN))
	{
		const uint uSkip = pSocket->uRecvNext - uSequence;
		if(Before(uSequence, pSocket->uRecvNext) && uSkip <= uPayload)
		{
			pPayload += uSkip;
			uPayload -= uSkip;
			uSequence = pSocket->uRecvNext;
		}

		const bool bTakesData = pSocket->uState == TCP_ESTABLISHED || pSocket->uState == TCP_FIN_WAIT_1
			|| pSocket->uState == TCP_FIN_WAIT_2;
		if(uSequence == pSocket->uRecvNext && bTakesData)
		{
			const bool bAll = StoreData(pSocket, pPayload, uPayload);
			if(bAll && (uFlags & TCP_FIN))
			{
				pSocket->uRecvNext++;
				pSocket->bFinReceived = true;
				switch(pSocket->uState)
				{
					case TCP_ESTABLISHED: SetState(pSocket, TCP_CLOSE_WAIT); break;
					case TCP_FIN_WAIT_1:
						SetState(pSocket, (pSocket->uSendUnacked == pSocket->uSendNext) ? TCP_TIME_WAIT_STATE : TCP_CLOSING);
						break;
					case TCP_FIN_WAIT_2: SetState(pSocket, TCP_TIME_WAIT_STATE); break;
				}
			}
		}
		SendAck(pSocket); //Also for anything out of order, so the other side knows what is missing.
	}

	Output(pSocket);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The processes.

static TCPSOCKET *FromHandle(uint uHandle, uint uProcess)
{
	if(uHandle == 0 || uHandle > gSocketCount)
	{
		return NULL;
	}
	TCPSOCKET *pSocket = gSockets[uHandle - 1];
	return (pSocket->uState != TCP_FREE && pSocket->bOpen && pSocket->uProcess == uProcess) ? pSocket : NULL;
}

//After WaitPoll(): another thread of the process can have closed the handle, and the socket can be another connection now.
static bool IsSame(const TCPSOCKET *pSocket, uint uUse)
{
	return pSocket->uUse == uUse && pSocket->bOpen && pSocket->uState != TCP_FREE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Connect(uint uAddress, uint uPort, uint uTimeout, uint uProcess)
{
	if(!uIp || !uPort || uPort > 65535)
	{
		return 0;
	}
	uAddress = RealAddress(uAddress);
	const uint uStart = Now();
	if(!NetStack::Resolve(uAddress, uTimeout))
	{
		return 0;
	}

	TCPSOCKET *pSocket = Allocate();
	if(!pSocket)
	{
		return 0;
	}
	pSocket->uProcess = uProcess;
	pSocket->bOpen = true;
	pSocket->bAccepted = true;
	pSocket->uLocalPort = NewPort();
	pSocket->uRemoteIp = uAddress;
	pSocket->uRemotePort = uPort;
	pSocket->uSendUnacked = NewIss();
	pSocket->uSendNext = pSocket->uSendUnacked + 1;
	SetState(pSocket, TCP_SYN_SENT);
	SendSegment(pSocket, TCP_SYN, pSocket->uSendUnacked, NULL, 0);
	StartTimer(pSocket);

	const uint uUse = pSocket->uUse;
	while(IsSame(pSocket, uUse) && pSocket->uState == TCP_SYN_SENT && WaitPoll(uStart, uTimeout));
	if(!IsSame(pSocket, uUse))
	{
		return 0;
	}
	if(pSocket->uState == TCP_ESTABLISHED || pSocket->uState == TCP_CLOSE_WAIT)
	{
		return Index(pSocket) + 1;
	}
	if(pSocket->uState == TCP_SYN_SENT)
	{
		SendSegment(pSocket, TCP_RST, pSocket->uSendNext, NULL, 0);
	}
	Release(pSocket);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Listen(uint uPort, uint uProcess)
{
	if(!uPort || uPort > 65535)
	{
		return 0;
	}
	for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
	{
		if(gSockets[uSocket]->uState == TCP_LISTEN && gSockets[uSocket]->uLocalPort == uPort)
		{
			return 0; //Taken.
		}
	}
	TCPSOCKET *pSocket = Allocate();
	if(!pSocket)
	{
		return 0;
	}
	pSocket->uProcess = uProcess;
	pSocket->bOpen = true;
	pSocket->bAccepted = true;
	pSocket->uLocalPort = uPort;
	SetState(pSocket, TCP_LISTEN);
	return Index(pSocket) + 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Accept(uint uHandle, uint uTimeout, uint uProcess)
{
	TCPSOCKET *pListener = FromHandle(uHandle, uProcess);
	if(!pListener || pListener->uState != TCP_LISTEN)
	{
		return 0;
	}

	const uint uStart = Now();
	const uint uUse = pListener->uUse;
	while(true)
	{
		for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
		{
			TCPSOCKET *pSocket = gSockets[uSocket];
			if(pSocket->uParent == uHandle && !pSocket->bAccepted
				&& (pSocket->uState == TCP_ESTABLISHED || pSocket->uState == TCP_CLOSE_WAIT))
			{
				pSocket->bAccepted = true;
				pSocket->bOpen = true;
				pSocket->uProcess = uProcess;
				return uSocket + 1;
			}
		}
		if(!WaitPoll(uStart, uTimeout) || !IsSame(pListener, uUse))
		{
			return 0;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Send(uint uHandle, const void *pIn, uint uBytes, uint uProcess)
{
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket || pSocket->uState == TCP_LISTEN)
	{
		return NET_ERROR;
	}

	const byte *pData = (const byte *)pIn;
	uint uSent = 0;
	uint uStart = Now();
	const uint uUse = pSocket->uUse;
	while(uSent < uBytes)
	{
		if(pSocket->bReset || pSocket->bFinQueued
			|| (pSocket->uState != TCP_ESTABLISHED && pSocket->uState != TCP_CLOSE_WAIT))
		{
			return NET_ERROR;
		}
		uint uRoom = TCP_TX_SIZE - pSocket->uTxCount;
		uRoom = (uRoom > uBytes - uSent) ? uBytes - uSent : uRoom;
		if(uRoom)
		{
			memcpy(pSocket->pTx + pSocket->uTxCount, pData + uSent, uRoom);
			pSocket->uTxCount += uRoom;
			uSent += uRoom;
			uStart = Now();
			Output(pSocket);
		}
		else if(!WaitPoll(uStart, 60000) || !IsSame(pSocket, uUse) //The buffer is full: wait for the other side.
			|| !IsProcessRange((uintptr_t)pIn, uBytes, false)) //The pixels of a window can be gone.
		{
			return NET_ERROR;
		}
	}
	return uSent;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Receive(uint uHandle, void *pOut, uint uBytes, uint uTimeout, uint uProcess)
{
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket || pSocket->uState == TCP_LISTEN || !uBytes)
	{
		return NET_ERROR;
	}

	const uint uStart = Now();
	const uint uUse = pSocket->uUse;
	while(true)
	{
		if(pSocket->uRxCount)
		{
			const bool bWasFull = (TCP_RX_SIZE - pSocket->uRxCount) < pSocket->uMss * 2;
			const uint uTake = (uBytes > pSocket->uRxCount) ? pSocket->uRxCount : uBytes;
			byte *pByte = (byte *)pOut;
			for(uint uByte = 0; uByte < uTake; uByte++)
			{
				pByte[uByte] = pSocket->pRx[(pSocket->uRxHead + uByte) % TCP_RX_SIZE];
			}
			pSocket->uRxHead = (pSocket->uRxHead + uTake) % TCP_RX_SIZE;
			pSocket->uRxCount -= uTake;
			if(bWasFull && !pSocket->bFinReceived && !pSocket->bReset)
			{
				SendAck(pSocket); //Tells the other side that it can send again.
			}
			return uTake;
		}
		if(pSocket->bFinReceived)
		{
			return 0;
		}
		if(pSocket->bReset || pSocket->uState == TCP_CLOSED)
		{
			return NET_ERROR;
		}
		if(!WaitPoll(uStart, uTimeout))
		{
			return NET_TIMEOUT;
		}
		if(!IsSame(pSocket, uUse) || !IsProcessRange((uintptr_t)pOut, uBytes, true))
		{
			return NET_ERROR;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::Close(uint uHandle, uint uProcess)
{
	if(uHandle >= UDP_HANDLE_BASE)
	{
		return UdpClose(uHandle, uProcess);
	}
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket)
	{
		return false;
	}
	pSocket->bOpen = false;
	pSocket->uStateTime = Now();

	switch(pSocket->uState)
	{
		case TCP_LISTEN:
			//And the connections that were not accepted yet.
			for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
			{
				TCPSOCKET *pChild = gSockets[uSocket];
				if(pChild->uState != TCP_FREE && pChild->uParent == uHandle && !pChild->bAccepted)
				{
					Reset(pChild, true);
				}
			}
			Release(pSocket);
			break;
		case TCP_ESTABLISHED:
		case TCP_CLOSE_WAIT:
			pSocket->bFinQueued = true;
			Output(pSocket);
			break;
		case TCP_CLOSED:
		case TCP_SYN_SENT:
			Release(pSocket);
			break;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Network::CloseProcess(uint uProcess)
{
	MutexGuard Guard(&gNetworkLock);
	UdpCloseProcess(uProcess);
	for(uint uSocket = 0; uSocket < gSocketCount; uSocket++)
	{
		if(gSockets[uSocket]->bOpen && gSockets[uSocket]->uProcess == uProcess)
		{
			Close(uSocket + 1, uProcess);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::GetPeer(uint uHandle, SYSNETPEER *pOut, uint uProcess)
{
	if(uHandle >= UDP_HANDLE_BASE)
	{
		return UdpGetPeer(uHandle, pOut, uProcess);
	}
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket)
	{
		return false;
	}
	pOut->uLocalIp = uIp;
	pOut->uLocalPort = pSocket->uLocalPort;
	pOut->uRemoteIp = pSocket->uRemoteIp;
	pOut->uRemotePort = pSocket->uRemotePort;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TCP_CPP_
#define _TCP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TCP connections, see Network.h.

    Simplifications: segments that arrive out of order are dropped (the other side sends them again), a lost segment
        makes everything after it be sent again ("go back N"), at once when three ACKs say that it is missing, and there is no
        congestion control: it sends as much as the window of the other side allows. That is fine in a local network.

    Every connection belongs to a lane, and everything here is done with the lock of that lane, see NetStack.h. A listening handle has no lane, because
        its connections come in all of them: it is a LISTENER, with gListenLock. That one is only held for moments, with or without the lock of a lane.

    A connection whose process closed it stays until the closing is done, or a while longer if the other side does not
        answer. A socket is made the first time it is needed and kept for the next one of its lane, only its buffers are freed when
        it is released: all of this runs in threads, those of the lanes and system calls, never in an interrupt.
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
#define TCP_DUPLICATES		3		//So many ACKs for the same byte mean that the segment there got lost.
#define TCP_TIME_WAIT		2000	//Much shorter than the standard, there is not much to wait for here.
#define TCP_ORPHAN_LIMIT	30000	//A closed connection that the other side does not finish is reset after this.
#define TCP_MAX_PENDING		16		//Connections that wait for Accept(), per listening handle.
#define TCP_LISTENERS		256
#define TCP_FIRST_PORT		49152	//For Connect(), up to 65535.
#define TCP_PORTS			16384

enum {
	TCP_FREE,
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
	//These stay when the socket is used again:
	NETLANE *pLane;
	uint uIndex;			//In pLane->pSockets, see Handle().
	uint uUse;				//Another number each time that the socket is used, see IsSame().
	WAITQUEUE Queue;		//The system calls that wait for something to happen here.
	uint uWaiters;			//How many.
	bool bTouched;			//It is in the list pLane->pTouched.
	struct _tag_TCP_Socket *pNextTouched;

	uint uState;			//The first of what Allocate() clears.
	uint uProcess;			//The process that has the handle.
	bool bOpen;				//The process has the handle.
	bool bAccepted;			//Was given out by Accept(), or made by Connect().
	bool bReset;			//Ended because of an error or a reset.
	bool bFinReceived;
	bool bFinQueued;		//The process closed it: send a FIN after the data.
	bool bFinSent;
	uint uParent;			//For connections that came to a listening handle: the index of its LISTENER + 1, and its uUse.
	uint uParentUse;
	bool bQueued;			//It is in LISTENER.uReady.

	uint uLocalPort;
	uint uRemoteIp;
	uint uRemotePort;

	uint uSendUnacked;		//The first byte that the other side has not confirmed.
	uint uSendNext;			//The next byte to send. Goes back when something was lost.
	uint uSendMax;			//After the last byte that was ever sent.
	uint uDuplicates;		//ACKs in a row that did not confirm anything new.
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
} TCPSOCKET;

typedef struct _tag_TCP_Listener {
	bool bOpen;
	uint uUse;				//Another number each time, like that of a socket.
	uint uProcess;
	uint uPort;
	WAITQUEUE Queue;		//Accept() waits here.
	uint uPending;			//Connections that were not accepted yet, also those that are still being made.
	uint uReady[TCP_MAX_PENDING]; //The handles of those that Accept() can take, and their uUse. Some can have ended since.
	uint uReadyUse[TCP_MAX_PENDING];
	uint uReadyFirst;
	uint uReadyCount;		//Never more than uPending.
} LISTENER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static LISTENER gListeners[TCP_LISTENERS];
static KLOCK gListenLock;
static volatile uint gInUse;				//Sockets of all lanes.
static volatile uint gNextPort;
static volatile uint gIssCounter;
static volatile uint gLastUse;

using namespace NetStack;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static inline bool Before(uint uA, uint uB) //Sequence numbers wrap around.
{
	return (int)(uA - uB) < 0;
}

//The system calls that wait for this socket look again, when the lock of the lane is given back.
static void Touch(TCPSOCKET *pSocket)
{
	if(!pSocket->bTouched)
	{
		pSocket->bTouched = true;
		pSocket->pNextTouched = pSocket->pLane->pTouched;
		pSocket->pLane->pTouched = pSocket;
	}
}

void NetStack::WakeTouched(NETLANE *pLane)
{
	while(pLane->pTouched)
	{
		TCPSOCKET *pSocket = pLane->pTouched;
		pLane->pTouched = pSocket->pNextTouched;
		pSocket->bTouched = false;
		if(pSocket->uWaiters)
		{
			Scheduler::WakeAll(&pSocket->Queue);
		}
	}
}

//Also when it has none anymore.
static void FreeBuffers(TCPSOCKET *pSocket)
{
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

static void SetState(TCPSOCKET *pSocket, uint uState)
{
	Touch(pSocket);
	pSocket->uState = uState;
	pSocket->uStateTime = Now();
	if(uState == TCP_TIME_WAIT_STATE && !pSocket->bOpen)
	{
		FreeBuffers(pSocket); //Everything was sent and nobody reads. With many short connections, most of them are in this state.
	}
}

static void StartTimer(TCPSOCKET *pSocket)
{
	pSocket->bTimer = true;
	pSocket->uTimerStart = Now();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The listening handles.

static uint LockListeners(void)
{
	return KLock_Acquire(&gListenLock);
}

static void UnlockListeners(uint uFlags)
{
	KLock_Release(&gListenLock, uFlags);
}

//Finds the listening handle of a port, for a new connection. Returns 0 if there is none, -1 if too many connections wait already. Else it is
//	pSocket->uParent for the connection, which counts as pending now. Everything that a connection needs to know about it is in *pOut.
static int ReserveListener(uint uPort, LISTENER *pOut)
{
	int iResult = 0;
	const uint uFlags = LockListeners();
	for(uint uListener = 0; uListener < TCP_LISTENERS && !iResult; uListener++)
	{
		LISTENER *pListener = &gListeners[uListener];
		if(pListener->bOpen && pListener->uPort == uPort)
		{
			iResult = (pListener->uPending < TCP_MAX_PENDING) ? (int)uListener + 1 : -1;
			if(iResult > 0)
			{
				pListener->uPending++;
				pOut->uProcess = pListener->uProcess;
				pOut->uUse = pListener->uUse;
			}
		}
	}
	UnlockListeners(uFlags);
	return iResult;
}

//A connection ended before Accept() could take it. Nothing if the listening handle is gone.
static void DropPending(uint uParent, uint uParentUse)
{
	const uint uFlags = LockListeners();
	LISTENER *pListener = &gListeners[uParent - 1];
	if(pListener->bOpen && pListener->uUse == uParentUse && pListener->uPending > 0)
	{
		pListener->uPending--;
	}
	UnlockListeners(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Release(TCPSOCKET *pSocket)
{
	Touch(pSocket);
	if(pSocket->uParent && !pSocket->bAccepted && !pSocket->bQueued)
	{
		DropPending(pSocket->uParent, pSocket->uParentUse);
	}
	pSocket->uParent = 0;
	if(pSocket->uState != TCP_FREE)
	{
		(void)AtomicAdd(&gInUse, (uint)-1);
	}
	pSocket->uState = TCP_FREE;
	pSocket->bOpen = false;
	pSocket->bTimer = false;
	FreeBuffers(pSocket);
}

//What the process calls it. LaneOf() and FromHandle() turn it around.
static uint Handle(const TCPSOCKET *pSocket)
{
	return 1 + pSocket->uIndex * NET_MAX_LANES + pSocket->pLane->uIndex;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::InitializeTcp(void)
{
	KLock_Init(&gListenLock, "listening", LOCK_RANK_NETWORK);
	gNextPort = GetTickCount();
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		Lanes[uLane].pSockets = (TCPSOCKET **)calloc(TCP_SOCKETS, sizeof(TCPSOCKET *));
		if(!Lanes[uLane].pSockets)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Fills in a socket of the lane for a new connection. False without memory.
static bool Prepare(TCPSOCKET *pSocket)
{
	byte *pRx = (byte *)malloc(TCP_RX_SIZE);
	byte *pTx = pRx ? (byte *)malloc(TCP_TX_SIZE) : NULL;
	if(!pTx)
	{
		if(pRx)
		{
			free(pRx);
		}
		return false;
	}
	memset(&pSocket->uState, 0, sizeof(TCPSOCKET) - ((byte *)&pSocket->uState - (byte *)pSocket));
	pSocket->uUse = AtomicAdd(&gLastUse, 1) + 1;
	pSocket->pRx = pRx;
	pSocket->pTx = pTx;
	pSocket->uMss = 536; //The standard when the other side does not say.
	pSocket->uRto = TCP_FIRST_RTO;
	pSocket->uStateTime = Now();
	return true;
}

//A free socket with its buffers, or NULL if TCP_SOCKETS are in use or there is no memory. The caller gives it a state at once.
static TCPSOCKET *Allocate(NETLANE *pLane)
{
	TCPSOCKET *pSocket = NULL;
	for(uint uSocket = 0; uSocket < pLane->uSocketCount && !pSocket; uSocket++)
	{
		pSocket = (pLane->pSockets[uSocket]->uState == TCP_FREE) ? pLane->pSockets[uSocket] : NULL;
	}
	if(!pSocket && pLane->uSocketCount < TCP_SOCKETS)
	{
		pSocket = (TCPSOCKET *)calloc(1, sizeof(TCPSOCKET)); //TCP_FREE.
		if(pSocket)
		{
			pSocket->pLane = pLane;
			pSocket->uIndex = pLane->uSocketCount;
			pLane->pSockets[pLane->uSocketCount++] = pSocket;
		}
	}
	if(!pSocket)
	{
		return NULL;
	}
	if(AtomicAdd(&gInUse, 1) >= TCP_SOCKETS || !Prepare(pSocket))
	{
		(void)AtomicAdd(&gInUse, (uint)-1);
		return NULL;
	}
	return pSocket;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint NewIss(void)
{
	return GetTickCount() * 250 + (AtomicAdd(&gIssCounter, 1) + 1) * 64000;
}

static TCPSOCKET *FindSocket(NETLANE *pLane, uint uRemoteIp, uint uRemotePort, uint uLocalPort)
{
	for(uint uSocket = 0; uSocket < pLane->uSocketCount; uSocket++)
	{
		TCPSOCKET *pCheck = pLane->pSockets[uSocket];
		if(pCheck->uState != TCP_FREE && pCheck->uState != TCP_CLOSED && pCheck->uLocalPort == uLocalPort
			&& pCheck->uRemoteIp == uRemoteIp && pCheck->uRemotePort == uRemotePort)
		{
			return pCheck;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SendRaw(NETLANE *pLane, uint uTo, uint uFromPort, uint uToPort, uint uSequence, uint uAck, byte uFlags, uint uWindow,
	const byte *pData, uint uBytes, bool bMssOption)
{
	byte *pFrame = pLane->TxFrame;
	const uint uFrom = uIp;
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

	uint uSum = ChecksumAdd(0, &uFrom, 4);
	uSum = ChecksumAdd(uSum, &uTo, 4);
	uSum += IPPROTO_TCP + uHeader + uBytes;
	pTcp->uChecksum = ChecksumEnd(ChecksumAdd(uSum, pTcp, uHeader + uBytes));

	SendIp(pFrame, uFrom, uTo, IPPROTO_TCP, uHeader + uBytes, pLane->uIndex);
}

static void SendSegment(TCPSOCKET *pSocket, byte uFlags, uint uSequence, const byte *pData, uint uBytes)
{
	SendRaw(pSocket->pLane, pSocket->uRemoteIp, pSocket->uLocalPort, pSocket->uRemotePort, uSequence, pSocket->uRecvNext, uFlags,
		TCP_RX_SIZE - pSocket->uRxCount, pData, uBytes, (uFlags & TCP_SYN) != 0);
}

static void SendAck(TCPSOCKET *pSocket)
{
	SendSegment(pSocket, TCP_ACK, pSocket->uSendMax, NULL, 0); //The other side takes no older sequence number.
}

//Everything before uNext was sent now. After going back, it can be less than what was sent before.
static void SentUpTo(TCPSOCKET *pSocket, uint uNext)
{
	pSocket->uSendNext = uNext;
	if(Before(pSocket->uSendMax, uNext))
	{
		pSocket->uSendMax = uNext;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sends the data that the window allows, then the FIN if the process closed the connection.
static void Output(TCPSOCKET *pSocket)
{
	if(pSocket->uState != TCP_ESTABLISHED && pSocket->uState != TCP_CLOSE_WAIT
		&& pSocket->uState != TCP_FIN_WAIT_1 && pSocket->uState != TCP_CLOSING && pSocket->uState != TCP_LAST_ACK)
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
		SentUpTo(pSocket, pSocket->uSendNext + uBytes);
		uOffset += uBytes;
		if(!pSocket->bTimer)
		{
			StartTimer(pSocket);
		}
	}

	//The window is closed and nothing is on the way. The ACK that opens it could get lost, so Retransmit() asks.
	if(uOffset == 0 && pSocket->uTxCount && !pSocket->bTimer)
	{
		StartTimer(pSocket);
	}

	if(pSocket->bFinQueued && uOffset == pSocket->uTxCount)
	{
		SendSegment(pSocket, TCP_ACK | TCP_FIN, pSocket->uSendNext, NULL, 0);
		SentUpTo(pSocket, pSocket->uSendNext + 1);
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
		SendSegment(pSocket, TCP_RST | TCP_ACK, pSocket->uSendMax, NULL, 0);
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
		//Go back: send the first unconfirmed segment again, the rest follows when it is confirmed. One byte if the window is closed: the answer
		//	says if it still is.
		uint uBytes = (pSocket->uTxCount > pSocket->uMss) ? pSocket->uMss : pSocket->uTxCount;
		uBytes = (uBytes > pSocket->uSendWindow) ? pSocket->uSendWindow : uBytes;
		uBytes = uBytes ? uBytes : 1;
		SendSegment(pSocket, TCP_ACK | TCP_PSH, pSocket->uSendUnacked, pSocket->pTx, uBytes);
		SentUpTo(pSocket, pSocket->uSendUnacked + uBytes);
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

void NetStack::TcpTimers(NETLANE *pLane)
{
	for(uint uSocket = 0; uSocket < pLane->uSocketCount; uSocket++)
	{
		TCPSOCKET *pSocket = pLane->pSockets[uSocket];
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
		else if(!pSocket->bOpen && pSocket->uState != TCP_FREE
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

//The first packet of a connection to a listening handle. Returns false if nothing listens there.
static bool AnswerSyn(NETLANE *pLane, const IPHEADER *pIp, const TCPHEADER *pTcp, uint uHeader)
{
	LISTENER Listener;
	const int iParent = ReserveListener(Swap16(pTcp->uToPort), &Listener);
	if(iParent <= 0)
	{
		return iParent < 0; //With too many it gets no answer, and asks again later.
	}
	TCPSOCKET *pSocket = Allocate(pLane);
	if(!pSocket)
	{
		DropPending(iParent, Listener.uUse);
		return true;
	}
	pSocket->uParent = iParent;
	pSocket->uParentUse = Listener.uUse;
	pSocket->uProcess = Listener.uProcess;
	pSocket->uLocalPort = Swap16(pTcp->uToPort);
	pSocket->uRemoteIp = pIp->uFrom;
	pSocket->uRemotePort = Swap16(pTcp->uFromPort);
	pSocket->uRecvNext = Swap32(pTcp->uSequence) + 1;
	pSocket->uSendUnacked = NewIss();
	pSocket->uSendNext = pSocket->uSendUnacked + 1;
	pSocket->uSendMax = pSocket->uSendNext;
	pSocket->uSendWindow = Swap16(pTcp->uWindow);
	pSocket->uMss = ParseMss(pTcp, uHeader);
	SetState(pSocket, TCP_SYN_RECEIVED);
	SendSegment(pSocket, TCP_SYN | TCP_ACK, pSocket->uSendUnacked, NULL, 0);
	StartTimer(pSocket);
	return true;
}

//The connection is made: Accept() can take it.
static void QueueReady(TCPSOCKET *pSocket)
{
	LISTENER *pListener = &gListeners[pSocket->uParent - 1];
	const uint uFlags = LockListeners();
	const bool bThere = pListener->bOpen && pListener->uUse == pSocket->uParentUse && pListener->uReadyCount < TCP_MAX_PENDING;
	if(bThere)
	{
		const uint uSlot = (pListener->uReadyFirst + pListener->uReadyCount++) % TCP_MAX_PENDING;
		pListener->uReady[uSlot] = Handle(pSocket);
		pListener->uReadyUse[uSlot] = pSocket->uUse;
		pSocket->bQueued = true;
	}
	UnlockListeners(uFlags);
	if(bThere) //Else Close() of the listening handle is about to reset it.
	{
		Scheduler::WakeAll(&pListener->Queue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void NetStack::ReceiveTcp(NETLANE *pLane, const IPHEADER *pIp, const byte *pData, uint uBytes)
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

	TCPSOCKET *pSocket = FindSocket(pLane, pIp->uFrom, uFromPort, uToPort);
	if(!pSocket)
	{
		if((uFlags & (TCP_SYN | TCP_ACK | TCP_RST)) == TCP_SYN && AnswerSyn(pLane, pIp, pTcp, uHeader))
		{
			return;
		}
		if(!(uFlags & TCP_RST)) //Nothing is there: say so.
		{
			if(uFlags & TCP_ACK)
			{
				SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, false);
			}
			else{
				const uint uLength = uPayload + ((uFlags & TCP_SYN) ? 1 : 0) + ((uFlags & TCP_FIN) ? 1 : 0);
				SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, 0, uSequence + uLength, TCP_RST | TCP_ACK, 0, NULL, 0, false);
			}
		}
		return;
	}
	Touch(pSocket);

	if(pSocket->uState == TCP_SYN_SENT)
	{
		if((uFlags & TCP_ACK) && uAck != pSocket->uSendNext)
		{
			if(!(uFlags & TCP_RST))
			{
				SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, false);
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
			SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, false);
			return;
		}
		pSocket->uSendUnacked = uAck;
		pSocket->bTimer = false;
		pSocket->uRetries = 0;
		pSocket->uRto = TCP_FIRST_RTO;
		SetState(pSocket, TCP_ESTABLISHED);
		QueueReady(pSocket);
	}

	//What the other side confirms.
	if(Before(pSocket->uSendUnacked, uAck) && !Before(pSocket->uSendMax, uAck))
	{
		uint uAcked = uAck - pSocket->uSendUnacked;
		const bool bFinAcked = pSocket->bFinQueued && uAcked == pSocket->uTxCount + 1;
		if(bFinAcked)
		{
			uAcked--;
		}
		uAcked = (uAcked > pSocket->uTxCount) ? pSocket->uTxCount : uAcked;
		memmove(pSocket->pTx, pSocket->pTx + uAcked, pSocket->uTxCount - uAcked);
		pSocket->uTxCount -= uAcked;
		pSocket->uSendUnacked = uAck;
		if(Before(pSocket->uSendNext, uAck)) //It had more than we thought.
		{
			pSocket->uSendNext = uAck;
		}
		pSocket->bFinSent = pSocket->bFinSent || bFinAcked;
		pSocket->uDuplicates = 0;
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
	else if(uAck == pSocket->uSendUnacked && pSocket->uTxCount)
	{
		if(uWindow == 0)
		{
			pSocket->uRetries = 0; //It is there, only its process does not read.
		}
		else if(uPayload == 0 && !(uFlags & TCP_FIN) && uWindow == pSocket->uSendWindow && pSocket->uSendNext != uAck
			&& ++pSocket->uDuplicates == TCP_DUPLICATES)
		{
			pSocket->uSendNext = uAck; //Output() sends all of it again.
			pSocket->bFinSent = false;
			StartTimer(pSocket);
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
		if(uPayload && pSocket->uState == TCP_FIN_WAIT_2 && !pSocket->bOpen)
		{
			Reset(pSocket, true); //Nobody will read it, so the other side can stop. It has everything from us.
			return;
		}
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
					case TCP_FIN_WAIT_1: SetState(pSocket, TCP_CLOSING); break; //Our FIN is not confirmed, or it would be TCP_FIN_WAIT_2.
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

//The lane of a handle, NULL if it can not be one of a connection.
static NETLANE *LaneOf(uint uHandle)
{
	const uint uLane = (uHandle - 1) % NET_MAX_LANES;
	return (uHandle && uHandle < LISTEN_HANDLE_BASE && uLane < uLanes && Lanes[uLane].pSockets) ? &Lanes[uLane] : NULL;
}

//With the lock of LaneOf().
static TCPSOCKET *FromHandle(uint uHandle, uint uProcess)
{
	const NETLANE *pLane = LaneOf(uHandle);
	const uint uIndex = (uHandle - 1) / NET_MAX_LANES;
	if(uIndex >= pLane->uSocketCount)
	{
		return NULL;
	}
	TCPSOCKET *pSocket = pLane->pSockets[uIndex];
	return (pSocket->uState != TCP_FREE && pSocket->bOpen && pSocket->uProcess == uProcess) ? pSocket : NULL;
}

//After WaitSocket(): another thread of the process can have closed the handle, and the socket can be another connection now.
static bool IsSame(const TCPSOCKET *pSocket, uint uUse)
{
	return pSocket->uUse == uUse && pSocket->bOpen && pSocket->uState != TCP_FREE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Waits until something happens to the socket. Gives the lock of the lane back meanwhile. False when the time since uStart is up or CTRL+C was pressed.
static bool WaitSocket(TCPSOCKET *pSocket, uint uStart, uint uTimeout)
{
	NETLANE *pLane = pSocket->pLane;
	const uint uSeen = pSocket->Queue.uGeneration;
	pSocket->uWaiters++;
	WakeTouched(pLane);
	Scheduler::Unlock(&pLane->Lock);
	const bool bResult = WaitSeen(&pSocket->Queue, uSeen, uStart, uTimeout);
	Scheduler::Lock(&pLane->Lock);
	pSocket->uWaiters--;
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Asks for a connection from this port, and waits for the answer. Returns the handle, 0 if there is no connection. *pbUsed: the port has one already.
static uint ConnectFrom(uint uLocalPort, uint uAddress, uint uPort, uint uStart, uint uTimeout, uint uProcess, bool *pbUsed)
{
	NETLANE *pLane = &Lanes[FlowLane(uAddress, uIp, Swap16(uPort), Swap16(uLocalPort))];
	LaneGuard Guard(pLane);
	*pbUsed = (FindSocket(pLane, uAddress, uPort, uLocalPort) != NULL);
	TCPSOCKET *pSocket = *pbUsed ? NULL : Allocate(pLane);
	if(!pSocket)
	{
		return 0;
	}
	pSocket->uProcess = uProcess;
	pSocket->bOpen = true;
	pSocket->bAccepted = true;
	pSocket->uLocalPort = uLocalPort;
	pSocket->uRemoteIp = uAddress;
	pSocket->uRemotePort = uPort;
	pSocket->uSendUnacked = NewIss();
	pSocket->uSendNext = pSocket->uSendUnacked + 1;
	pSocket->uSendMax = pSocket->uSendNext;
	SetState(pSocket, TCP_SYN_SENT);
	SendSegment(pSocket, TCP_SYN, pSocket->uSendUnacked, NULL, 0);
	StartTimer(pSocket);

	const uint uUse = pSocket->uUse;
	while(IsSame(pSocket, uUse) && pSocket->uState == TCP_SYN_SENT && WaitSocket(pSocket, uStart, uTimeout));
	if(!IsSame(pSocket, uUse))
	{
		return 0;
	}
	if(pSocket->uState == TCP_ESTABLISHED || pSocket->uState == TCP_CLOSE_WAIT)
	{
		return Handle(pSocket);
	}
	if(pSocket->uState == TCP_SYN_SENT)
	{
		SendSegment(pSocket, TCP_RST, pSocket->uSendNext, NULL, 0);
	}
	Release(pSocket);
	return 0;
}

uint Network::Connect(uint uAddress, uint uPort, uint uTimeout, uint uProcess)
{
	if(!uIp || !uPort || uPort > 65535)
	{
		return 0;
	}
	uAddress = RealAddress(uAddress);
	const uint uStart = Now();
	{
		MutexGuard Guard(&gNetworkLock);
		if(!NetStack::Resolve(uAddress, uTimeout))
		{
			return 0;
		}
	}
	uint uHandle = 0;
	bool bUsed = true;
	for(uint uTry = 0; uTry < 1000 && bUsed; uTry++)
	{
		const uint uLocalPort = TCP_FIRST_PORT + AtomicAdd(&gNextPort, 1) % TCP_PORTS;
		uHandle = ConnectFrom(uLocalPort, uAddress, uPort, uStart, uTimeout, uProcess, &bUsed);
	}
	return uHandle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Listen(uint uPort, uint uProcess)
{
	if(!Lanes[0].pSockets || !uPort || uPort > 65535)
	{
		return 0;
	}
	LISTENER *pFree = NULL;
	const uint uFlags = LockListeners();
	bool bTaken = false;
	for(uint uListener = 0; uListener < TCP_LISTENERS; uListener++)
	{
		LISTENER *pListener = &gListeners[uListener];
		bTaken = bTaken || (pListener->bOpen && pListener->uPort == uPort);
		pFree = (!pFree && !pListener->bOpen) ? pListener : pFree;
	}
	if(pFree && !bTaken)
	{
		pFree->uUse = AtomicAdd(&gLastUse, 1) + 1;
		pFree->uProcess = uProcess;
		pFree->uPort = uPort;
		pFree->uPending = 0;
		pFree->uReadyFirst = 0;
		pFree->uReadyCount = 0;
		pFree->bOpen = true;
	}
	UnlockListeners(uFlags);
	return (pFree && !bTaken) ? LISTEN_HANDLE_BASE + (uint)(pFree - gListeners) : 0;
}

//The listening handle of a process, NULL if it is none. With gListenLock.
static LISTENER *ListenerOf(uint uHandle, uint uProcess)
{
	if(uHandle < LISTEN_HANDLE_BASE || uHandle >= LISTEN_HANDLE_BASE + TCP_LISTENERS)
	{
		return NULL;
	}
	LISTENER *pListener = &gListeners[uHandle - LISTEN_HANDLE_BASE];
	return (pListener->bOpen && pListener->uProcess == uProcess) ? pListener : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives a connection that was ready to the process. False if it has ended meanwhile.
static bool TakeReady(uint uHandle, uint uUse, uint uProcess)
{
	NETLANE *pLane = LaneOf(uHandle);
	LaneGuard Guard(pLane);
	TCPSOCKET *pSocket = pLane->pSockets[(uHandle - 1) / NET_MAX_LANES];
	if(pSocket->uUse != uUse || pSocket->bAccepted || (pSocket->uState != TCP_ESTABLISHED && pSocket->uState != TCP_CLOSE_WAIT))
	{
		return false;
	}
	pSocket->bAccepted = true;
	pSocket->bOpen = true;
	pSocket->uProcess = uProcess;
	return true;
}

uint Network::Accept(uint uHandle, uint uTimeout, uint uProcess)
{
	const uint uStart = Now();
	uint uListenerUse = 0;
	for(;;)
	{
		uint uReady = 0, uReadyUse = 0, uSeen = 0;
		const uint uFlags = LockListeners();
		LISTENER *pListener = ListenerOf(uHandle, uProcess);
		if(pListener && uListenerUse && pListener->uUse != uListenerUse)
		{
			pListener = NULL; //Closed while this waited, and it is another one now.
		}
		if(pListener)
		{
			uListenerUse = pListener->uUse;
			uSeen = pListener->Queue.uGeneration;
			if(pListener->uReadyCount)
			{
				uReady = pListener->uReady[pListener->uReadyFirst];
				uReadyUse = pListener->uReadyUse[pListener->uReadyFirst];
				pListener->uReadyFirst = (pListener->uReadyFirst + 1) % TCP_MAX_PENDING;
				pListener->uReadyCount--;
				pListener->uPending--;
			}
		}
		UnlockListeners(uFlags);

		if(!pListener)
		{
			return 0;
		}
		if(uReady && TakeReady(uReady, uReadyUse, uProcess))
		{
			return uReady;
		}
		if(!uReady && !WaitSeen(&pListener->Queue, uSeen, uStart, uTimeout))
		{
			return 0;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Send(uint uHandle, const void *pIn, uint uBytes, uint uProcess)
{
	NETLANE *pLane = LaneOf(uHandle);
	if(!pLane)
	{
		return NET_ERROR;
	}
	LaneGuard Guard(pLane);
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket || !IsProcessRange((uintptr_t)pIn, uBytes, false)) //The pixels of a window can go away until this has the lock.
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
		else if(!WaitSocket(pSocket, uStart, 60000) || !IsSame(pSocket, uUse) //The buffer is full: wait for the other side.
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
	NETLANE *pLane = LaneOf(uHandle);
	if(!pLane)
	{
		return NET_ERROR;
	}
	LaneGuard Guard(pLane);
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket || !uBytes || !IsProcessRange((uintptr_t)pOut, uBytes, true))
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
		if(!WaitSocket(pSocket, uStart, uTimeout))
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

//The process has no handle anymore. With the lock of the lane.
static void CloseSocket(TCPSOCKET *pSocket)
{
	pSocket->bOpen = false;
	pSocket->uStateTime = Now();
	Touch(pSocket);
	switch(pSocket->uState)
	{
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
}

static bool CloseListener(uint uHandle, uint uProcess)
{
	const uint uFlags = LockListeners();
	LISTENER *pListener = ListenerOf(uHandle, uProcess);
	const uint uUse = pListener ? pListener->uUse : 0;
	if(pListener)
	{
		pListener->bOpen = false;
	}
	UnlockListeners(uFlags);
	if(!pListener)
	{
		return false;
	}
	Scheduler::WakeAll(&pListener->Queue);

	//And the connections that were not accepted yet. A lane that found the listening handle before it was closed has its lock until the
	//	connection is there, so none is missed.
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		NETLANE *pLane = &Lanes[uLane];
		LaneGuard Guard(pLane);
		for(uint uSocket = 0; uSocket < pLane->uSocketCount; uSocket++)
		{
			TCPSOCKET *pChild = pLane->pSockets[uSocket];
			if(pChild->uState != TCP_FREE && !pChild->bAccepted && pChild->uParent == uHandle - LISTEN_HANDLE_BASE + 1 && pChild->uParentUse == uUse)
			{
				Reset(pChild, true);
			}
		}
	}
	return true;
}

bool Network::Close(uint uHandle, uint uProcess)
{
	if(uHandle >= UDP_HANDLE_BASE)
	{
		MutexGuard Guard(&gNetworkLock);
		return UdpClose(uHandle, uProcess);
	}
	if(uHandle >= LISTEN_HANDLE_BASE)
	{
		return CloseListener(uHandle, uProcess);
	}
	NETLANE *pLane = LaneOf(uHandle);
	if(!pLane)
	{
		return false;
	}
	LaneGuard Guard(pLane);
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket)
	{
		return false;
	}
	CloseSocket(pSocket);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Network::CloseProcess(uint uProcess)
{
	{
		MutexGuard Guard(&gNetworkLock);
		UdpCloseProcess(uProcess);
	}
	if(!Lanes[0].pSockets)
	{
		return; //No network.
	}
	for(uint uListener = 0; uListener < TCP_LISTENERS; uListener++)
	{
		if(gListeners[uListener].bOpen && gListeners[uListener].uProcess == uProcess)
		{
			(void)CloseListener(LISTEN_HANDLE_BASE + uListener, uProcess);
		}
	}
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		NETLANE *pLane = &Lanes[uLane];
		LaneGuard Guard(pLane);
		for(uint uSocket = 0; uSocket < pLane->uSocketCount; uSocket++)
		{
			TCPSOCKET *pSocket = pLane->pSockets[uSocket];
			if(pSocket->uState != TCP_FREE && pSocket->bOpen && pSocket->uProcess == uProcess)
			{
				CloseSocket(pSocket);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::GetPeer(uint uHandle, SYSNETPEER *pOut, uint uProcess)
{
	if(uHandle >= UDP_HANDLE_BASE)
	{
		MutexGuard Guard(&gNetworkLock);
		return IsProcessRange((uintptr_t)pOut, sizeof(SYSNETPEER), true) && UdpGetPeer(uHandle, pOut, uProcess);
	}
	if(uHandle >= LISTEN_HANDLE_BASE)
	{
		MutexGuard Guard(&gNetworkLock); //Only for the memory of the process, see LockAll().
		const uint uFlags = LockListeners();
		const LISTENER *pListener = ListenerOf(uHandle, uProcess);
		const uint uPort = pListener ? pListener->uPort : 0;
		UnlockListeners(uFlags);
		if(!uPort || !IsProcessRange((uintptr_t)pOut, sizeof(SYSNETPEER), true))
		{
			return false;
		}
		memset(pOut, 0, sizeof(SYSNETPEER));
		pOut->uLocalIp = uIp;
		pOut->uLocalPort = uPort;
		return true;
	}
	NETLANE *pLane = LaneOf(uHandle);
	if(!pLane)
	{
		return false;
	}
	LaneGuard Guard(pLane);
	TCPSOCKET *pSocket = FromHandle(uHandle, uProcess);
	if(!pSocket || !IsProcessRange((uintptr_t)pOut, sizeof(SYSNETPEER), true))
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

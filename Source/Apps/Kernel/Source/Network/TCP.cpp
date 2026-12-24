////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TCP_CPP_
#define _TCP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TCP connections, see Network.h.

    Receiving: the buffer starts small and grows while the process reads fast, up to TCP_RX_MAX. A window above 64 KB needs the option "window
        scale", which both sides must have in their SYN. Segments that arrive after a lost one are kept in the buffer, at the place where
        they belong, and the ACKs say which ones are there ("SACK"), so the other side only has to send the lost one again.

    Sending: the buffer grows, too. How much is on the way at once is limited by the window of the other side and by our own guess of what the
        line can take ("congestion window", RFC 5681): it grows with every ACK, and is halved when something got lost. The SACKs of the other
        side say what is missing, and only that is sent again (RFC 6675). Without SACKs, three ACKs for the same byte say that the segment there is
        missing. When no ACK comes in time, it starts again after the last confirmed byte. That time is measured (RFC 6298).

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

#define TCP_SOCKETS			16384	//At most, for the whole system. Each one in use has TCP_RX_SIZE + TCP_TX_SIZE, or more if it is fast.
#define TCP_RX_SIZE			16384	//At first, see GrowReceiveBuffer().
#define TCP_RX_MAX			262144	//The buffer doubles until it has this size,
#define TCP_RX_UNSCALED		65536	//	or this one if the other side does not know the option "window scale".
#define TCP_RX_SHIFT		3		//What our windows are divided by: 65535 << 3 is more than TCP_RX_MAX.
#define TCP_GROW_TIME		500		//It doubles when the process reads half of its size within so many milliseconds.
#define TCP_GROW_SHARE		16		//All buffers together get at most 1/16 of the memory for growing,
#define TCP_GROW_MOST		0x40000000u	//	and never more than this.
#define TCP_MAX_RANGES		32		//Received parts with gaps before them, for each connection.
#define TCP_MAX_SACKS		4		//More do not fit in the options.
#define TCP_MAX_OPTIONS		40
#define TCP_TX_SIZE			16384	//At first, see GrowSendBuffer().
#define TCP_TX_MAX			262144
#define TCP_MSS				(IP_MAX_DATA - sizeof(TCPHEADER))	//1460.
#define TCP_FIRST_WINDOW	(10 * TCP_MSS)	//The congestion window of a new connection (RFC 6928).
#define TCP_FIRST_RTO		1000	//Until the time of a round trip was measured.
#define TCP_MIN_RTO			300		//The other side can take up to 200 ms for an ACK.
#define TCP_MAX_RTO			8000
#define TCP_MAX_RETRIES		10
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

typedef struct _tag_TCP_Range { //Sequence numbers.
	uint uStart;
	uint uEnd;				//After the last byte.
} TCPRANGE;

typedef struct _tag_TCP_Range_List { //In order, with gaps between them.
	TCPRANGE Ranges[TCP_MAX_RANGES];
	uint uCount;
	uint uLast;				//A byte of the one that changed last.
} TCPRANGELIST;

typedef struct _tag_TCP_Ring { //A buffer whose end continues at its start.
	byte *pData;
	uint uSize;
	uint uHead;				//Where the first byte is.
	uint uCount;
} TCPRING;

typedef struct _tag_TCP_Options { //Of a received segment.
	uint uMss;
	int iShift;				//Window scale, -1 without it.
	bool bSack;				//It understands SACKs.
} TCPOPTIONS;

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
	bool bRecovering;		//Lost segments are being sent again, until uRecover is confirmed.
	uint uRecover;			//	Until then, ACKs that ask for something do not mean a new loss.
	uint uResent;			//While recovering: what is missing before this was sent again.
	TCPRANGELIST Sacked;	//What the other side has after uSendUnacked.
	uint uLostEdge;			//What is missing before this is lost, see TakeSacks().
	uint uCongestion;		//The congestion window: how much the line can take, in bytes.
	uint uSlowStart;		//Below this it doubles with every round trip, above it grows by one segment.
	uint uGrowBytes;		//Confirmed since it last grew.
	uint uLastSend;			//When data was sent the last time.
	bool bMeasuring;		//The time until uMeasureEnd is confirmed is measured.
	uint uMeasureEnd;
	uint uMeasureStart;
	uint uRoundTrip;		//Smoothed, in 1/8 ms. 0 if it was never measured.
	uint uVariation;		//How much it varies, in 1/4 ms.
	uint uSendWindow;		//How many bytes after uSendUnacked the other side can take.
	uint uRecvNext;			//The next byte that we expect.
	uint uMss;
	bool bScaled;			//Both sides have the option "window scale".
	uint uSendShift;		//What the windows of the other side are multiplied by.
	bool bSack;				//The other side understands SACKs.

	TCPRING Rx;				//Received bytes that the process has not read. After them is the place for those of Early.
	uint uRecvEdge;			//The end of the window that the other side knows.
	uint uReadStart;		//How much the process read since then, see GrowReceiveBuffer().
	uint uReadBytes;
	TCPRANGELIST Early;		//What arrived after uRecvNext. There is a gap before each part.
	bool bFinSeen;			//A FIN arrived, maybe before the data in front of it. bFinReceived when that is there, too.
	uint uFinSequence;
	TCPRING Tx;				//The bytes from uSendUnacked on, sent or not.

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
static volatile uint gGrown;				//Bytes that all buffers have more than TCP_RX_SIZE and TCP_TX_SIZE.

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

static void FreeRing(TCPRING *pRing, uint uFirstSize)
{
	if(pRing->pData) //The kernel's free() does not take NULL.
	{
		free(pRing->pData);
		(void)AtomicAdd(&gGrown, uFirstSize - pRing->uSize);
	}
	pRing->pData = NULL;
}

//Also when it has none anymore.
static void FreeBuffers(TCPSOCKET *pSocket)
{
	FreeRing(&pSocket->Rx, TCP_RX_SIZE);
	FreeRing(&pSocket->Tx, TCP_TX_SIZE);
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
	pSocket->Rx.pData = pRx;
	pSocket->Rx.uSize = TCP_RX_SIZE;
	pSocket->Tx.pData = pTx;
	pSocket->Tx.uSize = TCP_TX_SIZE;
	pSocket->uCongestion = TCP_FIRST_WINDOW;
	pSocket->uSlowStart = TCP_TX_MAX;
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
//The buffers.

//Copies to the ring, uOffset bytes after its head. The caller checks that there is room.
static void CopyIn(TCPRING *pRing, uint uOffset, const byte *pData, uint uBytes)
{
	const uint uStart = (pRing->uHead + uOffset) % pRing->uSize;
	const uint uFirst = (uBytes > pRing->uSize - uStart) ? pRing->uSize - uStart : uBytes;
	memcpy(pRing->pData + uStart, pData, uFirst);
	memcpy(pRing->pData, pData + uFirst, uBytes - uFirst); //What is after the end of the ring.
}

static void CopyOut(const TCPRING *pRing, uint uOffset, byte *pOut, uint uBytes)
{
	const uint uStart = (pRing->uHead + uOffset) % pRing->uSize;
	const uint uFirst = (uBytes > pRing->uSize - uStart) ? pRing->uSize - uStart : uBytes;
	memcpy(pOut, pRing->pData + uStart, uFirst);
	memcpy(pOut + uFirst, pRing->pData, uBytes - uFirst);
}

//Takes bytes away from the head.
static void DropBytes(TCPRING *pRing, uint uBytes)
{
	pRing->uHead = (pRing->uHead + uBytes) % pRing->uSize;
	pRing->uCount -= uBytes;
}

//Doubles a ring. If there is no memory for that, it stays as it is, and works, too.
static void DoubleRing(TCPRING *pRing)
{
	const uint uOld = pRing->uSize;
	const ui64 uShare = (ui64)(Mem->Pages.uCount - Mem->Pages.uHardware) * MEMORY_PAGE_SIZE / TCP_GROW_SHARE;
	const ui64 uLimit = (uShare > TCP_GROW_MOST) ? TCP_GROW_MOST : uShare;
	byte *pNew = ((ui64)AtomicAdd(&gGrown, uOld) + uOld <= uLimit) ? (byte *)malloc(uOld * 2) : NULL;
	if(!pNew)
	{
		(void)AtomicAdd(&gGrown, (uint)-uOld);
		return;
	}
	CopyOut(pRing, 0, pNew, uOld); //All of it: there can be something after uCount, see TCPSOCKET.Early.
	free(pRing->pData);
	pRing->pData = pNew;
	pRing->uSize = uOld * 2;
	pRing->uHead = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Lists of ranges.

//Adds a range. Joins it with those that it touches. False if there are too many.
static bool AddRange(TCPRANGELIST *pList, uint uStart, uint uEnd)
{
	TCPRANGE *pRanges = pList->Ranges;
	uint uFirst = 0;
	while(uFirst < pList->uCount && Before(pRanges[uFirst].uEnd, uStart))
	{
		uFirst++;
	}
	uint uAfter = uFirst; //After the last one that it touches.
	pList->uLast = uStart;
	while(uAfter < pList->uCount && !Before(uEnd, pRanges[uAfter].uStart))
	{
		uStart = Before(pRanges[uAfter].uStart, uStart) ? pRanges[uAfter].uStart : uStart;
		uEnd = Before(uEnd, pRanges[uAfter].uEnd) ? pRanges[uAfter].uEnd : uEnd;
		uAfter++;
	}
	if(uAfter == uFirst && pList->uCount == TCP_MAX_RANGES)
	{
		return false;
	}
	memmove(&pRanges[uFirst + 1], &pRanges[uAfter], (pList->uCount - uAfter) * sizeof(TCPRANGE));
	pList->uCount = pList->uCount - (uAfter - uFirst) + 1;
	pRanges[uFirst].uStart = uStart;
	pRanges[uFirst].uEnd = uEnd;
	return true;
}

//Everything before uNext is there now. Removes the ranges that are no longer after a gap. Returns the end of the last one of them, or uNext.
static uint DropRanges(TCPRANGELIST *pList, uint uNext)
{
	uint uDone = 0;
	while(uDone < pList->uCount && !Before(uNext, pList->Ranges[uDone].uStart))
	{
		uNext = Before(uNext, pList->Ranges[uDone].uEnd) ? pList->Ranges[uDone].uEnd : uNext;
		uDone++;
	}
	pList->uCount -= uDone;
	memmove(pList->Ranges, &pList->Ranges[uDone], pList->uCount * sizeof(TCPRANGE));
	return uNext;
}

//How many bytes from uStart to uEnd are in no range.
static uint MissingBytes(const TCPRANGELIST *pList, uint uStart, uint uEnd)
{
	if(!Before(uStart, uEnd))
	{
		return 0;
	}
	uint uMissing = uEnd - uStart;
	for(uint uRange = 0; uRange < pList->uCount; uRange++)
	{
		const uint uFrom = Before(pList->Ranges[uRange].uStart, uStart) ? uStart : pList->Ranges[uRange].uStart;
		const uint uTo = Before(uEnd, pList->Ranges[uRange].uEnd) ? uEnd : pList->Ranges[uRange].uEnd;
		uMissing -= Before(uFrom, uTo) ? uTo - uFrom : 0;
	}
	return uMissing;
}

//The first byte from uNext on that is in no range. *pEnd is where the range after it starts, unless that is after *pEnd.
static uint NextMissing(const TCPRANGELIST *pList, uint uNext, uint *pEnd)
{
	for(uint uRange = 0; uRange < pList->uCount; uRange++)
	{
		const TCPRANGE *pRange = &pList->Ranges[uRange];
		if(Before(uNext, pRange->uStart))
		{
			*pEnd = Before(pRange->uStart, *pEnd) ? pRange->uStart : *pEnd;
			break;
		}
		uNext = Before(uNext, pRange->uEnd) ? pRange->uEnd : uNext;
	}
	return uNext;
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
	const byte *pData, uint uBytes, const byte *pOptions, uint uOptions)
{
	byte *pFrame = pLane->TxFrame;
	const uint uFrom = uIp;
	TCPHEADER *pTcp = (TCPHEADER *)(pFrame + IP_DATA_OFFSET);
	const uint uHeader = sizeof(TCPHEADER) + uOptions; //A multiple of 4.

	pTcp->uFromPort = Swap16(uFromPort);
	pTcp->uToPort = Swap16(uToPort);
	pTcp->uSequence = Swap32(uSequence);
	pTcp->uAck = Swap32(uAck);
	pTcp->uOffset = (uHeader / 4) << 4;
	pTcp->uFlags = uFlags;
	pTcp->uWindow = Swap16(uWindow > 65535 ? 65535 : uWindow);
	pTcp->uChecksum = 0;
	pTcp->uUrgent = 0;
	if(uOptions)
	{
		memcpy((byte *)pTcp + sizeof(TCPHEADER), pOptions, uOptions);
	}
	if(uBytes && pData != (byte *)pTcp + uHeader) //SendData() has it there already.
	{
		memcpy((byte *)pTcp + uHeader, pData, uBytes);
	}

	uint uSum = ChecksumAdd(0, &uFrom, 4);
	uSum = ChecksumAdd(uSum, &uTo, 4);
	uSum += IPPROTO_TCP + uHeader + uBytes;
	pTcp->uChecksum = ChecksumEnd(ChecksumAdd(uSum, pTcp, uHeader + uBytes));

	SendIp(pFrame, uFrom, uTo, IPPROTO_TCP, uHeader + uBytes, pLane->uIndex);
}

//The options of a SYN: the segment size, and what else we can do. An answer only has what the other side can do, too.
static uint SynOptions(const TCPSOCKET *pSocket, bool bAnswer, byte *pOut)
{
	uint uBytes = 0;
	pOut[uBytes++] = 2;
	pOut[uBytes++] = 4;
	pOut[uBytes++] = TCP_MSS >> 8;
	pOut[uBytes++] = TCP_MSS & 0xFF;
	if(!bAnswer || pSocket->bScaled)
	{
		pOut[uBytes++] = 1; //Only fills up to 4 bytes.
		pOut[uBytes++] = 3;
		pOut[uBytes++] = 3;
		pOut[uBytes++] = TCP_RX_SHIFT;
	}
	if(!bAnswer || pSocket->bSack)
	{
		pOut[uBytes++] = 1;
		pOut[uBytes++] = 1;
		pOut[uBytes++] = 4;
		pOut[uBytes++] = 2;
	}
	return uBytes;
}

//Adds a range to the option SACK. A FIN counts as a byte.
static uint AddSack(const TCPSOCKET *pSocket, const TCPRANGE *pRange, byte *pOut)
{
	const bool bFin = pSocket->bFinSeen && pRange->uEnd == pSocket->uFinSequence;
	const uint uNumbers[2] = { Swap32(pRange->uStart), Swap32(pRange->uEnd + (bFin ? 1 : 0)) };
	memcpy(pOut, uNumbers, sizeof(uNumbers));
	return sizeof(uNumbers);
}

//The option that says what arrived after a gap: the range that changed last, then the others from the first one on.
static uint SackOptions(const TCPSOCKET *pSocket, byte *pOut)
{
	if(!pSocket->bSack || !pSocket->Early.uCount)
	{
		return 0;
	}
	uint uLast = 0;
	for(uint uRange = 0; uRange < pSocket->Early.uCount; uRange++)
	{
		uLast = !Before(pSocket->Early.uLast, pSocket->Early.Ranges[uRange].uStart) ? uRange : uLast;
	}
	uint uBytes = 4 + AddSack(pSocket, &pSocket->Early.Ranges[uLast], pOut + 4);
	for(uint uRange = 0; uRange < pSocket->Early.uCount && uBytes < 4 + TCP_MAX_SACKS * sizeof(TCPRANGE); uRange++)
	{
		if(uRange != uLast)
		{
			uBytes += AddSack(pSocket, &pSocket->Early.Ranges[uRange], pOut + uBytes);
		}
	}
	pOut[0] = 1;
	pOut[1] = 1;
	pOut[2] = 5;
	pOut[3] = uBytes - 2;
	return uBytes;
}

//The window for the next segment, in bytes. Without SACKs, its end stays where it is while something is missing: an ACK then only counts as a
//	question for the missing segment if the window is the same as before.
static uint ReceiveWindow(const TCPSOCKET *pSocket)
{
	const uint uFree = pSocket->Rx.uSize - pSocket->Rx.uCount;
	const uint uKnown = pSocket->uRecvEdge - pSocket->uRecvNext;
	return (pSocket->Early.uCount && !pSocket->bSack && uKnown < uFree) ? uKnown : uFree;
}

static void SendSegment(TCPSOCKET *pSocket, byte uFlags, uint uSequence, const byte *pData, uint uBytes)
{
	byte Options[TCP_MAX_OPTIONS];
	uint uOptions = 0;
	uint uShift = pSocket->bScaled ? TCP_RX_SHIFT : 0;
	if(uFlags & TCP_SYN)
	{
		uOptions = SynOptions(pSocket, (uFlags & TCP_ACK) != 0, Options);
		uShift = 0; //The window of a SYN is never scaled.
	}
	else if(!uBytes && !(uFlags & TCP_RST)) //With data there may be no room. There is always an ACK without data, too.
	{
		uOptions = SackOptions(pSocket, Options);
	}
	uint uWindow = ReceiveWindow(pSocket) >> uShift;
	uWindow = (uWindow > 65535) ? 65535 : uWindow;
	pSocket->uRecvEdge = pSocket->uRecvNext + (uWindow << uShift);
	SendRaw(pSocket->pLane, pSocket->uRemoteIp, pSocket->uLocalPort, pSocket->uRemotePort, uSequence, pSocket->uRecvNext, uFlags,
		uWindow, pData, uBytes, Options, uOptions);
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
//Sending data.

//Sends uBytes of the buffer, whether they were sent before or not.
static void SendData(TCPSOCKET *pSocket, uint uSequence, uint uBytes)
{
	byte *pData = pSocket->pLane->TxFrame + IP_DATA_OFFSET + sizeof(TCPHEADER); //It has no options, so this is the place.
	CopyOut(&pSocket->Tx, uSequence - pSocket->uSendUnacked, pData, uBytes);
	SendSegment(pSocket, TCP_ACK | TCP_PSH, uSequence, pData, uBytes);
	pSocket->uLastSend = Now();
}

//How much is on the way, in bytes: what was sent and did not arrive, without what got lost.
static uint OnTheWay(const TCPSOCKET *pSocket)
{
	const uint uSent = pSocket->uSendNext - pSocket->uSendUnacked;
	if(!pSocket->bSack)
	{
		const uint uArrived = pSocket->uDuplicates * pSocket->uMss; //Each of these ACKs is the answer to a segment.
		return (uArrived < uSent) ? uSent - uArrived : 0;
	}
	const uint uMissing = MissingBytes(&pSocket->Sacked, pSocket->uSendUnacked, pSocket->uSendNext);
	return pSocket->bRecovering ? uMissing - MissingBytes(&pSocket->Sacked, pSocket->uResent, pSocket->uLostEdge) : uMissing;
}

//Sends the first segment that is not confirmed again, or the FIN. Returns how many bytes of data that were.
static uint ResendFirst(TCPSOCKET *pSocket)
{
	pSocket->bMeasuring = false; //The ACK could be for either of them.
	if(!pSocket->Tx.uCount)
	{
		SendSegment(pSocket, TCP_ACK | TCP_FIN, pSocket->uSendUnacked, NULL, 0);
		return 0;
	}
	uint uBytes = (pSocket->Tx.uCount > pSocket->uMss) ? pSocket->uMss : pSocket->Tx.uCount;
	const uint uSent = pSocket->uSendMax - pSocket->uSendUnacked;
	uBytes = (uSent && uBytes > uSent) ? uSent : uBytes;
	uBytes = (uBytes > pSocket->uSendWindow) ? pSocket->uSendWindow : uBytes;
	uBytes = uBytes ? uBytes : 1; //If the window is closed: the answer says if it still is.
	SendData(pSocket, pSocket->uSendUnacked, uBytes);
	return uBytes;
}

//While recovering: sends what is lost again, as much as the line can take.
static void ResendLost(TCPSOCKET *pSocket)
{
	uint uOnTheWay = OnTheWay(pSocket);
	while(uOnTheWay + pSocket->uMss <= pSocket->uCongestion)
	{
		uint uEnd = pSocket->uLostEdge;
		const uint uStart = NextMissing(&pSocket->Sacked, pSocket->uResent, &uEnd);
		if(!Before(uStart, uEnd))
		{
			return;
		}
		const uint uBytes = (uEnd - uStart > pSocket->uMss) ? pSocket->uMss : uEnd - uStart;
		SendData(pSocket, uStart, uBytes);
		pSocket->uResent = uStart + uBytes;
		uOnTheWay += uBytes;
	}
}

//Sends what the window of the other side and the line allow, then the FIN if the process closed the connection.
static void Output(TCPSOCKET *pSocket)
{
	if(pSocket->uState != TCP_ESTABLISHED && pSocket->uState != TCP_CLOSE_WAIT
		&& pSocket->uState != TCP_FIN_WAIT_1 && pSocket->uState != TCP_CLOSING && pSocket->uState != TCP_LAST_ACK)
	{
		return;
	}
	if(pSocket->bRecovering && pSocket->bSack)
	{
		ResendLost(pSocket);
	}
	if(pSocket->bFinSent)
	{
		return; //Everything was sent.
	}
	if(pSocket->uSendNext == pSocket->uSendUnacked && Now() - pSocket->uLastSend > pSocket->uRto && pSocket->uCongestion > TCP_FIRST_WINDOW)
	{
		pSocket->uCongestion = TCP_FIRST_WINDOW; //After a pause, nobody knows anymore what the line can take.
	}

	uint uOnTheWay = OnTheWay(pSocket);
	const uint uDataEnd = pSocket->uSendUnacked + pSocket->Tx.uCount;
	const uint uWindowEnd = pSocket->uSendUnacked + pSocket->uSendWindow;
	while(Before(pSocket->uSendNext, uDataEnd) && Before(pSocket->uSendNext, uWindowEnd))
	{
		uint uEnd = uDataEnd;
		if(Before(pSocket->uSendNext, pSocket->uSendMax)) //It went back: the other side can have some of this.
		{
			SentUpTo(pSocket, NextMissing(&pSocket->Sacked, pSocket->uSendNext, &uEnd));
			if(!Before(pSocket->uSendNext, uDataEnd))
			{
				pSocket->uSendNext = uDataEnd; //It even had the FIN.
				break;
			}
		}
		uint uBytes = uEnd - pSocket->uSendNext;
		uBytes = (uBytes > pSocket->uMss) ? pSocket->uMss : uBytes;
		if(uOnTheWay && (uOnTheWay + uBytes > pSocket->uCongestion || Before(uWindowEnd, pSocket->uSendNext + uBytes)))
		{
			break; //The next ACK makes room. That is better than many small segments.
		}
		const uint uRoom = Before(pSocket->uSendNext, uWindowEnd) ? uWindowEnd - pSocket->uSendNext : 0;
		if(!uRoom)
		{
			break;
		}
		uBytes = (uBytes > uRoom) ? uRoom : uBytes;
		if(!pSocket->bMeasuring && pSocket->uSendNext == pSocket->uSendMax)
		{
			pSocket->bMeasuring = true;
			pSocket->uMeasureEnd = pSocket->uSendNext + uBytes;
			pSocket->uMeasureStart = Now();
		}
		SendData(pSocket, pSocket->uSendNext, uBytes);
		SentUpTo(pSocket, pSocket->uSendNext + uBytes);
		uOnTheWay += uBytes;
		if(!pSocket->bTimer)
		{
			StartTimer(pSocket);
		}
	}

	//The window is closed and nothing is on the way. The ACK that opens it could get lost, so Retransmit() asks.
	if(pSocket->uSendNext == pSocket->uSendUnacked && pSocket->Tx.uCount && !pSocket->bTimer)
	{
		StartTimer(pSocket);
	}

	if(pSocket->bFinQueued && pSocket->uSendNext == uDataEnd)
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

//The process has more to send than there is room for. The buffer must have everything that is on the way, and what is sent next: it doubles when
//	that is more than it can have.
static void GrowSendBuffer(TCPSOCKET *pSocket)
{
	const uint uUseful = (pSocket->uCongestion < pSocket->uSendWindow) ? pSocket->uCongestion : pSocket->uSendWindow;
	if(pSocket->Tx.uSize < TCP_TX_MAX && uUseful > pSocket->Tx.uSize / 2 && pSocket->uRemoteIp != uIp) //To itself it is fast enough.
	{
		DoubleRing(&pSocket->Tx);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the ACKs say about the line.

//A round trip took uTime milliseconds. RFC 6298.
static void MeasuredRoundTrip(TCPSOCKET *pSocket, uint uTime)
{
	pSocket->bMeasuring = false;
	if(!pSocket->uRoundTrip)
	{
		pSocket->uRoundTrip = uTime * 8;
		pSocket->uVariation = uTime * 2;
	}
	else{
		const uint uOld = pSocket->uRoundTrip / 8;
		pSocket->uVariation += ((uTime > uOld) ? uTime - uOld : uOld - uTime) - pSocket->uVariation / 4;
		pSocket->uRoundTrip += uTime - uOld;
	}
	pSocket->uRoundTrip = pSocket->uRoundTrip ? pSocket->uRoundTrip : 1; //Less than a millisecond, but measured.
}

//Something arrived: the time until something is sent again starts from the measured one again.
static void ResetRto(TCPSOCKET *pSocket)
{
	const uint uTime = pSocket->uRoundTrip / 8 + pSocket->uVariation;
	pSocket->uRetries = 0;
	pSocket->uRto = !pSocket->uRoundTrip ? TCP_FIRST_RTO : (uTime < TCP_MIN_RTO) ? TCP_MIN_RTO : (uTime > TCP_MAX_RTO) ? TCP_MAX_RTO : uTime;
}

//uAcked more bytes were confirmed, uOnTheWay were on the way before that: the line can take more.
static void GrowCongestion(TCPSOCKET *pSocket, uint uAcked, uint uOnTheWay)
{
	const bool bSlowStart = pSocket->uCongestion < pSocket->uSlowStart;
	if(pSocket->uCongestion >= TCP_TX_MAX || (bSlowStart ? uOnTheWay * 2 : uOnTheWay + 3 * pSocket->uMss) < pSocket->uCongestion)
	{
		return; //It is not what limits us, so this says nothing.
	}
	if(bSlowStart)
	{
		pSocket->uCongestion += (uAcked > 2 * pSocket->uMss) ? 2 * pSocket->uMss : uAcked;
		return;
	}
	pSocket->uGrowBytes += uAcked;
	if(pSocket->uGrowBytes >= pSocket->uCongestion)
	{
		pSocket->uGrowBytes -= pSocket->uCongestion;
		pSocket->uCongestion += pSocket->uMss;
	}
}

//Something got lost: the line can not take what was on the way, so from now on half of that.
static void HalveCongestion(TCPSOCKET *pSocket)
{
	const uint uSent = pSocket->uSendMax - pSocket->uSendUnacked;
	const uint uHalf = ((uSent < pSocket->uCongestion) ? uSent : pSocket->uCongestion) / 2;
	pSocket->uSlowStart = (uHalf > 2 * pSocket->uMss) ? uHalf : 2 * pSocket->uMss;
	pSocket->uGrowBytes = 0;
}

//The other side has our SYN.
static void SynConfirmed(TCPSOCKET *pSocket)
{
	if(pSocket->bMeasuring)
	{
		MeasuredRoundTrip(pSocket, Now() - pSocket->uMeasureStart);
	}
	pSocket->bMeasuring = false;
	pSocket->uLostEdge = pSocket->uSendUnacked;
	ResetRto(pSocket);
}

//A segment is missing, although later ones arrived: sends it again at once, and Output() the others that are missing.
static void StartRecovery(TCPSOCKET *pSocket)
{
	HalveCongestion(pSocket);
	pSocket->uCongestion = pSocket->uSlowStart;
	pSocket->bRecovering = true;
	pSocket->uRecover = pSocket->uSendMax;
	pSocket->uResent = pSocket->uSendUnacked + ResendFirst(pSocket);
	StartTimer(pSocket);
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

//No ACK came in time.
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
			pSocket->bMeasuring = false;
			SendSegment(pSocket, TCP_SYN, pSocket->uSendUnacked, NULL, 0);
			return;
		case TCP_SYN_RECEIVED:
			pSocket->bMeasuring = false;
			SendSegment(pSocket, TCP_SYN | TCP_ACK, pSocket->uSendUnacked, NULL, 0);
			return;
	}

	if(pSocket->uSendWindow && pSocket->uSendMax != pSocket->uSendUnacked) //Else it only asks if the window is still closed.
	{
		if(pSocket->uRetries == 1)
		{
			HalveCongestion(pSocket);
		}
		pSocket->uCongestion = pSocket->uMss;
	}
	pSocket->bRecovering = false;
	pSocket->uRecover = pSocket->uSendMax;
	pSocket->uDuplicates = 0;
	pSocket->Sacked.uCount = 0; //It could have changed its mind, that is allowed. The next ACKs say it again.
	pSocket->uLostEdge = pSocket->uSendUnacked;
	if(pSocket->Tx.uCount)
	{
		//Go back: the rest follows when this one is confirmed.
		pSocket->uSendNext = pSocket->uSendUnacked;
		SentUpTo(pSocket, pSocket->uSendUnacked + ResendFirst(pSocket));
		pSocket->bFinSent = false; //Output() sends it again after the data.
	}
	else if(pSocket->bFinSent)
	{
		(void)ResendFirst(pSocket);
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

//What the other side can do, from its SYN.
static void ParseOptions(const TCPHEADER *pTcp, uint uHeader, TCPOPTIONS *pOut)
{
	pOut->uMss = 536;
	pOut->iShift = -1;
	pOut->bSack = false;
	const byte *pOption = (const byte *)pTcp + sizeof(TCPHEADER);
	const byte *pEnd = (const byte *)pTcp + uHeader;
	while(pOption < pEnd && *pOption != 0)
	{
		if(*pOption == 1)
		{
			pOption++;
			continue;
		}
		if(pOption + 1 >= pEnd || pOption[1] < 2 || pOption + pOption[1] > pEnd)
		{
			break;
		}
		if(pOption[0] == 2 && pOption[1] == 4)
		{
			const uint uMss = (pOption[2] << 8) | pOption[3];
			pOut->uMss = (uMss < 64) ? 64 : (uMss > TCP_MSS) ? TCP_MSS : uMss;
		}
		else if(pOption[0] == 3 && pOption[1] == 3)
		{
			pOut->iShift = (pOption[2] > 14) ? 14 : pOption[2]; //The standard allows no more.
		}
		else if(pOption[0] == 4 && pOption[1] == 2)
		{
			pOut->bSack = true;
		}
		pOption += pOption[1];
	}
}

//Remembers what the other side has after a gap. Returns true if it said so: then something is missing.
static bool TakeSacks(TCPSOCKET *pSocket, const TCPHEADER *pTcp, uint uHeader)
{
	const byte *pOption = (const byte *)pTcp + sizeof(TCPHEADER);
	const byte *pEnd = (const byte *)pTcp + uHeader;
	bool bAny = false;
	while(pOption < pEnd && *pOption != 0)
	{
		if(*pOption == 1)
		{
			pOption++;
			continue;
		}
		if(pOption + 1 >= pEnd || pOption[1] < 2 || pOption + pOption[1] > pEnd)
		{
			break;
		}
		for(uint uByte = 2; pOption[0] == 5 && uByte + sizeof(TCPRANGE) <= pOption[1]; uByte += sizeof(TCPRANGE))
		{
			TCPRANGE Range;
			memcpy(&Range, pOption + uByte, sizeof(Range));
			const uint uStart = Swap32(Range.uStart), uEnd = Swap32(Range.uEnd);
			if(Before(pSocket->uSendUnacked, uStart) && Before(uStart, uEnd) && !Before(pSocket->uSendMax, uEnd)) //One before it arrived twice.
			{
				(void)AddRange(&pSocket->Sacked, uStart, uEnd);
				bAny = true;
			}
		}
		pOption += pOption[1];
	}
	if(!bAny)
	{
		return false;
	}

	//Something is lost if more than two segments after it arrived. Else it can still be on the way.
	uint uAfter = 0;
	const uint uEnough = 2 * pSocket->uMss + 1;
	for(uint uRange = pSocket->Sacked.uCount; uRange > 0; uRange--)
	{
		const TCPRANGE *pRange = &pSocket->Sacked.Ranges[uRange - 1];
		uAfter += pRange->uEnd - pRange->uStart;
		if(uAfter >= uEnough)
		{
			pSocket->uLostEdge = Before(pSocket->uLostEdge, pRange->uStart) ? pRange->uStart : pSocket->uLostEdge;
			break;
		}
	}
	return true;
}

//The SYN of the other side arrived.
static void TakeOptions(TCPSOCKET *pSocket, const TCPHEADER *pTcp, uint uHeader)
{
	TCPOPTIONS Options;
	ParseOptions(pTcp, uHeader, &Options);
	pSocket->uMss = Options.uMss;
	pSocket->bSack = Options.bSack;
	pSocket->bScaled = Options.iShift >= 0;
	pSocket->uSendShift = pSocket->bScaled ? Options.iShift : 0;
	pSocket->uCongestion = 10 * pSocket->uMss;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The receive buffer.

//The process read uTaken bytes. If it reads fast, the buffer doubles: the other side can only send one buffer in the time that a packet and its
//	ACK take, so a small one limits the speed. The first segments of a connection come slowly anyway, so it grows as fast as is useful.
static void GrowReceiveBuffer(TCPSOCKET *pSocket, uint uTaken)
{
	if(pSocket->Rx.uSize >= (pSocket->bScaled ? TCP_RX_MAX : TCP_RX_UNSCALED) || pSocket->uRemoteIp == uIp)
	{
		return; //This system itself never sends more than TCP_TX_SIZE at once to itself, see GrowSendBuffer().
	}
	if(Now() - pSocket->uReadStart > TCP_GROW_TIME)
	{
		pSocket->uReadStart = Now();
		pSocket->uReadBytes = 0;
	}
	pSocket->uReadBytes += uTaken;
	if(pSocket->uReadBytes < pSocket->Rx.uSize / 2)
	{
		return;
	}
	pSocket->uReadStart = Now();
	pSocket->uReadBytes = 0;
	DoubleRing(&pSocket->Rx);
}

//The next uBytes are there. If they fill a gap, so are the ranges after it.
static void Advance(TCPSOCKET *pSocket, uint uBytes, bool bStored)
{
	const uint uBefore = pSocket->uRecvNext;
	pSocket->uRecvNext = DropRanges(&pSocket->Early, uBefore + uBytes);
	pSocket->Rx.uCount += bStored ? pSocket->uRecvNext - uBefore : 0;
}

//Stores received data, as much as there is room for. uSequence is uRecvNext, or after it if something before it is missing.
static void StoreData(TCPSOCKET *pSocket, uint uSequence, const byte *pData, uint uBytes)
{
	const uint uOffset = uSequence - pSocket->uRecvNext;
	if(!uOffset && !pSocket->bOpen && pSocket->bAccepted)
	{
		Advance(pSocket, uBytes, false); //The process closed it, nobody will read this.
		return;
	}
	const uint uFree = pSocket->Rx.uSize - pSocket->Rx.uCount;
	if(!uBytes || uOffset >= uFree)
	{
		return;
	}
	const uint uTake = (uBytes > uFree - uOffset) ? uFree - uOffset : uBytes;
	if(uOffset && !AddRange(&pSocket->Early, uSequence, uSequence + uTake))
	{
		return;
	}
	CopyIn(&pSocket->Rx, pSocket->Rx.uCount + uOffset, pData, uTake);
	if(!uOffset)
	{
		Advance(pSocket, uTake, true);
	}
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
	pSocket->uRecover = pSocket->uSendUnacked;
	pSocket->uLostEdge = pSocket->uSendUnacked;
	pSocket->bMeasuring = true; //The SYN is the first round trip.
	pSocket->uMeasureStart = Now();
	TakeOptions(pSocket, pTcp, uHeader);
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
	uint uWindow = Swap16(pTcp->uWindow);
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
				SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, NULL, 0);
			}
			else{
				const uint uLength = uPayload + ((uFlags & TCP_SYN) ? 1 : 0) + ((uFlags & TCP_FIN) ? 1 : 0);
				SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, 0, uSequence + uLength, TCP_RST | TCP_ACK, 0, NULL, 0, NULL, 0);
			}
		}
		return;
	}
	Touch(pSocket);
	uWindow <<= (uFlags & TCP_SYN) ? 0 : pSocket->uSendShift;

	if(pSocket->uState == TCP_SYN_SENT)
	{
		if((uFlags & TCP_ACK) && uAck != pSocket->uSendNext)
		{
			if(!(uFlags & TCP_RST))
			{
				SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, NULL, 0);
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
			TakeOptions(pSocket, pTcp, uHeader);
			pSocket->bTimer = false;
			SynConfirmed(pSocket);
			SetState(pSocket, TCP_ESTABLISHED);
			SendAck(pSocket);
		}
		return;
	}

	if(uFlags & TCP_RST)
	{
		//Only from the other side of this connection: the sequence must be in our window.
		if(!Before(uSequence, pSocket->uRecvNext) && Before(uSequence, pSocket->uRecvNext + pSocket->Rx.uSize + 1))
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
			SendRaw(pLane, pIp->uFrom, uToPort, uFromPort, uAck, 0, TCP_RST, 0, NULL, 0, NULL, 0);
			return;
		}
		pSocket->uSendUnacked = uAck;
		pSocket->bTimer = false;
		SynConfirmed(pSocket);
		SetState(pSocket, TCP_ESTABLISHED);
		QueueReady(pSocket);
	}

	//What the other side confirms.
	const bool bSacks = pSocket->bSack && TakeSacks(pSocket, pTcp, uHeader);
	if(Before(pSocket->uSendUnacked, uAck) && !Before(pSocket->uSendMax, uAck))
	{
		uint uAcked = uAck - pSocket->uSendUnacked;
		const uint uOnTheWay = pSocket->uSendMax - pSocket->uSendUnacked;
		const bool bFinAcked = pSocket->bFinQueued && uAcked == pSocket->Tx.uCount + 1;
		if(bFinAcked)
		{
			uAcked--;
		}
		uAcked = (uAcked > pSocket->Tx.uCount) ? pSocket->Tx.uCount : uAcked;
		DropBytes(&pSocket->Tx, uAcked);
		pSocket->uSendUnacked = uAck;
		if(Before(pSocket->uSendNext, uAck)) //It had more than we thought.
		{
			pSocket->uSendNext = uAck;
		}
		pSocket->bFinSent = pSocket->bFinSent || bFinAcked;
		(void)DropRanges(&pSocket->Sacked, uAck);
		pSocket->uLostEdge = Before(pSocket->uLostEdge, uAck) ? uAck : pSocket->uLostEdge;
		pSocket->uDuplicates = 0;
		if(pSocket->bMeasuring && !Before(uAck, pSocket->uMeasureEnd))
		{
			MeasuredRoundTrip(pSocket, Now() - pSocket->uMeasureStart);
		}
		ResetRto(pSocket);
		if(pSocket->uSendUnacked == pSocket->uSendMax)
		{
			pSocket->bTimer = false;
		}
		else{
			StartTimer(pSocket);
		}

		if(pSocket->bRecovering && Before(uAck, pSocket->uRecover))
		{
			if(!Before(uAck, pSocket->uResent)) //Not sent again yet, but older than what was: it is lost, too.
			{
				pSocket->uResent = uAck + ResendFirst(pSocket);
			}
		}
		else{
			if(!pSocket->bRecovering)
			{
				GrowCongestion(pSocket, uAcked, uOnTheWay);
			}
			pSocket->bRecovering = false;
			pSocket->uRecover = Before(pSocket->uRecover, uAck) ? uAck - 1 : pSocket->uRecover; //It must not stay behind by half of all numbers.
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
	else if(uAck == pSocket->uSendUnacked && pSocket->Tx.uCount)
	{
		if(uWindow == 0)
		{
			pSocket->uRetries = 0; //It is there, only its process does not read.
		}
		else if(uPayload == 0 && !(uFlags & TCP_FIN) && pSocket->uSendMax != uAck
			&& (pSocket->bSack ? bSacks : uWindow == pSocket->uSendWindow)) //It asks for the segment at uAck.
		{
			pSocket->uDuplicates++;
			const bool bLost = pSocket->uDuplicates >= TCP_DUPLICATES || (pSocket->bSack && Before(uAck, pSocket->uLostEdge));
			//Up to uRecover it can be the answer to something that was sent twice. SACKs only leave that open before it.
			if(bLost && !pSocket->bRecovering && (pSocket->bSack ? !Before(uAck, pSocket->uRecover) : Before(pSocket->uRecover, uAck)))
			{
				StartRecovery(pSocket);
			}
		}
	}
	if(!Before(uAck, pSocket->uSendUnacked))
	{
		if(!pSocket->uSendWindow && uWindow && pSocket->Tx.uCount)
		{
			//The window is open again. What was sent into the closed one was probably thrown away, but not because of the line.
			pSocket->uSendNext = pSocket->uSendUnacked;
			pSocket->uRecover = pSocket->uSendMax;
			pSocket->bRecovering = false;
			pSocket->bMeasuring = false;
			pSocket->bFinSent = false;
		}
		pSocket->uSendWindow = uWindow;
	}

	//The data. A part that we already have is cut off.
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
		if(bTakesData && !Before(uSequence, pSocket->uRecvNext))
		{
			const uint uEnd = uSequence + uPayload;
			if((uFlags & TCP_FIN) && (uSequence == pSocket->uRecvNext
				|| uEnd - pSocket->uRecvNext <= pSocket->Rx.uSize - pSocket->Rx.uCount))
			{
				pSocket->bFinSeen = true;
				pSocket->uFinSequence = uEnd;
			}
			StoreData(pSocket, uSequence, pPayload, uPayload);
			if(pSocket->bFinSeen && pSocket->uRecvNext == pSocket->uFinSequence) //Everything before it is there.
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
	pSocket->uRecover = pSocket->uSendUnacked;
	pSocket->uLostEdge = pSocket->uSendUnacked;
	pSocket->bMeasuring = true; //The SYN is the first round trip.
	pSocket->uMeasureStart = Now();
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
		if(pSocket->Tx.uCount == pSocket->Tx.uSize)
		{
			GrowSendBuffer(pSocket);
		}
		uint uRoom = pSocket->Tx.uSize - pSocket->Tx.uCount;
		uRoom = (uRoom > uBytes - uSent) ? uBytes - uSent : uRoom;
		if(uRoom)
		{
			CopyIn(&pSocket->Tx, pSocket->Tx.uCount, pData + uSent, uRoom);
			pSocket->Tx.uCount += uRoom;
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
		if(pSocket->Rx.uCount)
		{
			const uint uTake = (uBytes > pSocket->Rx.uCount) ? pSocket->Rx.uCount : uBytes;
			CopyOut(&pSocket->Rx, 0, (byte *)pOut, uTake);
			DropBytes(&pSocket->Rx, uTake);
			if(!pSocket->bFinReceived && !pSocket->bReset)
			{
				GrowReceiveBuffer(pSocket, uTake);
				//Tells the other side that it can send again, if it knows of less than half of the room.
				const uint uWindow = ReceiveWindow(pSocket);
				const uint uKnown = pSocket->uRecvEdge - pSocket->uRecvNext;
				if(uWindow >= uKnown + pSocket->uMss && uWindow / 2 >= uKnown)
				{
					SendAck(pSocket);
				}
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

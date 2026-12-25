////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VMBUS_CPP_
#define _VMBUS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds the devices of Hyper-V and moves packets to and from them, see VMBus.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VMBus.h"

#include "../Core/Efi.h"

#include "../Core/GDT.H"
#include "../Core/IRQ.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Processor.h"
#include "../Core/Scheduler.h"
#include "../Core/Smp.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The hypervisor.

#define CPUID_FEATURES			0x40000003
#define FEATURE_SYNIC			(1u << 2)		//EAX: the registers of the synthetic interrupt controller.
#define FEATURE_HYPERCALL		(1u << 5)		//EAX: the registers for calls.
#define FEATURE_POST			(1u << 4)		//EBX: CALL_POST_MESSAGE.
#define FEATURE_SIGNAL			(1u << 5)		//EBX: CALL_SIGNAL_EVENT.

#define MSR_GUEST_ID			0x40000000		//Who we are. Calls only work after that.
#define MSR_HYPERCALL			0x40000001		//The page where the hypervisor puts the code for a call.
#define MSR_VP_INDEX			0x40000002
#define MSR_SYNIC_CONTROL		0x40000080
#define MSR_EVENT_PAGE			0x40000082
#define MSR_MESSAGE_PAGE		0x40000083
#define MSR_END_OF_MESSAGE		0x40000084
#define MSR_INTERRUPT_0			0x40000090		//The first of 16 interrupt sources, the VMBus uses VMBUS_SOURCE.
#define MSR_ENABLE				1u				//In most of them. The rest is the address of a page.

//The highest bit says that it is not a product of Microsoft. The rest is a kind of OS that nobody else uses, and its version.
#define GUEST_ID				0xD4ED000000000001ull

#define CALL_POST_MESSAGE		0x5C
#define CALL_SIGNAL_EVENT		0x5D
#define CALL_FAST				0x10000			//The input is in a register, not in memory.
#define CALL_STATUS_MASK		0xFFFF
#define CALL_NO_BUFFERS			0x13			//Try again later.

#define VMBUS_SOURCE			2
#define MESSAGE_CONNECTION		1				//Where messages for the VMBus go.
#define MESSAGE_TYPE			1
#define MESSAGE_MAX_BYTES		240

typedef struct _tag_Post_Input {
	uint uConnection;
	uint uReserved;
	uint uType;
	uint uBytes;
	byte Data[MESSAGE_MAX_BYTES];
} POSTINPUT;

typedef struct _tag_Message_Slot {	//One for each source in the message page.
	volatile uint uType;			//0 when it is empty.
	byte uBytes;
	volatile byte uFlags;			//1: another message waits until this one was read.
	byte uReserved[2];
	ui64 uSender;
	byte Data[MESSAGE_MAX_BYTES];
} MESSAGESLOT;

#define EVENT_WORDS				64				//Of 32 bits, for each source in the event page. A bit is a channel.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The messages. Each starts with its type and 4 bytes that are not used.

#define MSG_OFFER				1
#define MSG_RESCIND				2				//The device is gone.
#define MSG_REQUEST_OFFERS		3
#define MSG_ALL_OFFERED			4
#define MSG_OPEN				5
#define MSG_OPENED				6
#define MSG_CLOSE				7
#define MSG_SHARE				8				//Tells which memory belongs to a channel.
#define MSG_SHARE_MORE			9				//More pages, when they do not fit in MSG_SHARE.
#define MSG_SHARED				10
#define MSG_UNSHARE				11
#define MSG_UNSHARED			12
#define MSG_RELEASED			13				//The answer to MSG_RESCIND.
#define MSG_CONNECT				14
#define MSG_CONNECTED			15

typedef struct _tag_Msg_Simple {	//MSG_REQUEST_OFFERS, MSG_CLOSE, MSG_RESCIND and MSG_RELEASED.
	uint uType;
	uint uReserved;
	uint uChannel;
} MSGSIMPLE;

typedef struct _tag_Msg_Offer {
	uint uType;
	uint uReserved;
	byte uKind[16];					//VMBUSSERVICE.uType
	byte uInstance[16];
	byte uSkipped[18];
	ushort uMegabytes;				//See VMBus::DeviceMemory().
	byte uSkipped2[120];
	ushort uNumber;					//0 for the primary channel of the device.
	ushort uReserved2;
	uint uChannel;
	byte uMonitor[4];
	uint uConnection;				//For CALL_SIGNAL_EVENT.
} MSGOFFER;

typedef struct _tag_Msg_Connect {
	uint uType;
	uint uReserved;
	uint uVersion;
	uint uCpu;						//That gets the messages.
	ui64 uInterruptPage;
	ui64 uMonitorPages[2];
} MSGCONNECT;

typedef struct _tag_Msg_Connected {
	uint uType;
	uint uReserved;
	byte bSupported;
} MSGCONNECTED;

#define RING_PAGES				4				//For each direction, if the service does not say it. The first one is the start of RING.

#define SHARE_PAGES				26				//As many as fit in a message.
#define SHARE_MORE_PAGES		28

typedef struct _tag_Msg_Share {
	uint uType;
	uint uReserved;
	uint uChannel;
	uint uHandle;					//We choose it.
	ushort uRangeBytes;
	ushort uRanges;
	uint uBytes;
	uint uOffset;
	ui64 uPages[SHARE_PAGES];
} __attribute__((packed)) MSGSHARE;

typedef struct _tag_Msg_Share_More {
	uint uType;
	uint uReserved;
	uint uNumber;
	uint uHandle;
	ui64 uPages[SHARE_MORE_PAGES];
} __attribute__((packed)) MSGSHAREMORE;

typedef struct _tag_Msg_Shared {
	uint uType;
	uint uReserved;
	uint uChannel;
	uint uHandle;
	uint uStatus;
} MSGSHARED;

typedef struct _tag_Msg_Unshare {
	uint uType;
	uint uReserved;
	uint uChannel;
	uint uHandle;
} MSGUNSHARE;

typedef struct _tag_Msg_Open {
	uint uType;
	uint uReserved;
	uint uChannel;
	uint uOpenId;
	uint uHandle;
	uint uCpu;
	uint uReceivePage;				//Where the ring to us starts in the memory.
	byte uUserData[120];
} MSGOPEN;

typedef struct _tag_Msg_Opened {
	uint uType;
	uint uReserved;
	uint uChannel;
	uint uOpenId;
	uint uStatus;
} MSGOPENED;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The channels.

typedef struct _tag_Ring {
	volatile uint uWrite;			//Where the next packet goes. It is empty when this is the same as uRead.
	volatile uint uRead;
	volatile uint uNoInterrupts;
	volatile uint uWantedSpace;		//The writer waits for this much space, and wants to hear about it.
	byte uReserved[MEMORY_PAGE_SIZE - 16];
	byte Data[0];					//VMBUSCHANNEL.uRingData.
} RING;

#define PACKET_WANT_ANSWER		1

typedef struct _tag_Packet {
	ushort uType;
	ushort uOffset;					//Where the data starts, in units of 8 bytes, like uLength.
	ushort uLength;
	ushort uFlags;
	ui64 uId;
} PACKET;
#define PACKET_END				8		//Bytes after a packet, with where it starts.

typedef struct _tag_Vmbus_Channel {
	const VMBUSSERVICE *pService;
	volatile bool bWanted;
	bool bOffered;
	volatile bool bOpen;
	volatile bool bPending;			//Something arrived, for the thread.
	bool bFailed;					//It is not tried again.
	uint uNumber;					//0 for the primary channel, see VMBus::Number().
	uint uChannel;
	uint uConnection;
	uint uMegabytes;
	uint uHandle;
	RING *pSend;					//Both are in one piece of memory.
	RING *pReceive;
	byte *pPacket;					//The one that Received() gets.
	uint uRingData;					//Bytes of data in each ring.
	SPINLOCK Lock;					//For the rings and bOpen, with interrupts off. Any CPU can send.
	volatile bool bOpened;			//Opened() has returned.
} VMBUSCHANNEL;

//First the primary channel of each service. The rest is for more channels, and gets its service when one is offered.
//	A service that is in here more than once can have as many devices. The thread opens them in this order: the start of the kernel waits for the disks.
#define PRIMARY_CHANNELS		12
#define MORE_CHANNELS			15
#define CHANNELS				(PRIMARY_CHANNELS + MORE_CHANNELS)
static VMBUSCHANNEL gChannels[CHANNELS] = {
	{ &gDisksService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL }, //As many controllers as a machine can have.
	{ &gDisksService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gDisksService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gDisksService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gKeyboardService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gHeartbeatService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gShutdownService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gMouseService, true, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL },
	{ &gVideoService, false, false, false, false, false, 0, 0, 0, 0, 0, NULL, NULL, NULL } //Only in a generation 2 machine, see VMBus::Initialize().
	//The rest of the primary ones has no service, until a driver brings one, see VMBus::AddService().
};

//The offers that no service was there for. A driver can still come for them.
#define MAX_OTHER_OFFERS		24
static MSGOFFER gOtherOffers[MAX_OTHER_OFFERS];
static uint gOtherOfferCount;
static SPINLOCK gOfferLock;			//For them, and for which service a primary channel has. With interrupts off.

#define VMBUS_STACK_SIZE		8192
#define ANSWER_TIME				5000	//Milliseconds

//What is asked for, the newest first. Hyper-V since Windows Server 2012 R2 has one of them.
static const uint gVersions[] = { 0x40000, 0x30000, 0x20004 };

static byte *gCallPage;
static POSTINPUT *gPostInput;
static byte *gCpuPages;				//For each CPU one for messages and one for events, see MessagePage().
static uint gCpuNumbers[MAX_CPUS];	//What Hyper-V calls them.
static uint gVector;				//Of the interrupt.
static WAITQUEUE gBusQueue;
static uint gNextHandle = 0xE1E10;
static bool gStarted;				//The thread runs.
static volatile bool gSettled;		//All devices were offered, or there will be none.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ui64 ReadMsr(uint uRegister)
{
	uint uLow, uHigh;
	__asm__ __volatile__ ("rdmsr" : "=a" (uLow), "=d" (uHigh) : "c" (uRegister));
	return ((ui64)uHigh << 32) | uLow;
}

static void WriteMsr(uint uRegister, ui64 uValue)
{
	__asm__ __volatile__ ("wrmsr" : : "a" ((uint)uValue), "d" ((uint)(uValue >> 32)), "c" (uRegister) : "memory");
}

//The memory where messages and events of a CPU arrive.
static byte *MessagePage(uint uCpu)
{
	return gCpuPages + uCpu * 2 * MEMORY_PAGE_SIZE;
}

static byte *EventPage(uint uCpu)
{
	return MessagePage(uCpu) + MEMORY_PAGE_SIZE;
}

static void MemoryFence(void)
{
	__asm__ __volatile__ ("mfence" : : : "memory");
}

//Calls the hypervisor. Returns its status, 0 is good.
static uint HyperCall(ui64 uCall, ui64 uInput)
{
	ui64 uResult;
	register ui64 uOutput __asm__("r8") = 0;
	__asm__ __volatile__ ("call *%4" : "=a" (uResult), "+c" (uCall), "+d" (uInput), "+r" (uOutput) : "r" (gCallPage)
		: "memory", "cc", "r9", "r10", "r11");
	return (uint)uResult & CALL_STATUS_MASK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Messages. Only the thread uses these.

static bool PostMessage(const void *pMessage, uint uBytes)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		memset(gPostInput, 0, sizeof(POSTINPUT));
		gPostInput->uConnection = MESSAGE_CONNECTION;
		gPostInput->uType = MESSAGE_TYPE;
		gPostInput->uBytes = uBytes;
		memcpy(gPostInput->Data, pMessage, uBytes);
		const uint uStatus = HyperCall(CALL_POST_MESSAGE, PointerToPhysical(gPostInput));
		if(uStatus == 0)
		{
			return true;
		}
		if(uStatus != CALL_NO_BUFFERS || GetTickCount() - uStart > ANSWER_TIME)
		{
			Serial->Log("VMBus: message %u failed with status %u", *(const uint *)pMessage, uStatus);
			return false;
		}
		(void)Scheduler::Sleep(2, false);
	}
}

static VMBUSCHANNEL *FindChannel(uint uChannel)
{
	for(uint uIndex = 0; uIndex < CHANNELS; uIndex++)
	{
		if(gChannels[uIndex].bOffered && gChannels[uIndex].uChannel == uChannel)
		{
			return &gChannels[uIndex];
		}
	}
	return NULL;
}

static uint LockChannel(VMBUSCHANNEL *pChannel)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pChannel->Lock);
	return uFlags;
}

static void UnlockChannel(VMBUSCHANNEL *pChannel, uint uFlags)
{
	Spin_Release(&pChannel->Lock);
	Irq_Restore(uFlags);
}

//From now on, nothing is read or sent.
static void StopChannel(VMBUSCHANNEL *pChannel)
{
	const uint uFlags = LockChannel(pChannel);
	pChannel->bOpen = false;
	pChannel->bOpened = false;
	pChannel->bPending = false;
	UnlockChannel(pChannel, uFlags);
}

//Keeps an offer in the channel that is for it. False if there is no service for this kind of device. With gOfferLock.
static bool TakeOffer(const MSGOFFER *pOffer)
{
	for(uint uIndex = 0; uIndex < PRIMARY_CHANNELS; uIndex++)
	{
		VMBUSCHANNEL *pChannel = &gChannels[uIndex];
		const VMBUSSERVICE *pService = pChannel->pService;
		if(!pService || memcmp((void *)pService->uType, (void *)pOffer->uKind, sizeof(pOffer->uKind)) != 0)
		{
			continue;
		}
		if(pOffer->uNumber == 0 && pChannel->bOffered)
		{
			continue; //That is another device of the same kind.
		}
		if(pOffer->uNumber > 0)
		{
			pChannel = NULL;
			for(uint uMore = PRIMARY_CHANNELS; uMore < CHANNELS && !pChannel && pOffer->uNumber <= pService->uMoreChannels; uMore++)
			{
				pChannel = gChannels[uMore].bOffered ? NULL : &gChannels[uMore];
			}
			if(!pChannel)
			{
				return true;
			}
			pChannel->pService = pService;
			pChannel->uNumber = pOffer->uNumber;
			pChannel->bWanted = true;
		}
		if(!pChannel->bOffered)
		{
			pChannel->uChannel = pOffer->uChannel;
			pChannel->uConnection = pOffer->uConnection;
			pChannel->uMegabytes = pOffer->uMegabytes;
			pChannel->bFailed = false;
			pChannel->bOffered = true;
		}
		return true;
	}
	return false;
}

//An offer that has just come.
static void AddOffer(const MSGOFFER *pOffer)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gOfferLock);
	if(!TakeOffer(pOffer) && gOtherOfferCount < MAX_OTHER_OFFERS)
	{
		memcpy(&gOtherOffers[gOtherOfferCount++], pOffer, sizeof(MSGOFFER));
	}
	Spin_Release(&gOfferLock);
	Irq_Restore(uFlags);
}

//Hyper-V has taken the device away.
static void ForgetOtherOffer(uint uChannel)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gOfferLock);
	for(uint uOffer = 0; uOffer < gOtherOfferCount; uOffer++)
	{
		if(gOtherOffers[uOffer].uChannel == uChannel)
		{
			memcpy(&gOtherOffers[uOffer], &gOtherOffers[--gOtherOfferCount], sizeof(MSGOFFER));
			break;
		}
	}
	Spin_Release(&gOfferLock);
	Irq_Restore(uFlags);
}

//The messages that nobody waits for.
static void HandleMessage(const byte *pMessage)
{
	const uint uType = *(const uint *)pMessage;
	if(uType == MSG_OFFER)
	{
		AddOffer((const MSGOFFER *)pMessage);
	}
	else if(uType == MSG_RESCIND)
	{
		const MSGSIMPLE Released = { MSG_RELEASED, 0, ((const MSGSIMPLE *)pMessage)->uChannel };
		VMBUSCHANNEL *pChannel = FindChannel(Released.uChannel);
		ForgetOtherOffer(Released.uChannel);
		if(pChannel)
		{
			if(pChannel->uNumber == 0)
			{
				Serial->Log("VMBus: %s is gone", pChannel->pService->sName);
			}
			StopChannel(pChannel);
			pChannel->bOffered = false;
		}
		(void)PostMessage(&Released, sizeof(Released));
	}
}

//Takes the message that waits. Returns false if there is none.
static bool TakeMessage(byte *pOut)
{
	MESSAGESLOT *pSlot = (MESSAGESLOT *)MessagePage(0) + VMBUS_SOURCE;
	if(pSlot->uType == 0)
	{
		return false;
	}
	memcpy(pOut, pSlot->Data, MESSAGE_MAX_BYTES);
	pSlot->uType = 0;
	MemoryFence();
	if(pSlot->uFlags & 1)
	{
		WriteMsr(MSR_END_OF_MESSAGE, 0); //The next one can come.
	}
	return true;
}

//Handles messages until there is one of this type, which pOut gets: MESSAGE_MAX_BYTES. uChannel is 0 for a type that has none.
static bool WaitForAnswer(uint uType, uint uChannel, byte *pOut)
{
	const uint uStart = GetTickCount();
	uint uSeen = gBusQueue.uGeneration;
	for(;;)
	{
		while(TakeMessage(pOut))
		{
			if(*(const uint *)pOut == uType && (uChannel == 0 || ((const MSGSIMPLE *)pOut)->uChannel == uChannel))
			{
				return true;
			}
			HandleMessage(pOut);
		}
		const uint uPassed = GetTickCount() - uStart;
		if(uPassed >= ANSWER_TIME)
		{
			Serial->Log("VMBus: no answer %u", uType);
			return false;
		}
		(void)Scheduler::Wait(&gBusQueue, uSeen, ANSWER_TIME - uPassed, false);
		uSeen = gBusQueue.uGeneration;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Channels.

static void Signal(const VMBUSCHANNEL *pChannel)
{
	(void)HyperCall(CALL_SIGNAL_EVENT | CALL_FAST, pChannel->uConnection);
}

//Copies to or from a ring, where the end continues at the start. CopyIn() returns the position after it.
static uint CopyIn(VMBUSCHANNEL *pChannel, uint uPosition, const void *pData, uint uBytes)
{
	const uint uSize = pChannel->uRingData;
	const uint uFirst = (uBytes < uSize - uPosition) ? uBytes : uSize - uPosition;
	memcpy(&pChannel->pSend->Data[uPosition], pData, uFirst);
	memcpy(&pChannel->pSend->Data[0], (const byte *)pData + uFirst, uBytes - uFirst);
	return (uPosition + uBytes) % uSize;
}

static void CopyOut(const VMBUSCHANNEL *pChannel, uint uPosition, void *pData, uint uBytes)
{
	const uint uSize = pChannel->uRingData;
	const uint uFirst = (uBytes < uSize - uPosition) ? uBytes : uSize - uPosition;
	memcpy(pData, &pChannel->pReceive->Data[uPosition], uFirst);
	memcpy((byte *)pData + uFirst, &pChannel->pReceive->Data[0], uBytes - uFirst);
}

//What comes between PACKET and the data of VMBUS_PACKET_MEMORY.
typedef struct _tag_Memory_List {
	uint uReserved;
	uint uCount;					//Of what follows, always 1 here.
	uint uBytes;
	uint uOffset;					//In the first page.
	ui64 uPages[VMBUS_MAX_MEMORY / MEMORY_PAGE_SIZE];
} MEMORYLIST;

//Puts a packet in the ring. pList can be NULL, and has a multiple of 8 bytes. False if there is no space.
static bool PutPacket(VMBUSCHANNEL *pChannel, const void *pList, uint uListBytes, const void *pData, uint uBytes, ui64 uId, bool bWantAnswer, uint uType)
{
	static const byte uPadding[8] = { 0 };
	const uint uPadded = (uBytes + 7) & ~7u;
	const uint uTotal = sizeof(PACKET) + uListBytes + uPadded + PACKET_END;

	const uint uFlags = LockChannel(pChannel);
	bool bResult = false;
	if(pChannel->bOpen)
	{
		RING *pRing = pChannel->pSend;
		const uint uSize = pChannel->uRingData;
		const uint uStart = pRing->uWrite;
		const uint uUsed = (uStart + uSize - pRing->uRead) % uSize;
		bResult = uTotal < uSize - uUsed; //When it is full, it would look empty.
		if(bResult)
		{
			PACKET Header;
			Header.uType = uType;
			Header.uOffset = (sizeof(PACKET) + uListBytes) / 8;
			Header.uLength = (sizeof(PACKET) + uListBytes + uPadded) / 8;
			Header.uFlags = bWantAnswer ? PACKET_WANT_ANSWER : 0;
			Header.uId = uId;
			const ui64 uEnd = (ui64)uStart << 32;
			uint uPosition = CopyIn(pChannel, uStart, &Header, sizeof(Header));
			if(pList)
			{
				uPosition = CopyIn(pChannel, uPosition, pList, uListBytes);
			}
			uPosition = CopyIn(pChannel, uPosition, pData, uBytes);
			uPosition = CopyIn(pChannel, uPosition, uPadding, uPadded - uBytes);
			uPosition = CopyIn(pChannel, uPosition, &uEnd, sizeof(uEnd));
			MemoryFence();
			pRing->uWrite = uPosition;
			MemoryFence();
			//When there was something in the ring before, Hyper-V has not read all of it yet, and finds this too.
			if(!pRing->uNoInterrupts && pRing->uRead == uStart)
			{
				Signal(pChannel);
			}
		}
	}
	UnlockChannel(pChannel, uFlags);
	return bResult;
}

bool VMBus::Send(VMBUSCHANNEL *pChannel, const void *pData, uint uBytes, ui64 uId, bool bWantAnswer, uint uType)
{
	return PutPacket(pChannel, NULL, 0, pData, uBytes, uId, bWantAnswer, uType);
}

bool VMBus::SendWithMemory(VMBUSCHANNEL *pChannel, const void *pData, uint uBytes, ui64 uId, const void *pMemory, uint uMemoryBytes)
{
	const uint uPages = (uMemoryBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(!uPages || uMemoryBytes > VMBUS_MAX_MEMORY)
	{
		return false;
	}
	MEMORYLIST List;
	List.uReserved = 0;
	List.uCount = 1;
	List.uBytes = uMemoryBytes;
	List.uOffset = 0;
	const ui64 uFirstPage = PointerToPhysical(pMemory) / MEMORY_PAGE_SIZE;
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		List.uPages[uPage] = uFirstPage + uPage;
	}
	return PutPacket(pChannel, &List, 16 + uPages * sizeof(ui64), pData, uBytes, uId, true, VMBUS_PACKET_MEMORY);
}

//Takes the next packet from the ring. With bWhole, what is before the data is copied too. False if there is none.
static bool TakePacket(VMBUSCHANNEL *pChannel, byte *pOut, uint uMaxBytes, bool bWhole, VMBUSPACKET *pPacket)
{
	const uint uFlags = LockChannel(pChannel);
	bool bResult = false, bWrong = false;
	RING *pRing = pChannel->pReceive;
	const uint uSize = pChannel->uRingData;
	const uint uRead = pChannel->bOpen ? pRing->uRead : 0;
	const uint uAvailable = pChannel->bOpen ? (pRing->uWrite + uSize - uRead) % uSize : 0;
	if(uAvailable)
	{
		MemoryFence();
		PACKET Header;
		memset(&Header, 0, sizeof(Header));
		if(uAvailable >= sizeof(PACKET) + PACKET_END)
		{
			CopyOut(pChannel, uRead, &Header, sizeof(Header));
		}
		const uint uLength = Header.uLength * 8;
		const uint uOffset = Header.uOffset * 8;
		const uint uSkip = bWhole ? 0 : uOffset;
		bWrong = uOffset < sizeof(PACKET) || uLength < uOffset || uLength + PACKET_END > uAvailable || uLength - uSkip > uMaxBytes;
		if(bWrong)
		{
			pChannel->bOpen = false;
			pChannel->bFailed = true;
		}
		else{
			CopyOut(pChannel, (uRead + uSkip) % uSize, pOut, uLength - uSkip);
			MemoryFence();
			pRing->uRead = (uRead + uLength + PACKET_END) % uSize;
			MemoryFence();
			if(pRing->uWantedSpace)
			{
				Signal(pChannel);
			}
			pPacket->uType = Header.uType;
			pPacket->uId = Header.uId;
			pPacket->uOffset = uOffset - uSkip;
			pPacket->uBytes = uLength - uSkip;
			bResult = true;
		}
	}
	UnlockChannel(pChannel, uFlags);
	if(bWrong)
	{
		Serial->Log("VMBus: %s sent something wrong", pChannel->pService->sName);
	}
	return bResult;
}

bool VMBus::Receive(VMBUSCHANNEL *pChannel, byte *pOut, uint uMaxBytes, VMBUSPACKET *pPacket)
{
	return TakePacket(pChannel, pOut, uMaxBytes, true, pPacket);
}

bool VMBus::AllowInterrupts(VMBUSCHANNEL *pChannel, bool bAllow)
{
	const uint uFlags = LockChannel(pChannel);
	bool bResult = false;
	if(pChannel->bOpen)
	{
		pChannel->pReceive->uNoInterrupts = !bAllow;
		MemoryFence(); //Hyper-V writes first and then looks at that, so either it interrupts or we see the packet.
		bResult = pChannel->pReceive->uWrite != pChannel->pReceive->uRead;
	}
	UnlockChannel(pChannel, uFlags);
	return bResult;
}

//Gives everything that arrived to the device.
static void ReadChannel(VMBUSCHANNEL *pChannel)
{
	VMBUSPACKET Packet;
	while(TakePacket(pChannel, pChannel->pPacket, pChannel->uRingData, false, &Packet))
	{
		if(Packet.uType == VMBUS_PACKET_DATA)
		{
			pChannel->pService->Received(pChannel, pChannel->pPacket, Packet.uBytes, Packet.uId);
		}
	}
}

uint VMBus::Share(VMBUSCHANNEL *pChannel, const void *pMemory, uint uPages)
{
	const ui64 uFirstPage = PointerToPhysical(pMemory) / MEMORY_PAGE_SIZE;
	const uint uHandle = gNextHandle++;
	MSGSHARE Share;
	memset(&Share, 0, sizeof(Share));
	Share.uType = MSG_SHARE;
	Share.uChannel = pChannel->uChannel;
	Share.uHandle = uHandle;
	Share.uRangeBytes = 8 + uPages * sizeof(ui64);
	Share.uRanges = 1;
	Share.uBytes = uPages * MEMORY_PAGE_SIZE;
	uint uSent = 0;
	for(; uSent < uPages && uSent < SHARE_PAGES; uSent++)
	{
		Share.uPages[uSent] = uFirstPage + uSent;
	}
	bool bGood = PostMessage(&Share, sizeof(Share) - (SHARE_PAGES - uSent) * sizeof(ui64));

	MSGSHAREMORE More;
	memset(&More, 0, sizeof(More));
	More.uType = MSG_SHARE_MORE;
	More.uHandle = uHandle;
	while(bGood && uSent < uPages)
	{
		uint uCount = 0;
		for(; uCount < SHARE_MORE_PAGES && uSent < uPages; uCount++, uSent++)
		{
			More.uPages[uCount] = uFirstPage + uSent;
		}
		bGood = PostMessage(&More, sizeof(More) - (SHARE_MORE_PAGES - uCount) * sizeof(ui64));
	}
	ui64 Answer[MESSAGE_MAX_BYTES / 8];
	bGood = bGood && WaitForAnswer(MSG_SHARED, pChannel->uChannel, (byte *)Answer) && ((const MSGSHARED *)Answer)->uStatus == 0;
	return bGood ? uHandle : 0;
}

//The memory stays for the next time, only Hyper-V forgets it.
static bool ShareMemory(VMBUSCHANNEL *pChannel)
{
	const uint uRingPages = pChannel->pService->uRingPages ? pChannel->pService->uRingPages : RING_PAGES;
	const uint uRingData = (uRingPages - 1) * MEMORY_PAGE_SIZE;
	if(!pChannel->pSend)
	{
		byte *pMemory = (byte *)Mem->AllocPages(uRingPages * 2, 0);
		byte *pPacket = (byte *)malloc(uRingData);
		if(!pMemory || !pPacket)
		{
			return false;
		}
		pChannel->pReceive = (RING *)(pMemory + uRingPages * MEMORY_PAGE_SIZE);
		pChannel->pPacket = pPacket;
		pChannel->uRingData = uRingData;
		pChannel->pSend = (RING *)pMemory;
	}
	memset(pChannel->pSend, 0, sizeof(RING));
	memset(pChannel->pReceive, 0, sizeof(RING));
	pChannel->uHandle = VMBus::Share(pChannel, pChannel->pSend, uRingPages * 2);
	return pChannel->uHandle != 0;
}

static void UnshareMemory(VMBUSCHANNEL *pChannel)
{
	const MSGUNSHARE Unshare = { MSG_UNSHARE, 0, pChannel->uChannel, pChannel->uHandle };
	ui64 Answer[MESSAGE_MAX_BYTES / 8];
	if(PostMessage(&Unshare, sizeof(Unshare)))
	{
		(void)WaitForAnswer(MSG_UNSHARED, 0, (byte *)Answer); //This one only has the handle.
	}
}

static void OpenChannel(VMBUSCHANNEL *pChannel)
{
	bool bGood = ShareMemory(pChannel);
	if(bGood)
	{
		MSGOPEN Open;
		memset(&Open, 0, sizeof(Open));
		Open.uType = MSG_OPEN;
		Open.uChannel = pChannel->uChannel;
		Open.uOpenId = pChannel->uChannel;
		Open.uHandle = pChannel->uHandle;
		Open.uCpu = gCpuNumbers[pChannel->uNumber % Scheduler::CpuCount()];
		Open.uReceivePage = (uint)((byte *)pChannel->pReceive - (byte *)pChannel->pSend) / MEMORY_PAGE_SIZE;
		ui64 Answer[MESSAGE_MAX_BYTES / 8];
		bGood = PostMessage(&Open, sizeof(Open)) && WaitForAnswer(MSG_OPENED, pChannel->uChannel, (byte *)Answer)
			&& ((const MSGOPENED *)Answer)->uStatus == 0;
		if(!bGood)
		{
			UnshareMemory(pChannel);
		}
	}
	if(pChannel->uNumber == 0 || !bGood)
	{
		Serial->Log("VMBus: %s %s", pChannel->pService->sName, bGood ? "connected" : "could not be connected");
	}
	pChannel->bFailed = !bGood;
	pChannel->bPending = bGood && !pChannel->pService->Arrived; //What came before we knew that it is open.
	pChannel->bOpen = bGood;
	if(bGood && pChannel->pService->Opened)
	{
		pChannel->pService->Opened(pChannel);
	}
	pChannel->bOpened = bGood;
	Scheduler::WakeAll(&gBusQueue); //See VMBus::WaitForOpen().
}

//With a primary channel, the others of the device are closed first. Hyper-V takes their offers back then, and makes new ones when the driver
//	asks again, so these are not opened again.
static void CloseChannel(VMBUSCHANNEL *pChannel)
{
	for(uint uMore = PRIMARY_CHANNELS; uMore < CHANNELS && pChannel->uNumber == 0; uMore++)
	{
		if(gChannels[uMore].bOffered && gChannels[uMore].pService == pChannel->pService)
		{
			gChannels[uMore].bFailed = true;
			if(gChannels[uMore].bOpen)
			{
				CloseChannel(&gChannels[uMore]);
			}
		}
	}
	StopChannel(pChannel);
	const MSGSIMPLE Close = { MSG_CLOSE, 0, pChannel->uChannel };
	(void)PostMessage(&Close, sizeof(Close));
	UnshareMemory(pChannel);
	if(pChannel->uNumber == 0)
	{
		Serial->Log("VMBus: %s disconnected", pChannel->pService->sName);
	}
}

void VMBus::SetWanted(const VMBUSSERVICE *pService, bool bWanted)
{
	for(uint uIndex = 0; uIndex < PRIMARY_CHANNELS; uIndex++)
	{
		if(gChannels[uIndex].pService == pService && gChannels[uIndex].bWanted != bWanted)
		{
			gChannels[uIndex].bWanted = bWanted;
			Scheduler::WakeAll(&gBusQueue);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void VMBus::Poll(void)
{
	if(!Scheduler::IsFirstCpu())
	{
		return;
	}
	const uint uFlags = Irq_Save(); //See ServeChannel().
	for(uint uIndex = 0; uIndex < PRIMARY_CHANNELS; uIndex++)
	{
		if(gChannels[uIndex].bOpen && gChannels[uIndex].pService->bInInterrupt)
		{
			ReadChannel(&gChannels[uIndex]);
		}
	}
	Irq_Restore(uFlags);
}

static void BusInterrupt(struct regs *r)
{
	const uint uCpu = Scheduler::Cpu()->uIndex;
	bool bWake = ((MESSAGESLOT *)MessagePage(uCpu) + VMBUS_SOURCE)->uType != 0;

	volatile uint *pEvents = (volatile uint *)EventPage(uCpu) + VMBUS_SOURCE * EVENT_WORDS;
	for(uint uWord = 0; uWord < EVENT_WORDS; uWord++)
	{
		if(!pEvents[uWord])
		{
			continue;
		}
		uint uBits = 0;
		__asm__ __volatile__ ("xchgl %0, %1" : "+r" (uBits), "+m" (pEvents[uWord]) : : "memory"); //Hyper-V can set one meanwhile.
		for(uint uBit = 0; uBit < 32; uBit++)
		{
			VMBUSCHANNEL *pChannel = (uBits & (1u << uBit)) ? FindChannel(uWord * 32 + uBit) : NULL;
			if(pChannel && pChannel->bOpen && pChannel->pService->Arrived)
			{
				pChannel->pService->Arrived(pChannel);
			}
			else if(pChannel && pChannel->bOpen && pChannel->pService->bInInterrupt)
			{
				ReadChannel(pChannel);
			}
			else if(pChannel && !pChannel->pService->Arrived)
			{
				pChannel->bPending = true;
				bWake = true;
			}
		}
	}
	if(bWake)
	{
		Scheduler::WakeAll(&gBusQueue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Connect(void)
{
	byte *pPages = (byte *)Mem->AllocPages(3, 0);
	if(!pPages)
	{
		return false;
	}
	ui64 Answer[MESSAGE_MAX_BYTES / 8];
	for(uint uIndex = 0; uIndex < sizeof(gVersions) / sizeof(gVersions[0]); uIndex++)
	{
		MSGCONNECT Message;
		memset(&Message, 0, sizeof(Message));
		Message.uType = MSG_CONNECT;
		Message.uVersion = gVersions[uIndex];
		Message.uCpu = gCpuNumbers[0];
		Message.uInterruptPage = PointerToPhysical(pPages);
		Message.uMonitorPages[0] = PointerToPhysical(pPages + MEMORY_PAGE_SIZE);
		Message.uMonitorPages[1] = PointerToPhysical(pPages + 2 * MEMORY_PAGE_SIZE);
		if(!PostMessage(&Message, sizeof(Message)) || !WaitForAnswer(MSG_CONNECTED, 0, (byte *)Answer))
		{
			return false;
		}
		if(((const MSGCONNECTED *)Answer)->bSupported)
		{
			Serial->Log("VMBus: version %u.%u", gVersions[uIndex] >> 16, gVersions[uIndex] & 0xFFFF);
			const uint uRequest[2] = { MSG_REQUEST_OFFERS, 0 };
			return PostMessage(uRequest, sizeof(uRequest)) && WaitForAnswer(MSG_ALL_OFFERED, 0, (byte *)Answer);
		}
	}
	Serial->Log("VMBus: this version of Hyper-V is not supported");
	return false;
}

//Opens, closes and reads one channel, as it is needed.
static void ServeChannel(VMBUSCHANNEL *pChannel)
{
	if(!pChannel->bOffered || pChannel->bFailed)
	{
		return;
	}
	if(pChannel->bWanted && !pChannel->bOpen)
	{
		OpenChannel(pChannel);
	}
	else if(!pChannel->bWanted && pChannel->bOpen)
	{
		CloseChannel(pChannel);
	}

	if(pChannel->bPending && pChannel->bOpen)
	{
		pChannel->bPending = false;
		if(pChannel->pService->bInInterrupt)
		{
			const uint uFlags = Irq_Save();
			ReadChannel(pChannel);
			Irq_Restore(uFlags);
		}
		else{
			ReadChannel(pChannel);
		}
	}
}

static void BusThread(void *pArgument)
{
	//The messages come to the first CPU, and the register that asks for the next one is of that CPU. The channels with bInInterrupt interrupt
	//	there too, so turning interrupts off keeps them out.
	Scheduler::PinToFirstCpu();
	const bool bConnected = Connect();
	gSettled = true;
	Scheduler::WakeAll(&gBusQueue);
	if(!bConnected)
	{
		Serial->Log("VMBus: not connected");
		Scheduler::ExitThread();
	}
	ui64 Message[MESSAGE_MAX_BYTES / 8];
	for(;;)
	{
		const uint uSeen = gBusQueue.uGeneration;
		while(TakeMessage((byte *)Message))
		{
			HandleMessage((const byte *)Message);
		}
		for(uint uIndex = 0; uIndex < CHANNELS; uIndex++)
		{
			ServeChannel(&gChannels[uIndex]);
		}
		(void)Scheduler::Wait(&gBusQueue, uSeen, WAIT_FOREVER, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint VMBus::DeviceMemory(const VMBUSCHANNEL *pChannel)
{
	return pChannel->uMegabytes;
}

//Until it is known which devices there are.
static void WaitUntilSettled(uint uTimeout)
{
	const uint uStart = GetTickCount();
	while(gStarted && !gSettled && GetTickCount() - uStart < uTimeout)
	{
		const uint uSeen = gBusQueue.uGeneration;
		if(!gSettled)
		{
			(void)Scheduler::Wait(&gBusQueue, uSeen, 10, false);
		}
	}
}

bool VMBus::IsOffered(const byte *uType)
{
	bool bFound = false;
	WaitUntilSettled(ANSWER_TIME);
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gOfferLock);
	for(uint uOffer = 0; uOffer < gOtherOfferCount && !bFound; uOffer++)
	{
		bFound = memcmp((void *)gOtherOffers[uOffer].uKind, (void *)uType, sizeof(gOtherOffers[uOffer].uKind)) == 0;
	}
	Spin_Release(&gOfferLock);
	Irq_Restore(uFlags);
	return bFound;
}

bool VMBus::AddService(const VMBUSSERVICE *pService)
{
	bool bAdded = false;
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gOfferLock);
	for(uint uIndex = 0; uIndex < PRIMARY_CHANNELS && !bAdded; uIndex++)
	{
		if(!gChannels[uIndex].pService)
		{
			gChannels[uIndex].pService = pService;
			gChannels[uIndex].bWanted = true;
			bAdded = true;
		}
	}
	for(uint uOffer = 0; uOffer < gOtherOfferCount; )
	{
		if(TakeOffer(&gOtherOffers[uOffer]))
		{
			memcpy(&gOtherOffers[uOffer], &gOtherOffers[--gOtherOfferCount], sizeof(MSGOFFER));
		}
		else{
			uOffer++;
		}
	}
	Spin_Release(&gOfferLock);
	Irq_Restore(uFlags);
	Scheduler::WakeAll(&gBusQueue);
	return bAdded;
}

bool VMBus::WaitForOffer(const VMBUSSERVICE *pService, uint uTimeout)
{
	WaitUntilSettled(uTimeout);
	for(uint uIndex = 0; gStarted && uIndex < PRIMARY_CHANNELS; uIndex++)
	{
		if(gChannels[uIndex].pService == pService)
		{
			return gChannels[uIndex].bOffered;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool VMBus::WaitForOpen(const VMBUSSERVICE *pService, uint uTimeout)
{
	const uint uStart = GetTickCount();
	if(!WaitForOffer(pService, uTimeout))
	{
		return false;
	}
	for(;;)
	{
		const uint uSeen = gBusQueue.uGeneration;
		bool bAny = false, bWaiting = false;
		for(uint uIndex = 0; uIndex < PRIMARY_CHANNELS; uIndex++)
		{
			const VMBUSCHANNEL *pChannel = &gChannels[uIndex];
			if(pChannel->pService == pService && pChannel->bOffered && !pChannel->bFailed)
			{
				bAny = bAny || pChannel->bOpened;
				bWaiting = bWaiting || !pChannel->bOpened;
			}
		}
		if(!bWaiting || GetTickCount() - uStart >= uTimeout)
		{
			return bAny;
		}
		(void)Scheduler::Wait(&gBusQueue, uSeen, 10, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint VMBus::Number(const VMBUSCHANNEL *pChannel)
{
	return pChannel->uNumber;
}

//The registers of the CPU that runs this: where messages and events arrive, and with which interrupt.
static void SetUpCpu(void)
{
	const uint uCpu = Scheduler::Cpu()->uIndex;
	gCpuNumbers[uCpu] = (uint)ReadMsr(MSR_VP_INDEX);
	WriteMsr(MSR_MESSAGE_PAGE, PointerToPhysical(MessagePage(uCpu)) | MSR_ENABLE);
	WriteMsr(MSR_EVENT_PAGE, PointerToPhysical(EventPage(uCpu)) | MSR_ENABLE);
	WriteMsr(MSR_INTERRUPT_0 + VMBUS_SOURCE, gVector); //The other bits would mask it, or end the interrupt by itself.
	WriteMsr(MSR_SYNIC_CONTROL, ReadMsr(MSR_SYNIC_CONTROL) | MSR_ENABLE);
}

bool VMBus::Initialize(BootStatusMsg bootStatusMsg)
{
	cpu_info_t Features;
	CPU->ID(CPUID_FEATURES, &Features);
	const uint uRegisters = FEATURE_SYNIC | FEATURE_HYPERCALL;
	const uint uCalls = FEATURE_POST | FEATURE_SIGNAL;
	if((Features.cpuid_eax & uRegisters) != uRegisters || (Features.cpuid_ebx & uCalls) != uCalls || !Smp::EnableApic())
	{
	    bootStatusMsg(BMS_FAIL, "VMBus is not available");
		Serial->Log("VMBus: not available");
		return false;
	}

	//For all CPUs that there could be, the others start later.
	const uint uPages = 2 + 2 * MAX_CPUS;
	byte *pPages = (byte *)Mem->AllocPages(uPages, 0);
	if(!pPages)
	{
        bootStatusMsg(BMS_FAIL, "Failed to allocate memory for VMBus.");
		return false;
	}
	memset(pPages, 0, uPages * MEMORY_PAGE_SIZE);
	gCallPage = pPages;
	gPostInput = (POSTINPUT *)(pPages + MEMORY_PAGE_SIZE);
	gCpuPages = pPages + 2 * MEMORY_PAGE_SIZE;

	gVector = IRQ_AllocateVector("VMBus", BusInterrupt, false);
	if(!gVector)
	{
		bootStatusMsg(BMS_FAIL, "There is no interrupt vector left for the VMBus.");
		return false;
	}

	Scheduler::PinToFirstCpu(); //These registers are of one CPU, see BusThread().
	WriteMsr(MSR_GUEST_ID, GUEST_ID);
	WriteMsr(MSR_HYPERCALL, PointerToPhysical(gCallPage) | MSR_ENABLE);
	if(!(ReadMsr(MSR_HYPERCALL) & MSR_ENABLE))
	{
	    bootStatusMsg(BMS_FAIL, "VMBus calls are not available");
		Serial->Log("VMBus: calls are not available");
		Scheduler::UnpinFromFirstCpu();
		return false;
	}
	SetUpCpu();
	Scheduler::UnpinFromFirstCpu();

	if(Efi::Info())
	{
		SetWanted(&gVideoService, true);
	}
	gStarted = Scheduler::CreateThread("VMBus", BusThread, NULL, VMBUS_STACK_SIZE) != NULL;
	return gStarted;
}

void VMBus::StartOnOthers(void)
{
	if(gStarted)
	{
		Smp::RunOnOthers(SetUpCpu);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

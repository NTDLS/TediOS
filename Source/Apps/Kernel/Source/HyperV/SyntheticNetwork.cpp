////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICNETWORK_CPP_
#define _SYNTHETICNETWORK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network adapter of Hyper-V, the one that is not called "legacy". It is not a card with registers: it is a device of the VMBus.

    Two protocols are on top of each other:
        - NVS: packets of the channel. It shares two large pieces of memory with Hyper-V, and says where in them something is.
        - RNDIS: what is in that memory, the protocol of Microsoft for network cards behind a cable, like USB. A frame has a header of it.

    Sending: the memory is divided into sections. A frame is copied to a free one, and the section is free again when Hyper-V answers.
    Receiving: a packet lists places in the other memory, with a frame at each. They belong to us until the packet is answered.

    The functions of the NETDEVICE are all called with gNetworkLock, so nothing here needs a lock. Only Opened() and Arrived() are not.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "VMBus.h"

#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../Network/NetDevice.h"
#include "../Network/Network.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//NVS. Each message starts with its type and has NVS_BYTES.

#define NVS_INIT				1
#define NVS_INIT_ANSWER			2
#define NVS_NDIS_VERSION		100
#define NVS_RECEIVE_MEMORY		101
#define NVS_RECEIVE_ANSWER		102
#define NVS_SEND_MEMORY			104
#define NVS_SEND_ANSWER			105
#define NVS_RNDIS				107		//There is an RNDIS message in the send memory.
#define NVS_RNDIS_DONE			108
#define NVS_NDIS_CONFIG			125

#define NVS_BYTES				32
#define NVS_GOOD				1
#define NVS_RECEIVE_ID			0xCAFE
#define NVS_SEND_ID				0xFACE
#define NVS_RNDIS_FRAME			0
#define NVS_RNDIS_CONTROL		1

//What is asked for, the newest first. The first one is of Windows Server 2012 R2.
static const uint gNvsVersions[] = { 0x50000, 0x40000, 0x30002 };

typedef struct _tag_Nvs_Message {
	uint uType;
	uint uValues[NVS_BYTES / sizeof(uint) - 1];
} NVSMESSAGE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//RNDIS. Offsets count from the third value of a message.

#define RNDIS_FRAME				1
#define RNDIS_INIT				2
#define RNDIS_QUERY				4
#define RNDIS_SET				5
#define RNDIS_ANSWER			0x80000000u	//With the type of the question.
#define RNDIS_OFFSET_BASE		8

#define OID_CURRENT_ADDRESS		0x01010102
#define OID_PACKET_FILTER		0x0001010E
#define FILTER_DIRECTED			0x1
#define FILTER_BROADCAST		0x8

typedef struct _tag_Rndis_Frame {
	uint uType;
	uint uBytes;				//Of the whole message.
	uint uDataOffset;
	uint uDataBytes;
	uint uUnused[7];			//Extra information, like VLANs and checksums that the card calculates.
} RNDISFRAME;

typedef struct _tag_Rndis_Init {
	uint uType;
	uint uBytes;
	uint uRequest;
	uint uMajor;
	uint uMinor;
	uint uMaxBytes;
} RNDISINIT;

typedef struct _tag_Rndis_Question {	//RNDIS_QUERY and RNDIS_SET.
	uint uType;
	uint uBytes;
	uint uRequest;
	uint uOid;
	uint uValueBytes;
	uint uValueOffset;
	uint uHandle;
	uint uValue;
} RNDISQUESTION;

typedef struct _tag_Rndis_Answer {
	uint uType;
	uint uBytes;
	uint uRequest;
	uint uStatus;				//0 is good.
	uint uValueBytes;			//Only after RNDIS_QUERY, like the rest.
	uint uValueOffset;
	byte Value[104];
} RNDISANSWER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RING_PAGES				16
#define RECEIVE_PAGES			512		//2 MB, for about 1200 frames.
#define SEND_PAGES				256		//1 MB, for about 170 frames.
#define RECEIVE_BYTES			(RECEIVE_PAGES * MEMORY_PAGE_SIZE)
#define SEND_BYTES				(SEND_PAGES * MEMORY_PAGE_SIZE)
#define MAX_SECTIONS			1024
#define NO_SECTION				0xFFFFFFFFu

#define QUESTION_ID				0x10000	//The id of an NVS message that has an answer of its own. A frame has the number of its section.
#define ANSWER_TIME				3000	//Milliseconds
#define SEND_TIME				20

#define FRAMES					4096	//Has to be a power of 2, and more than there are places in the receive memory.
#define MAX_PLACES				1024	//In one packet.

typedef struct _tag_Shared_Packet {		//What is before the data of VMBUS_PACKET_SHARED.
	byte uHeader[16];
	ushort uMemory;
	ushort uReserved;
	uint uCount;
	struct {
		uint uBytes;
		uint uOffset;
	} Places[1];
} SHAREDPACKET;

typedef struct _tag_Received {
	uint uOffset;
	uint uBytes;
	ui64 uId;
	bool bLast;					//The packet is answered after this one.
} RECEIVED;

static struct _tag_Vmbus_Channel * volatile gChannel;
static volatile uint gOpenings;			//How often the channel was opened, which starts everything again.
static uint gSetUp;						//The value of gOpenings that the rest is for.
static volatile bool gReady;			//The network thread wants to hear about frames.
static WAITQUEUE gQueue;				//For the questions while it starts.

static byte *gReceiveMemory;
static byte *gSendMemory;
static uint gReceiveHandle;
static uint gSendHandle;
static byte *gPacket;					//One packet of the ring.

static RECEIVED gFrames[FRAMES];		//They wait for Receive().
static uint gFirstFrame;
static uint gFrameCount;

static bool gBusy[MAX_SECTIONS];
static uint gSections;
static uint gSectionBytes;
static uint gNextSection;

static NVSMESSAGE gNvsAnswer;
static bool gNvsAnswered;
static RNDISANSWER gRndisAnswer;
static bool gRndisAnswered;
static uint gRequest;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The channel.

//Takes everything from the ring: the answers free their sections, the frames wait in gFrames.
static void TakePackets(void)
{
	VMBUSPACKET Packet;
	while(gFrameCount <= FRAMES - MAX_PLACES && VMBus::Receive(gChannel, gPacket, RING_PAGES * MEMORY_PAGE_SIZE, &Packet))
	{
		if(Packet.uType == VMBUS_PACKET_ANSWER)
		{
			if(Packet.uId < gSections)
			{
				gBusy[Packet.uId] = false;
			}
			else if(Packet.uId == QUESTION_ID)
			{
				const uint uBytes = Packet.uBytes - Packet.uOffset;
				memset(&gNvsAnswer, 0, sizeof(gNvsAnswer));
				memcpy(&gNvsAnswer, gPacket + Packet.uOffset, uBytes < sizeof(gNvsAnswer) ? uBytes : sizeof(gNvsAnswer));
				gNvsAnswered = true;
			}
		}
		else if(Packet.uType == VMBUS_PACKET_SHARED)
		{
			const SHAREDPACKET *pShared = (const SHAREDPACKET *)gPacket;
			const uint uRoom = (Packet.uOffset > 24) ? (Packet.uOffset - 24) / sizeof(pShared->Places[0]) : 0;
			const uint uCount = (pShared->uCount < uRoom) ? pShared->uCount : uRoom;
			for(uint uPlace = 0; uPlace < uCount && uPlace < MAX_PLACES; uPlace++)
			{
				RECEIVED *pFrame = &gFrames[(gFirstFrame + gFrameCount++) & (FRAMES - 1)];
				pFrame->uOffset = pShared->Places[uPlace].uOffset;
				pFrame->uBytes = pShared->Places[uPlace].uBytes;
				pFrame->uId = Packet.uId;
				pFrame->bLast = (uPlace == uCount - 1 || uPlace == MAX_PLACES - 1);
			}
		}
	}
}

//Copies the frame from an RNDIS message to pOut, which can be NULL. Returns its size, 0 for all other messages.
static uint ReadMessage(const byte *pMessage, uint uBytes, byte *pOut)
{
	const RNDISFRAME *pFrame = (const RNDISFRAME *)pMessage;
	if(uBytes < 16)
	{
		return 0;
	}
	if(pFrame->uType == RNDIS_FRAME)
	{
		const uint uLength = pFrame->uDataBytes;
		const uint uOffset = pFrame->uDataOffset;
		if(uLength > ETH_MAX_FRAME || uOffset > uBytes || (ui64)uOffset + RNDIS_OFFSET_BASE + uLength > uBytes || !pOut)
		{
			return 0;
		}
		memcpy(pOut, pMessage + RNDIS_OFFSET_BASE + uOffset, uLength);
		return uLength;
	}
	if((pFrame->uType & RNDIS_ANSWER) && ((const RNDISANSWER *)pMessage)->uRequest == gRequest)
	{
		memset(&gRndisAnswer, 0, sizeof(gRndisAnswer));
		memcpy(&gRndisAnswer, pMessage, uBytes < sizeof(gRndisAnswer) ? uBytes : sizeof(gRndisAnswer));
		gRndisAnswered = true;
	}
	return 0;
}

//The next frame, 0 if there is none.
static uint ReceiveFrame(byte *pOut)
{
	uint uLength = 0;
	TakePackets();
	while(gFrameCount && !uLength)
	{
		const RECEIVED *pFrame = &gFrames[gFirstFrame];
		//Read before the answer: after that, the place can be used again. Without space for the answer, this frame is read again later.
		if(pFrame->uOffset < RECEIVE_BYTES && pFrame->uBytes <= RECEIVE_BYTES - pFrame->uOffset)
		{
			uLength = ReadMessage(gReceiveMemory + pFrame->uOffset, pFrame->uBytes, pOut);
		}
		if(pFrame->bLast)
		{
			NVSMESSAGE Done;
			memset(&Done, 0, sizeof(Done));
			Done.uType = NVS_RNDIS_DONE;
			Done.uValues[0] = NVS_GOOD;
			if(!VMBus::Send(gChannel, &Done, sizeof(Done), pFrame->uId, false, VMBUS_PACKET_ANSWER))
			{
				return 0;
			}
		}
		gFirstFrame = (gFirstFrame + 1) & (FRAMES - 1);
		gFrameCount--;
	}
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sending.

//Waits a little if all are in use.
static uint FindSection(void)
{
	const uint uStart = GetTickCount();
	do
	{
		for(uint uTry = 0; uTry < gSections; uTry++)
		{
			const uint uSection = gNextSection;
			gNextSection = (gNextSection + 1) % gSections;
			if(!gBusy[uSection])
			{
				return uSection;
			}
		}
		TakePackets();
		__asm__ __volatile__ ("pause");
	} while(GetTickCount() - uStart < SEND_TIME);
	return NO_SECTION;
}

//Sends what is in a section.
static bool SendSection(uint uSection, uint uKind, uint uBytes)
{
	NVSMESSAGE Message;
	memset(&Message, 0, sizeof(Message));
	Message.uType = NVS_RNDIS;
	Message.uValues[0] = uKind;
	Message.uValues[1] = uSection;
	Message.uValues[2] = uBytes;
	gBusy[uSection] = true;
	if(!VMBus::Send(gChannel, &Message, sizeof(Message), uSection, true))
	{
		gBusy[uSection] = false;
		return false;
	}
	return true;
}

static bool SyntheticSend(const byte *pFrame, uint uLength)
{
	const uint uSection = (gSetUp == gOpenings && gSections) ? FindSection() : NO_SECTION;
	if(uSection == NO_SECTION || uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	byte *pSection = gSendMemory + uSection * gSectionBytes;
	RNDISFRAME *pHeader = (RNDISFRAME *)pSection;
	const uint uPadded = (uLength < ETH_MIN_FRAME) ? ETH_MIN_FRAME : uLength;
	memset(pHeader, 0, sizeof(RNDISFRAME));
	pHeader->uType = RNDIS_FRAME;
	pHeader->uBytes = sizeof(RNDISFRAME) + uPadded;
	pHeader->uDataOffset = sizeof(RNDISFRAME) - RNDIS_OFFSET_BASE;
	pHeader->uDataBytes = uPadded;
	memcpy(pSection + sizeof(RNDISFRAME), pFrame, uLength);
	memset(pSection + sizeof(RNDISFRAME) + uLength, 0, uPadded - uLength);
	return SendSection(uSection, NVS_RNDIS_FRAME, pHeader->uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The start: questions, each one after the answer to the one before.

//Reads what arrives until *pAnswered. Frames that come so early are lost.
static bool WaitForAnswer(const bool *pAnswered)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = gQueue.uGeneration;
		(void)VMBus::AllowInterrupts(gChannel, true);
		while(TakePackets(), gFrameCount)
		{
			(void)ReceiveFrame(NULL);
		}
		if(*pAnswered)
		{
			return true;
		}
		if(GetTickCount() - uStart >= ANSWER_TIME)
		{
			return false;
		}
		(void)Scheduler::Wait(&gQueue, uSeen, 100, false);
	}
}

//Sends an NVS message, and waits for an answer of this type.
static bool AskNvs(const NVSMESSAGE *pMessage, uint uAnswer)
{
	gNvsAnswered = false;
	return VMBus::Send(gChannel, pMessage, sizeof(NVSMESSAGE), QUESTION_ID, true) && WaitForAnswer(&gNvsAnswered)
		&& gNvsAnswer.uType == uAnswer;
}

static bool AskRndis(const void *pMessage, uint uBytes)
{
	const uint uSection = FindSection();
	if(uSection == NO_SECTION)
	{
		return false;
	}
	memcpy(gSendMemory + uSection * gSectionBytes, pMessage, uBytes);
	gRndisAnswered = false;
	return SendSection(uSection, NVS_RNDIS_CONTROL, uBytes) && WaitForAnswer(&gRndisAnswered)
		&& gRndisAnswer.uType == (*(const uint *)pMessage | RNDIS_ANSWER) && gRndisAnswer.uStatus == 0;
}

//Agrees on a version. Returns it, 0 if there is none.
static uint AskVersion(void)
{
	for(uint uIndex = 0; uIndex < sizeof(gNvsVersions) / sizeof(gNvsVersions[0]); uIndex++)
	{
		NVSMESSAGE Init;
		memset(&Init, 0, sizeof(Init));
		Init.uType = NVS_INIT;
		Init.uValues[0] = gNvsVersions[uIndex]; //The oldest and the newest that would do.
		Init.uValues[1] = gNvsVersions[uIndex];
		if(AskNvs(&Init, NVS_INIT_ANSWER) && gNvsAnswer.uValues[2] == NVS_GOOD)
		{
			return gNvsVersions[uIndex];
		}
	}
	return 0;
}

//Says where the memory is that Opened() has shared.
static bool AskMemory(void)
{
	NVSMESSAGE Memory;
	memset(&Memory, 0, sizeof(Memory));
	Memory.uType = NVS_RECEIVE_MEMORY;
	Memory.uValues[0] = gReceiveHandle;
	Memory.uValues[1] = NVS_RECEIVE_ID;
	if(!AskNvs(&Memory, NVS_RECEIVE_ANSWER) || gNvsAnswer.uValues[0] != NVS_GOOD)
	{
		return false;
	}
	Memory.uType = NVS_SEND_MEMORY;
	Memory.uValues[0] = gSendHandle;
	Memory.uValues[1] = NVS_SEND_ID;
	if(!AskNvs(&Memory, NVS_SEND_ANSWER) || gNvsAnswer.uValues[0] != NVS_GOOD)
	{
		return false;
	}
	gSectionBytes = gNvsAnswer.uValues[1];
	if(gSectionBytes < sizeof(RNDISFRAME) + ETH_MAX_FRAME || gSectionBytes > SEND_BYTES)
	{
		return false;
	}
	gSections = SEND_BYTES / gSectionBytes;
	gSections = (gSections > MAX_SECTIONS) ? MAX_SECTIONS : gSections;
	return true;
}

//All questions, in the order that Hyper-V wants. Returns what went wrong, NULL if nothing did.
static const char *SetUp(byte *pMac)
{
	gSetUp = gOpenings;
	gFrameCount = 0;
	gSections = 0;
	gNextSection = 0;
	memset(gBusy, 0, sizeof(gBusy));

	const uint uVersion = AskVersion();
	if(!uVersion)
	{
		return "the version";
	}
	NVSMESSAGE Message;
	memset(&Message, 0, sizeof(Message));
	Message.uType = NVS_NDIS_CONFIG;
	Message.uValues[0] = ETH_MAX_FRAME;
	(void)VMBus::Send(gChannel, &Message, sizeof(Message), 0, false);
	memset(&Message, 0, sizeof(Message));
	Message.uType = NVS_NDIS_VERSION;
	Message.uValues[0] = 6;
	Message.uValues[1] = (uVersion > 0x40000) ? 30 : 1;
	(void)VMBus::Send(gChannel, &Message, sizeof(Message), 0, false);
	if(!AskMemory())
	{
		return "the memory";
	}

	const RNDISINIT Init = { RNDIS_INIT, sizeof(RNDISINIT), ++gRequest, 1, 0, 0x4000 };
	if(!AskRndis(&Init, sizeof(Init)))
	{
		return "RNDIS";
	}
	const uint uQuestionBytes = sizeof(RNDISQUESTION) - sizeof(uint);
	const RNDISQUESTION Address = { RNDIS_QUERY, uQuestionBytes, ++gRequest, OID_CURRENT_ADDRESS, 0, uQuestionBytes - RNDIS_OFFSET_BASE, 0, 0 };
	if(!AskRndis(&Address, uQuestionBytes) || gRndisAnswer.uValueBytes < 6
		|| gRndisAnswer.uValueOffset + RNDIS_OFFSET_BASE > sizeof(gRndisAnswer) - 6)
	{
		return "its address";
	}
	memcpy(pMac, (const byte *)&gRndisAnswer + RNDIS_OFFSET_BASE + gRndisAnswer.uValueOffset, 6);

	const RNDISQUESTION Filter = { RNDIS_SET, sizeof(RNDISQUESTION), ++gRequest, OID_PACKET_FILTER, sizeof(uint),
		uQuestionBytes - RNDIS_OFFSET_BASE, 0, FILTER_DIRECTED | FILTER_BROADCAST };
	return AskRndis(&Filter, sizeof(Filter)) ? NULL : "the filter";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For Network.cpp.

static uint SyntheticReceive(byte *pOut)
{
	if(gSetUp != gOpenings)
	{
		//The adapter was taken away and is back.
		byte uMac[6];
		const char *sWrong = SetUp(uMac);
		Serial->Log("Network: the adapter is back%s%s", sWrong ? ", but it did not answer about " : "", sWrong ? sWrong : "");
	}
	return ReceiveFrame(pOut);
}

static void SyntheticEnableInterrupts(void)
{
	if(VMBus::AllowInterrupts(gChannel, true) || gFrameCount)
	{
		Network::Interrupt();
	}
}

static void SyntheticDisableInterrupts(void)
{
	(void)VMBus::AllowInterrupts(gChannel, false);
}

bool Synthetic_Probe(NETDEVICE *pDevice)
{
	if(!VMBus::WaitForOffer(&gNetworkService, ANSWER_TIME))
	{
		return false;
	}
	const uint uStart = GetTickCount();
	while(!gOpenings && GetTickCount() - uStart < ANSWER_TIME)
	{
		const uint uSeen = gQueue.uGeneration;
		if(!gOpenings)
		{
			(void)Scheduler::Wait(&gQueue, uSeen, 100, false);
		}
	}
	if(!gOpenings)
	{
		Serial->Log("Network: the adapter of Hyper-V could not be opened");
		return false;
	}
	const char *sWrong = SetUp(pDevice->uMac);
	if(sWrong)
	{
		Serial->Log("Network: the adapter of Hyper-V did not answer about %s", sWrong);
		return false;
	}
	pDevice->sName = "Hyper-V Network Adapter";
	pDevice->uIrq = NO_IRQ;
	pDevice->bOwnInterrupts = true;
	pDevice->EnableInterrupts = SyntheticEnableInterrupts;
	pDevice->DisableInterrupts = SyntheticDisableInterrupts;
	pDevice->Send = SyntheticSend;
	pDevice->Receive = SyntheticReceive;
	gReady = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For the VMBus.

static void Arrived(struct _tag_Vmbus_Channel *pChannel);

//By the thread of the VMBus. The questions come later, by whoever uses the adapter.
static void Opened(struct _tag_Vmbus_Channel *pChannel)
{
	if(!gReceiveMemory)
	{
		gPacket = (byte *)malloc(RING_PAGES * MEMORY_PAGE_SIZE);
		gSendMemory = (byte *)Mem->AllocPages(SEND_PAGES, 0);
		gReceiveMemory = (gPacket && gSendMemory) ? (byte *)Mem->AllocPages(RECEIVE_PAGES, 0) : NULL;
	}
	if(gReceiveMemory)
	{
		gReceiveHandle = VMBus::Share(pChannel, gReceiveMemory, RECEIVE_PAGES);
		gSendHandle = gReceiveHandle ? VMBus::Share(pChannel, gSendMemory, SEND_PAGES) : 0;
	}
	if(!gReceiveMemory || !gSendHandle)
	{
		Serial->Log("Network: no memory for the adapter of Hyper-V");
		return;
	}
	gChannel = pChannel;
	gOpenings++;
	Arrived(pChannel);
}

//In the interrupt.
static void Arrived(struct _tag_Vmbus_Channel *pChannel)
{
	Scheduler::WakeAll(&gQueue);
	if(gReady)
	{
		Network::Interrupt();
	}
}

//f8615163-df3e-46c5-913f-f2d2f965ed0e
const VMBUSSERVICE gNetworkService = { "Network",
	{ 0x63, 0x51, 0x61, 0xF8, 0x3E, 0xDF, 0xC5, 0x46, 0x91, 0x3F, 0xF2, 0xD2, 0xF9, 0x65, 0xED, 0x0E },
	false, Opened, NULL, Arrived, RING_PAGES };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HYPERVNETWORK_CPP_
#define _HYPERVNETWORK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network adapter of Hyper-V, the one that is not called "legacy". It is not a card with registers: it is a device of the VMBus.

    Two protocols are on top of each other:
        - NVS: packets of the channel. It shares two large pieces of memory with Hyper-V, and says where in them something is.
        - RNDIS: what is in that memory, the protocol of Microsoft for network cards behind a cable, like USB. A frame has a header of it.

    Sending: the memory is divided into sections. A frame is copied to a free one, and the section is free again when Hyper-V answers.
    Receiving: a packet lists places in the other memory, with a frame at each. They belong to us until the packet is answered.

    Queues: Hyper-V offers more channels when it is asked for them, up to one for each CPU. It puts the frames of a connection always in the same
        one, by its hash, see NetStack.h. An answer comes in the channel of the packet. So each channel has its own part of the send memory, and
        the CPUs only share a QUEUE when they send for the same lane. The receive memory is for all.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Hyper-V Network Adapter", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_VMBUS, { 0xF8615163, 0x46C5DF3E, 0xD2F23F91, 0x0EED65F9 } }	//The same as in gNetworkService.
}};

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
#define NVS_MORE_CHANNELS		133		//Also the type of the answer.
#define NVS_FIRST_WITH_MORE		0x50000	//The version that has it.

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
#define OID_HASH_ABILITIES		0x00010203	//What it can do with several queues.
#define OID_HASH_SETTINGS		0x00010204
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

typedef struct _tag_Hash_Abilities {
	uint uHeader;
	uint uFlags;
	uint uInterrupts;
	uint uQueues;
	uint uFlows;
} HASHABILITIES;
#define HASH_ABILITIES_HEADER	(0x88u | (2u << 8) | (sizeof(HASHABILITIES) << 16)) //Type, version and size.

typedef struct _tag_Hash_Settings {
	uint uHeader;
	uint uFlags;
	uint uKind;
	uint uTableBytes;
	uint uTableOffset;			//From the start.
	uint uKeyBytes;
	uint uKeyOffset;
	uint uUnused[3];			//Which CPUs, that is for real cards.
	uint uQueues[NET_FLOWS];	//The queue for each result of the hash.
	byte Key[NET_KEY_BYTES];
} HASHSETTINGS;
#define HASH_SETTINGS_BYTES		40		//Up to uQueues.
#define HASH_SETTINGS_HEADER	(0x89u | (2u << 8) | (HASH_SETTINGS_BYTES << 16))
#define HASH_KIND				0x301	//"Toeplitz", of the addresses of IPv4, and with the ports for TCP.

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
#define RECEIVE_PAGES			1024	//4 MB, for about 2400 frames.
#define SEND_PAGES				512		//2 MB, for about 340 frames.
#define RECEIVE_BYTES			(RECEIVE_PAGES * MEMORY_PAGE_SIZE)
#define SEND_BYTES				(SEND_PAGES * MEMORY_PAGE_SIZE)
#define MAX_SECTIONS			1024
#define NO_SECTION				0xFFFFFFFFu

#define QUESTION_ID				0x10000	//The id of an NVS message that has an answer of its own. A frame has the number of its section.
#define ANSWER_TIME				3000	//Milliseconds
#define SEND_TIME				20
#define CHANNELS_TIME			500		//For all channels to open.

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

typedef struct _tag_Queue {		//One for each channel.
	struct _tag_Vmbus_Channel * volatile pChannel; //Stays when it is closed: another CPU can still use it, which does nothing then.
	volatile uint uOpening;		//The value of gOpenings that the channel was opened for.
	SPINLOCK Lock;				//For everything below, with interrupts off.
	byte *pPacket;				//One packet of the ring.
	RECEIVED *pFrames;			//FRAMES of them, they wait for Receive(). Only its thread takes them out.
	uint uFirstFrame;
	uint uFrameCount;
	uint uFirstSection;			//Its part of the send memory.
	uint uSections;
	uint uNextSection;
} QUEUE;

static QUEUE gQueues[NET_MAX_LANES];
static volatile uint gUsed;				//How many work. 0 while it starts.
static volatile uint gOpenings;			//How often the primary channel was opened, which starts everything again.
static volatile uint gSetUp;			//The value of gOpenings that the rest is for.
static volatile bool gReady;			//The threads of the network want to hear about frames.
static volatile bool gAsking;			//Somebody waits in WaitForAnswer().
static WAITQUEUE gAnswers;				//For the questions while it starts.

static byte *gReceiveMemory;
static byte *gSendMemory;
static uint gReceiveHandle;
static uint gSendHandle;
static uint gSectionBytes;
static uint gSections;
static volatile bool gBusy[MAX_SECTIONS];

static NVSMESSAGE gNvsAnswer;
static bool gNvsAnswered;
static RNDISANSWER gRndisAnswer;
static bool gRndisAnswered;
static uint gRequest;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The channel.

static uint LockQueue(QUEUE *pQueue)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pQueue->Lock);
	return uFlags;
}

static void UnlockQueue(QUEUE *pQueue, uint uFlags)
{
	Spin_Release(&pQueue->Lock);
	Irq_Restore(uFlags);
}

//Takes everything from the ring: the answers free their sections, the frames wait in pFrames. With the lock of the queue.
static void TakePackets(QUEUE *pQueue)
{
	VMBUSPACKET Packet;
	while(pQueue->uFrameCount <= FRAMES - MAX_PLACES
		&& VMBus::Receive(pQueue->pChannel, pQueue->pPacket, RING_PAGES * MEMORY_PAGE_SIZE, &Packet))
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
				memcpy(&gNvsAnswer, pQueue->pPacket + Packet.uOffset, uBytes < sizeof(gNvsAnswer) ? uBytes : sizeof(gNvsAnswer));
				gNvsAnswered = true;
			}
		}
		else if(Packet.uType == VMBUS_PACKET_SHARED)
		{
			const SHAREDPACKET *pShared = (const SHAREDPACKET *)pQueue->pPacket;
			const uint uRoom = (Packet.uOffset > 24) ? (Packet.uOffset - 24) / sizeof(pShared->Places[0]) : 0;
			const uint uCount = (pShared->uCount < uRoom) ? pShared->uCount : uRoom;
			for(uint uPlace = 0; uPlace < uCount && uPlace < MAX_PLACES; uPlace++)
			{
				RECEIVED *pFrame = &pQueue->pFrames[(pQueue->uFirstFrame + pQueue->uFrameCount++) & (FRAMES - 1)];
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

//The next frame, 0 if there is none. Only the thread of the queue.
static uint ReceiveFrame(QUEUE *pQueue, byte *pOut)
{
	uint uLength = 0;
	while(!uLength)
	{
		uint uFlags = LockQueue(pQueue);
		const uint uSetUp = gSetUp;
		if(!pQueue->uFrameCount)
		{
			TakePackets(pQueue);
		}
		const bool bThere = (pQueue->uFrameCount > 0);
		const RECEIVED Frame = pQueue->pFrames[pQueue->uFirstFrame];
		UnlockQueue(pQueue, uFlags);
		if(!bThere)
		{
			return 0;
		}

		//Read before the answer: after that, the place can be used again. Without space for the answer, this frame is read again later.
		if(Frame.uOffset < RECEIVE_BYTES && Frame.uBytes <= RECEIVE_BYTES - Frame.uOffset)
		{
			uLength = ReadMessage(gReceiveMemory + Frame.uOffset, Frame.uBytes, pOut);
		}
		if(Frame.bLast)
		{
			NVSMESSAGE Done;
			memset(&Done, 0, sizeof(Done));
			Done.uType = NVS_RNDIS_DONE;
			Done.uValues[0] = NVS_GOOD;
			if(!VMBus::Send(pQueue->pChannel, &Done, sizeof(Done), Frame.uId, false, VMBUS_PACKET_ANSWER))
			{
				return 0;
			}
		}
		uFlags = LockQueue(pQueue);
		const bool bSame = (gSetUp == uSetUp); //Else SetUp() has emptied the queue, or waits for this lock to do it.
		if(bSame)
		{
			pQueue->uFirstFrame = (pQueue->uFirstFrame + 1) & (FRAMES - 1);
			pQueue->uFrameCount--;
		}
		UnlockQueue(pQueue, uFlags);
		if(!bSame)
		{
			return 0;
		}
	}
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sending.

//A free section, which is busy from now on. Waits a little if all are.
static uint TakeSection(QUEUE *pQueue)
{
	const uint uStart = GetTickCount();
	do
	{
		uint uFound = NO_SECTION;
		const uint uFlags = LockQueue(pQueue);
		for(uint uRound = 0; uRound < 2 && uFound == NO_SECTION; uRound++)
		{
			for(uint uTry = 0; uTry < pQueue->uSections && uFound == NO_SECTION; uTry++)
			{
				const uint uSection = pQueue->uFirstSection + pQueue->uNextSection;
				pQueue->uNextSection = (pQueue->uNextSection + 1) % pQueue->uSections;
				if(!gBusy[uSection])
				{
					gBusy[uSection] = true;
					uFound = uSection;
				}
			}
			if(uFound == NO_SECTION)
			{
				TakePackets(pQueue);
			}
		}
		UnlockQueue(pQueue, uFlags);
		if(uFound != NO_SECTION)
		{
			return uFound;
		}
		__asm__ __volatile__ ("pause");
	} while(GetTickCount() - uStart < SEND_TIME);
	return NO_SECTION;
}

//Sends what is in a section.
static bool SendSection(QUEUE *pQueue, uint uSection, uint uKind, uint uBytes)
{
	NVSMESSAGE Message;
	memset(&Message, 0, sizeof(Message));
	Message.uType = NVS_RNDIS;
	Message.uValues[0] = uKind;
	Message.uValues[1] = uSection;
	Message.uValues[2] = uBytes;
	if(!VMBus::Send(pQueue->pChannel, &Message, sizeof(Message), uSection, true))
	{
		gBusy[uSection] = false;
		return false;
	}
	return true;
}

static bool SyntheticSend(const byte *pFrame, uint uLength, uint uQueue)
{
	const uint uUsed = gUsed;
	if(!uUsed || gSetUp != gOpenings || uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	QUEUE *pQueue = &gQueues[uQueue % uUsed];
	const uint uSection = TakeSection(pQueue);
	if(uSection == NO_SECTION)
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
	return SendSection(pQueue, uSection, NVS_RNDIS_FRAME, pHeader->uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The start: questions, each one after the answer to the one before.

//Reads what arrives in the primary channel until *pAnswered. Frames that come so early are lost.
static bool WaitForAnswer(const bool *pAnswered)
{
	QUEUE *pQueue = &gQueues[0];
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = gAnswers.uGeneration;
		(void)VMBus::AllowInterrupts(pQueue->pChannel, true);
		(void)ReceiveFrame(pQueue, NULL); //All of them, without a place to put them.
		if(*pAnswered)
		{
			return true;
		}
		if(GetTickCount() - uStart >= ANSWER_TIME)
		{
			return false;
		}
		(void)Scheduler::Wait(&gAnswers, uSeen, 100, false);
	}
}

//Sends an NVS message, and waits for an answer of this type.
static bool AskNvs(const NVSMESSAGE *pMessage, uint uAnswer)
{
	gNvsAnswered = false;
	return VMBus::Send(gQueues[0].pChannel, pMessage, sizeof(NVSMESSAGE), QUESTION_ID, true) && WaitForAnswer(&gNvsAnswered)
		&& gNvsAnswer.uType == uAnswer;
}

static bool AskRndis(const void *pMessage, uint uBytes)
{
	const uint uSection = TakeSection(&gQueues[0]);
	if(uSection == NO_SECTION)
	{
		return false;
	}
	memcpy(gSendMemory + uSection * gSectionBytes, pMessage, uBytes);
	gRndisAnswered = false;
	return SendSection(&gQueues[0], uSection, NVS_RNDIS_CONTROL, uBytes) && WaitForAnswer(&gRndisAnswered)
		&& gRndisAnswer.uType == (*(const uint *)pMessage | RNDIS_ANSWER) && gRndisAnswer.uStatus == 0;
}

//Reads or sets a value of the adapter, uType is RNDIS_QUERY or RNDIS_SET. The answer is in gRndisAnswer.
static bool AskValue(uint uType, uint uOid, const void *pValue, uint uBytes)
{
	const uint uQuestionBytes = sizeof(RNDISQUESTION) - sizeof(uint);
	byte Message[sizeof(RNDISQUESTION) + sizeof(HASHSETTINGS)];
	if(uBytes > sizeof(HASHSETTINGS))
	{
		return false;
	}
	RNDISQUESTION *pQuestion = (RNDISQUESTION *)Message;
	pQuestion->uType = uType;
	pQuestion->uBytes = uQuestionBytes + uBytes;
	pQuestion->uRequest = ++gRequest;
	pQuestion->uOid = uOid;
	pQuestion->uValueBytes = uBytes;
	pQuestion->uValueOffset = uQuestionBytes - RNDIS_OFFSET_BASE;
	pQuestion->uHandle = 0;
	memcpy(Message + uQuestionBytes, pValue, uBytes);
	return AskRndis(Message, uQuestionBytes + uBytes);
}

//The value that RNDIS_QUERY got, NULL if it is shorter than this.
static const byte *AnsweredValue(uint uBytes)
{
	const uint uOffset = gRndisAnswer.uValueOffset;
	const bool bThere = gRndisAnswer.uValueBytes >= uBytes && uOffset <= sizeof(gRndisAnswer) - RNDIS_OFFSET_BASE - uBytes;
	return bThere ? (const byte *)&gRndisAnswer + RNDIS_OFFSET_BASE + uOffset : NULL;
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

//Gives each queue a part of the send memory. Only while none of it is busy.
static void ShareSections(uint uQueues)
{
	for(uint uQueue = 0; uQueue < uQueues; uQueue++)
	{
		gQueues[uQueue].uSections = gSections / uQueues;
		gQueues[uQueue].uFirstSection = uQueue * gQueues[uQueue].uSections;
		gQueues[uQueue].uNextSection = 0;
	}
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
	ShareSections(1);
	return true;
}

//How many channels have opened, without a gap.
static uint CountChannels(uint uWanted)
{
	uint uCount = 1;
	while(uCount < uWanted && gQueues[uCount].uOpening == gOpenings)
	{
		uCount++;
	}
	return uCount;
}

//Asks for one channel for each lane, and says which frames go to which. Returns how many there are, 1 if it did not work.
static uint AskChannels(void)
{
	HASHABILITIES Abilities;
	memset(&Abilities, 0, sizeof(Abilities));
	Abilities.uHeader = HASH_ABILITIES_HEADER;
	uint uWanted = NetStack::uLanes;
	if(uWanted < 2 || !AskValue(RNDIS_QUERY, OID_HASH_ABILITIES, &Abilities, sizeof(Abilities)))
	{
		return 1;
	}
	const HASHABILITIES *pAnswer = (const HASHABILITIES *)AnsweredValue(sizeof(uint) * 4);
	if(!pAnswer || pAnswer->uQueues < 2)
	{
		return 1;
	}
	uWanted = (pAnswer->uQueues < uWanted) ? pAnswer->uQueues : uWanted;

	NVSMESSAGE More;
	memset(&More, 0, sizeof(More));
	More.uType = NVS_MORE_CHANNELS;
	More.uValues[0] = 1; //Make them.
	More.uValues[1] = uWanted - 1;
	if(!AskNvs(&More, NVS_MORE_CHANNELS) || gNvsAnswer.uValues[0] != NVS_GOOD)
	{
		return 1;
	}
	uWanted = (gNvsAnswer.uValues[1] + 1 < uWanted) ? gNvsAnswer.uValues[1] + 1 : uWanted;
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = gAnswers.uGeneration;
		if(CountChannels(uWanted) == uWanted || GetTickCount() - uStart >= CHANNELS_TIME)
		{
			break;
		}
		(void)Scheduler::Wait(&gAnswers, uSeen, 100, false);
	}

	const uint uQueues = CountChannels(uWanted);
	static HASHSETTINGS Settings;
	memset(&Settings, 0, sizeof(Settings));
	Settings.uHeader = HASH_SETTINGS_HEADER;
	Settings.uKind = HASH_KIND;
	Settings.uTableBytes = sizeof(Settings.uQueues);
	Settings.uTableOffset = HASH_SETTINGS_BYTES;
	Settings.uKeyBytes = NET_KEY_BYTES;
	Settings.uKeyOffset = HASH_SETTINGS_BYTES + sizeof(Settings.uQueues);
	for(uint uFlow = 0; uFlow < NET_FLOWS; uFlow++)
	{
		Settings.uQueues[uFlow] = (uFlow % NetStack::uLanes) % uQueues; //See FlowLane().
	}
	memcpy(Settings.Key, gFlowKey, NET_KEY_BYTES);
	return AskValue(RNDIS_SET, OID_HASH_SETTINGS, &Settings, sizeof(Settings)) ? uQueues : 1;
}

//All questions, in the order that Hyper-V wants. Returns what went wrong, NULL if nothing did.
static const char *SetUp(byte *pMac)
{
	gUsed = 0;
	gSetUp = gOpenings;
	gSections = 0;
	memset((void *)gBusy, 0, sizeof(gBusy));
	for(uint uQueue = 0; uQueue < NET_MAX_LANES; uQueue++)
	{
		QUEUE *pQueue = &gQueues[uQueue];
		const uint uFlags = LockQueue(pQueue);
		pQueue->uFirstFrame = 0;
		pQueue->uFrameCount = 0;
		UnlockQueue(pQueue, uFlags);
	}

	const uint uVersion = AskVersion();
	if(!uVersion)
	{
		return "the version";
	}
	NVSMESSAGE Message;
	memset(&Message, 0, sizeof(Message));
	Message.uType = NVS_NDIS_CONFIG;
	Message.uValues[0] = ETH_MAX_FRAME;
	(void)VMBus::Send(gQueues[0].pChannel, &Message, sizeof(Message), 0, false);
	memset(&Message, 0, sizeof(Message));
	Message.uType = NVS_NDIS_VERSION;
	Message.uValues[0] = 6;
	Message.uValues[1] = (uVersion > 0x40000) ? 30 : 1;
	(void)VMBus::Send(gQueues[0].pChannel, &Message, sizeof(Message), 0, false);
	if(!AskMemory())
	{
		return "the memory";
	}

	const RNDISINIT Init = { RNDIS_INIT, sizeof(RNDISINIT), ++gRequest, 1, 0, 0x4000 };
	if(!AskRndis(&Init, sizeof(Init)))
	{
		return "RNDIS";
	}
	const byte uNoValue[6] = { 0 };
	if(!AskValue(RNDIS_QUERY, OID_CURRENT_ADDRESS, uNoValue, 0) || !AnsweredValue(6))
	{
		return "its address";
	}
	memcpy(pMac, AnsweredValue(6), 6);

	const uint uQueues = (uVersion >= NVS_FIRST_WITH_MORE) ? AskChannels() : 1;
	const uint uFilter = FILTER_DIRECTED | FILTER_BROADCAST;
	if(!AskValue(RNDIS_SET, OID_PACKET_FILTER, &uFilter, sizeof(uFilter)))
	{
		return "the filter";
	}
	ShareSections(uQueues);
	gUsed = uQueues;
	Serial->Log("Network: %u channel%s", uQueues, (uQueues == 1) ? "" : "s");
	return NULL;
}

//The same, while others know that somebody waits for the answers.
static const char *Start(byte *pMac)
{
	gAsking = true;
	const char *sWrong = SetUp(pMac);
	gAsking = false;
	return sWrong;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For Network.cpp.

static uint SyntheticReceive(byte *pOut, uint uQueue)
{
	if(gSetUp != gOpenings && uQueue == 0)
	{
		//The adapter was taken away and is back.
		byte uMac[6];
		const char *sWrong = Start(uMac);
		Serial->Log("Network: the adapter is back%s%s", sWrong ? ", but it did not answer about " : "", sWrong ? sWrong : "");
	}
	return (uQueue < gUsed) ? ReceiveFrame(&gQueues[uQueue], pOut) : 0;
}

static void SyntheticEnableInterrupts(uint uQueue)
{
	if(uQueue < gUsed && (VMBus::AllowInterrupts(gQueues[uQueue].pChannel, true) || gQueues[uQueue].uFrameCount))
	{
		Network::Interrupt(uQueue);
	}
}

static void SyntheticDisableInterrupts(uint uQueue)
{
	(void)VMBus::AllowInterrupts(gQueues[uQueue].pChannel, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For the VMBus.

static void Arrived(struct _tag_Vmbus_Channel *pChannel);

//Memory for what waits in a queue, once. False if there is none.
static bool PrepareQueue(QUEUE *pQueue)
{
	pQueue->pPacket = pQueue->pPacket ? pQueue->pPacket : (byte *)malloc(RING_PAGES * MEMORY_PAGE_SIZE);
	pQueue->pFrames = pQueue->pFrames ? pQueue->pFrames : (RECEIVED *)calloc(FRAMES, sizeof(RECEIVED));
	return pQueue->pPacket && pQueue->pFrames;
}

//By the thread of the VMBus. The questions come later, by whoever uses the adapter.
static void Opened(struct _tag_Vmbus_Channel *pChannel)
{
	const uint uNumber = VMBus::Number(pChannel);
	QUEUE *pQueue = &gQueues[uNumber];
	const bool bMemory = PrepareQueue(pQueue);
	if(uNumber > 0)
	{
		if(bMemory)
		{
			pQueue->pChannel = pChannel;
			pQueue->uOpening = gOpenings;
		}
		Scheduler::WakeAll(&gAnswers);
		return;
	}

	if(!gReceiveMemory)
	{
		gSendMemory = gSendMemory ? gSendMemory : (byte *)Mem->AllocPages(SEND_PAGES, 0);
		gReceiveMemory = gSendMemory ? (byte *)Mem->AllocPages(RECEIVE_PAGES, 0) : NULL;
	}
	if(gReceiveMemory && bMemory)
	{
		gReceiveHandle = VMBus::Share(pChannel, gReceiveMemory, RECEIVE_PAGES);
		gSendHandle = gReceiveHandle ? VMBus::Share(pChannel, gSendMemory, SEND_PAGES) : 0;
	}
	if(!gReceiveMemory || !bMemory || !gSendHandle)
	{
		Serial->Log("Network: no memory for the adapter of Hyper-V");
		return;
	}
	gUsed = 0;
	pQueue->pChannel = pChannel;
	gOpenings++; //The other channels are asked for again.
	Arrived(pChannel);
}

//In the interrupt, on the CPU of the channel.
static void Arrived(struct _tag_Vmbus_Channel *pChannel)
{
	if(gAsking || !gReady)
	{
		Scheduler::WakeAll(&gAnswers);
	}
	const uint uNumber = VMBus::Number(pChannel);
	if(gReady && gQueues[uNumber].pChannel)
	{
		Network::Interrupt(uNumber);
	}
}

//f8615163-df3e-46c5-913f-f2d2f965ed0e
static const VMBUSSERVICE gNetworkService = { "Network",
	{ 0x63, 0x51, 0x61, 0xF8, 0x3E, 0xDF, 0xC5, 0x46, 0x91, 0x3F, 0xF2, 0xD2, 0xF9, 0x65, 0xED, 0x0E },
	false, Opened, NULL, Arrived, RING_PAGES, NET_MAX_LANES - 1 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	if(!VMBus::AddService(&gNetworkService))
	{
		return false;
	}
	const uint uStart = GetTickCount();
	while(!gOpenings && GetTickCount() - uStart < ANSWER_TIME)
	{
		const uint uSeen = gAnswers.uGeneration;
		if(!gOpenings)
		{
			(void)Scheduler::Wait(&gAnswers, uSeen, 100, false);
		}
	}
	if(!gOpenings)
	{
		Serial->Log("Network: the adapter of Hyper-V could not be opened");
		return false;
	}
	const char *sWrong = Start(pDevice->uMac);
	if(sWrong)
	{
		Serial->Log("Network: the adapter of Hyper-V did not answer about %s", sWrong);
		return false;
	}
	pDevice->sName = "Hyper-V Network Adapter";
	pDevice->uIrq = NO_IRQ;
	pDevice->bOwnInterrupts = true;
	pDevice->bParallel = true;
	pDevice->uQueues = NetStack::uLanes; //Those without a channel have no frames.
	pDevice->EnableInterrupts = SyntheticEnableInterrupts;
	pDevice->DisableInterrupts = SyntheticDisableInterrupts;
	pDevice->Send = SyntheticSend;
	pDevice->Receive = SyntheticReceive;
	gReady = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

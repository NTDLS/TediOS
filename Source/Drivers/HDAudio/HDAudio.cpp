////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HDAUDIO_CPP_
#define _HDAUDIO_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Intel High Definition Audio: the sound of nearly every PC since about 2005, whoever made it. VirtualBox and QEMU have it too.

    The controller reads frames from memory and sends them on, and it brings commands to the codecs, the chips that make sound of the frames. Everything about
        the controller is in this file, and everything about the codec in Codec.cpp.

    Commands go through two rings in memory: one for the commands (CORB) and one for the answers (RIRB). A stream is a list of buffers, which the controller
        plays again and again. All DACs that are in use get the same stream.

    A PC often has two controllers: one for the sockets, and one in the graphics card for the sound of a monitor, which is digital and not used here. Then
        StartDriver() is called for both.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "HDAudio.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Intel HD Audio", DRIVERKIND_SOUND, {
	{ DRIVERBUS_PCI_CLASS, { 0x04, 0x03 } }
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REG_CAPABILITIES		0x00
#define REG_CONTROL				0x08
#define REG_CODECS				0x0E	//A bit for each codec that is there.
#define REG_INTERRUPTS			0x20
#define REG_COMMANDS			0x40	//The address of the ring for commands.
#define REG_COMMANDS_HIGH		0x44
#define REG_COMMANDS_WRITE		0x48
#define REG_COMMANDS_READ		0x4A
#define REG_COMMANDS_CONTROL	0x4C
#define REG_COMMANDS_SIZE		0x4E
#define REG_ANSWERS				0x50
#define REG_ANSWERS_HIGH		0x54
#define REG_ANSWERS_WRITE		0x58
#define REG_ANSWERS_COUNT		0x5A	//After how many it sets the status.
#define REG_ANSWERS_CONTROL		0x5C
#define REG_ANSWERS_STATUS		0x5D
#define REG_ANSWERS_SIZE		0x5E
#define REG_STREAMS				0x80	//Of the first stream, 0x20 for each. Those for recording come first.
#define STREAM_BYTES			0x20

//From the start of a stream:
#define STREAM_CONTROL			0x00	//3 bytes.
#define STREAM_STATUS			0x03
#define STREAM_POSITION			0x04
#define STREAM_LENGTH			0x08
#define STREAM_LAST				0x0C
#define STREAM_FORMAT			0x12
#define STREAM_LIST				0x18
#define STREAM_LIST_HIGH		0x1C

#define CONTROL_NOT_RESET		0x00000001
#define RING_POINTER_RESET		0x8000
#define RING_RUN				0x02
#define ANSWER_STATUS_ALL		0x05
#define ANSWER_UNASKED			0x10	//The codec sent it by itself.
#define STREAM_RESET			0x01
#define STREAM_RUN				0x02
#define STREAM_STATUS_ALL		0x1C
#define STREAM_TAG_SHIFT		4		//In the last byte of the control register.

//Configuration registers that make the controller read memory together with the caches of the processor. Each manufacturer has its own.
#define CONFIG_TRAFFIC			0x44	//Intel: must be 0, or it crackles.
#define CONFIG_SNOOP_ATI		0x40	//The third byte.
#define CONFIG_SNOOP_NVIDIA		0x4C	//The third byte.
#define EXPRESS_CONTROL			0x08	//In the capability of PCI Express.
#define EXPRESS_NO_SNOOP		0x0800

#define REGISTER_PAGES			4u
#define COMMANDS				256u
#define ANSWER_TIME				50		//Milliseconds.
#define RESET_TIME				100
#define MAX_FAILED				3		//Then nothing is asked anymore.

#define BUFFERS					8u
#define BUFFER_BYTES			4096u
#define RING_BYTES				(BUFFERS * BUFFER_BYTES)

typedef struct _tag_Buffer {
	ui64 uAddress;
	uint uBytes;
	uint uFlags;
} BUFFER;

static uint gCommands[COMMANDS] __attribute__((aligned(1024)));
static volatile ui64 gAnswers[COMMANDS] __attribute__((aligned(2048)));
static BUFFER gList[BUFFERS] __attribute__((aligned(128)));
static short gRing[RING_BYTES / sizeof(short)] __attribute__((aligned(4096)));

static volatile byte *gRegisters;
static uint gStream;			//The offset of its registers.
static uint gFormat;			//Of the stream and the DACs.
static uint gCommandCount;		//Of the rings: some are smaller.
static uint gAnswerCount;
static uint gRead;				//The last answer that was read.
static uint gFailed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte Read8(uint uRegister) { return *(gRegisters + uRegister); }
static ushort Read16(uint uRegister) { return *(volatile ushort *)(gRegisters + uRegister); }
static uint Read32(uint uRegister) { return *(volatile uint *)(gRegisters + uRegister); }
static void Write8(uint uRegister, byte uValue) { *(gRegisters + uRegister) = uValue; }
static void Write16(uint uRegister, ushort uValue) { *(volatile ushort *)(gRegisters + uRegister) = uValue; }
static void Write32(uint uRegister, uint uValue) { *(volatile uint *)(gRegisters + uRegister) = uValue; }

//Waits until some bits of a register are set, or are not.
static bool WaitBits(uint uRegister, byte uBits, bool bSet)
{
	const uint uStart = GetTickCount();
	while(((Read8(uRegister) & uBits) == uBits) != bSet)
	{
		if(GetTickCount() - uStart > RESET_TIME)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint AskCodec(uint uCodec, uint uNode, uint uCommand)
{
	if(gFailed >= MAX_FAILED)
	{
		return 0;
	}
	const uint uWrite = (Read16(REG_COMMANDS_WRITE) + 1) % gCommandCount;
	gCommands[uWrite] = (uCodec << 28) | (uNode << 20) | uCommand;
	__sync_synchronize();
	Write16(REG_COMMANDS_WRITE, (ushort)uWrite);

	const uint uStart = GetTickCount();
	while(GetTickCount() - uStart <= ANSWER_TIME)
	{
		if(Read16(REG_ANSWERS_WRITE) % gAnswerCount == gRead)
		{
			continue;
		}
		gRead = (gRead + 1) % gAnswerCount;
		const ui64 uAnswer = gAnswers[gRead];
		Write8(REG_ANSWERS_STATUS, ANSWER_STATUS_ALL); //Without this, some do not send the next one.
		if(!((uAnswer >> 32) & ANSWER_UNASKED))
		{
			gFailed = 0;
			return (uint)uAnswer;
		}
	}
	Serial->Log("HD Audio: codec %u does not answer 0x%05x for 0x%02x", uCodec, uCommand, uNode);
	gFailed++;
	return 0;
}

//The largest size that a ring can have. The register says so in its upper half.
static uint SetRingSize(uint uRegister)
{
	const byte uSizes = Read8(uRegister) >> 4;
	const uint uSize = (uSizes & 4) ? 2 : (uSizes & 2) ? 1 : 0;
	Write8(uRegister, (byte)((Read8(uRegister) & ~3) | uSize));
	return (uSize == 2) ? 256 : (uSize == 1) ? 16 : 2;
}

static void StartRings(void)
{
	Write8(REG_COMMANDS_CONTROL, 0);
	Write8(REG_ANSWERS_CONTROL, 0);
	(void)WaitBits(REG_COMMANDS_CONTROL, RING_RUN, false);
	(void)WaitBits(REG_ANSWERS_CONTROL, RING_RUN, false);
	gCommandCount = SetRingSize(REG_COMMANDS_SIZE);
	gAnswerCount = SetRingSize(REG_ANSWERS_SIZE);
	Write32(REG_COMMANDS, DeviceAddress(gCommands));
	Write32(REG_COMMANDS_HIGH, 0);
	Write32(REG_ANSWERS, DeviceAddress(gAnswers));
	Write32(REG_ANSWERS_HIGH, 0);

	//The bit has to be set and cleared again. Some never display it as set, so after a while it goes on.
	Write16(REG_COMMANDS_READ, RING_POINTER_RESET);
	(void)WaitBits(REG_COMMANDS_READ + 1, RING_POINTER_RESET >> 8, true);
	Write16(REG_COMMANDS_READ, 0);
	(void)WaitBits(REG_COMMANDS_READ + 1, RING_POINTER_RESET >> 8, false);
	Write16(REG_COMMANDS_WRITE, 0);
	Write16(REG_ANSWERS_WRITE, RING_POINTER_RESET);
	Write16(REG_ANSWERS_COUNT, 1);
	gRead = 0;
	gFailed = 0;
	Write8(REG_ANSWERS_CONTROL, RING_RUN);
	Write8(REG_COMMANDS_CONTROL, RING_RUN);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ResetStream(void)
{
	Write8(gStream + STREAM_CONTROL, 0);
	(void)WaitBits(gStream + STREAM_CONTROL, STREAM_RUN, false);
	Write8(gStream + STREAM_CONTROL, STREAM_RESET);
	const bool bReset = WaitBits(gStream + STREAM_CONTROL, STREAM_RESET, true);
	Write8(gStream + STREAM_CONTROL, 0);
	return WaitBits(gStream + STREAM_CONTROL, STREAM_RESET, false) && bReset;
}

static bool Start(void)
{
	if(!ResetStream())
	{
		return false;
	}
	Write8(gStream + STREAM_STATUS, STREAM_STATUS_ALL);
	Write32(gStream + STREAM_LIST, DeviceAddress(gList));
	Write32(gStream + STREAM_LIST_HIGH, 0);
	Write32(gStream + STREAM_LENGTH, RING_BYTES);
	Write16(gStream + STREAM_LAST, BUFFERS - 1);
	Write16(gStream + STREAM_FORMAT, (ushort)gFormat);
	Write8(gStream + STREAM_CONTROL + 2, STREAM_TAG << STREAM_TAG_SHIFT);
	CheckHeadphones();
	Write8(gStream + STREAM_CONTROL, STREAM_RUN);
	return true;
}

static void Stop(void)
{
	(void)ResetStream();
}

static uint GetPosition(void)
{
	return Read32(gStream + STREAM_POSITION) / SOUND_FRAME_BYTES;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Changes one byte of the configuration.
static void SetConfig(const PCIDEVICE *pPci, byte uOffset, uint uShift, byte uClear, byte uSet)
{
	const uint uValue = PCI::Read(pPci, uOffset);
	PCI::Write(pPci, uOffset, (uValue & ~((uint)uClear << uShift)) | ((uint)uSet << uShift));
}

//What the controller reads must be what the processor wrote, also if that is only in a cache yet.
static void UseCaches(const PCIDEVICE *pPci)
{
	const byte uExpress = PCI::Capability(pPci, PCI_CAP_EXPRESS);
	if(uExpress)
	{
		//Only the lower half: the upper one has bits that are cleared by writing them.
		const uint uValue = PCI::Read(pPci, uExpress + EXPRESS_CONTROL);
		PCI::Write(pPci, uExpress + EXPRESS_CONTROL, uValue & 0xFFFF & ~EXPRESS_NO_SNOOP);
	}
	switch(pPci->uVendor)
	{
		case 0x8086:	SetConfig(pPci, CONFIG_TRAFFIC, 0, 0x07, 0); break;
		case 0x1002:
		case 0x1022:	SetConfig(pPci, CONFIG_SNOOP_ATI, 16, 0x07, 0x02); break;
		case 0x10DE:	SetConfig(pPci, CONFIG_SNOOP_NVIDIA, 16, 0x0F, 0x0F); break;
		default:		break;
	}
}

static bool ResetController(void)
{
	Write32(REG_CONTROL, 0);
	if(!WaitBits(REG_CONTROL, CONTROL_NOT_RESET, false))
	{
		return false;
	}
	Delay(1);
	Write32(REG_CONTROL, CONTROL_NOT_RESET);
	if(!WaitBits(REG_CONTROL, CONTROL_NOT_RESET, true))
	{
		return false;
	}
	Delay(2); //The codecs say that they are there within 25 frames, about half a millisecond.
	return true;
}

//Finds a codec with sockets or speakers, and sets it up. False if there is none.
static bool FindCodec(char *sName, uint uNameSize, uint *pRate)
{
	const uint uCodecs = Read16(REG_CODECS);
	for(uint uCodec = 0; uCodec < 15; uCodec++)
	{
		if((uCodecs & (1u << uCodec)) && SetUpCodec(uCodec, sName, uNameSize, &gFormat, pRate))
		{
			return true;
		}
	}
	Serial->Log("HD Audio: no analog output, codecs 0x%04x", uCodecs);
	return false;
}

bool StartDriver(DRIVERSTART *pStart)
{
	const PCIDEVICE *pPci = pStart->pPci;
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	for(uint uPage = 0; uPage < REGISTER_PAGES; uPage++)
	{
		if(!uAddress || !Paging_MapRegisters(uAddress + uPage * MEMORY_PAGE_SIZE))
		{
			return false;
		}
	}
	gRegisters = (volatile byte *)RegistersToPointer(uAddress);
	PCI::PowerOn(pPci);
	PCI::Enable(pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	UseCaches(pPci);
	if(!ResetController())
	{
		Serial->Log("HD Audio: the controller %04x:%04x does not start", pPci->uVendor, pPci->uDeviceId);
		return false;
	}
	Write32(REG_INTERRUPTS, 0);
	StartRings();

	const ushort uCapabilities = Read16(REG_CAPABILITIES);
	const uint uInputs = (uCapabilities >> 8) & 15;
	const uint uOutputs = uCapabilities >> 12;
	gStream = REG_STREAMS + uInputs * STREAM_BYTES;
	for(uint uBuffer = 0; uBuffer < BUFFERS; uBuffer++)
	{
		gList[uBuffer].uAddress = DeviceAddress((byte *)gRing + uBuffer * BUFFER_BYTES);
		gList[uBuffer].uBytes = BUFFER_BYTES;
		gList[uBuffer].uFlags = 0; //Without an interrupt.
	}

	SOUNDDEVICE *pSound = pStart->pSound;
	if(!uOutputs || !FindCodec(pSound->sName, sizeof(pSound->sName), &pSound->uRate))
	{
		Write8(REG_COMMANDS_CONTROL, 0);
		Write8(REG_ANSWERS_CONTROL, 0);
		Write32(REG_CONTROL, 0); //It must not write to our memory anymore.
		(void)WaitBits(REG_CONTROL, CONTROL_NOT_RESET, false);
		return false;
	}
	pSound->pRing = gRing;
	pSound->uFrames = RING_BYTES / SOUND_FRAME_BYTES;
	pSound->Start = Start;
	pSound->Stop = Stop;
	pSound->GetPosition = GetPosition;
	pSound->Watch = CheckHeadphones;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

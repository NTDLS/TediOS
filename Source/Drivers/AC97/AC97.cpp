////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _AC97_CPP_
#define _AC97_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    AC'97, the sound on mainboards from about 1999 to 2005, before HD Audio. VirtualBox and QEMU have it too, as the Intel 82801AA.

    There are two parts. The controller, in the chipset, reads frames from memory and sends them on. The codec, a chip next to it, makes sound of them and has
        the volumes. Its registers are the same for all manufacturers, and are reached through the controller.

    The controller works through a list of 32 buffers, and stops after the one that was set as the last. The buffers together are the ring of SOUNDDEVICE, and
        the last one always is the one before the current one, so it never gets there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Apps/Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "AC'97 sound", DRIVERKIND_SOUND, {
	{ DRIVERBUS_PCI, { 0x8086, 0x2415 } },	//Intel 82801AA, also of VirtualBox and QEMU.
	{ DRIVERBUS_PCI, { 0x8086, 0x2425 } },	//82801AB
	{ DRIVERBUS_PCI, { 0x8086, 0x2445 } },	//82801BA
	{ DRIVERBUS_PCI, { 0x8086, 0x2485 } },	//82801CA
	{ DRIVERBUS_PCI, { 0x8086, 0x24C5 } },	//82801DB
	{ DRIVERBUS_PCI, { 0x8086, 0x24D5 } },	//82801EB
	{ DRIVERBUS_PCI, { 0x8086, 0x25A6 } },	//6300ESB
	{ DRIVERBUS_PCI, { 0x8086, 0x266E } },	//82801FB
	{ DRIVERBUS_PCI, { 0x8086, 0x27DE } },	//82801GB
	{ DRIVERBUS_PCI, { 0x8086, 0x2698 } },	//631xESB
	{ DRIVERBUS_PCI, { 0x8086, 0x7195 } },	//440MX
	{ DRIVERBUS_PCI, { 0x10DE, 0x01B1 } },	//NVIDIA nForce
	{ DRIVERBUS_PCI, { 0x10DE, 0x006B } },	//nForce 2
	{ DRIVERBUS_PCI, { 0x10DE, 0x008A } },
	{ DRIVERBUS_PCI, { 0x10DE, 0x00DA } },	//nForce 3
	{ DRIVERBUS_PCI, { 0x10DE, 0x00EA } },
	{ DRIVERBUS_PCI, { 0x10DE, 0x0059 } },	//nForce 4
	{ DRIVERBUS_PCI, { 0x10DE, 0x003A } },
	{ DRIVERBUS_PCI, { 0x10DE, 0x026B } },	//MCP51
	{ DRIVERBUS_PCI, { 0x1022, 0x746D } },	//AMD 8111
	{ DRIVERBUS_PCI, { 0x1022, 0x7445 } }	//AMD 768
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers of the codec, in the first range of ports:
#define CODEC_RESET				0x00
#define CODEC_MASTER			0x02	//Volumes: the bits are how much quieter it gets, and bit 15 is silence.
#define CODEC_HEADPHONES		0x04
#define CODEC_PCM				0x18
#define CODEC_POWER				0x26
#define CODEC_EXTENDED			0x28	//What it can do.
#define CODEC_EXTENDED_SET		0x2A
#define CODEC_RATE				0x2C
#define CODEC_VENDOR			0x7C	//And 0x7E.

#define PCM_FULL				0x0808	//Not louder and not quieter.
#define POWER_DAC_READY			0x0002
#define EXTENDED_ANY_RATE		0x0001
#define FIXED_RATE				48000	//Of a codec that has only one.

//Registers of the controller, in the second range:
#define OUT_LIST				0x10	//The address of the list.
#define OUT_CURRENT				0x14	//Which buffer it is at.
#define OUT_LAST				0x15
#define OUT_STATUS				0x16
#define OUT_LEFT				0x18	//How many samples of the buffer are left.
#define OUT_CONTROL				0x1B
#define CONTROL					0x2C
#define STATUS					0x30

#define OUT_RUN					0x01
#define OUT_RESET				0x02
#define OUT_STATUS_CLEAR		0x1C
#define CONTROL_NOT_RESET		0x00000002
#define STATUS_CODEC_READY		0x00000100

//The newer ones of Intel only have ports after this:
#define CONFIG_PORTS			0x40
#define CONFIG_PORTS_ON			0x00000100

#define BUFFERS					32u
#define BUFFER_FRAMES			256u
#define RING_FRAMES				(BUFFERS * BUFFER_FRAMES)
#define READY_TIME				1000
#define RESET_TIME				100

typedef struct _tag_Buffer {
	uint uAddress;
	ushort uSamples;			//Of both channels.
	ushort uFlags;
} __attribute__((packed)) BUFFER;

static BUFFER gList[BUFFERS] __attribute__((aligned(16)));
static short gRing[RING_FRAMES * SOUND_CHANNELS] __attribute__((aligned(16)));
static uint gCodec;
static uint gBus;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SetVolumes(void)
{
	outportw(gCodec + CODEC_MASTER, 0);
	outportw(gCodec + CODEC_HEADPHONES, 0);
	outportw(gCodec + CODEC_PCM, PCM_FULL);
}

static bool ResetOutput(void)
{
	outportb(gBus + OUT_CONTROL, 0);
	outportb(gBus + OUT_CONTROL, OUT_RESET);
	const uint uStart = GetTickCount();
	while(inportb(gBus + OUT_CONTROL) & OUT_RESET)
	{
		if(GetTickCount() - uStart > RESET_TIME)
		{
			return false;
		}
	}
	return true;
}

static bool Start(void)
{
	if(!ResetOutput())
	{
		return false;
	}
	outportl(gBus + OUT_LIST, DeviceAddress(gList));
	outportb(gBus + OUT_LAST, BUFFERS - 1);
	outportw(gBus + OUT_STATUS, OUT_STATUS_CLEAR);
	outportb(gBus + OUT_CONTROL, OUT_RUN);
	return true;
}

static void Stop(void)
{
	(void)ResetOutput();
}

static uint GetPosition(void)
{
	uint uBuffer = 0;
	uint uLeft = 0;
	//Both must be from the same moment, and between two buffers nothing is left.
	for(uint uTry = 0; uTry < 10; uTry++)
	{
		uBuffer = inportb(gBus + OUT_CURRENT);
		uLeft = inportw(gBus + OUT_LEFT);
		if(uLeft && uBuffer == inportb(gBus + OUT_CURRENT))
		{
			break;
		}
	}
	uBuffer %= BUFFERS;
	outportb(gBus + OUT_LAST, (uBuffer + BUFFERS - 1) % BUFFERS);
	uLeft /= SOUND_CHANNELS;
	return uBuffer * BUFFER_FRAMES + ((uLeft < BUFFER_FRAMES) ? BUFFER_FRAMES - uLeft : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Ends the reset of the codec, and waits until it answers.
static bool StartCodec(void)
{
	outportl(gBus + CONTROL, 0);
	Delay(1);
	outportl(gBus + CONTROL, CONTROL_NOT_RESET);
	const uint uStart = GetTickCount();
	while(!(inportl(gBus + STATUS) & STATUS_CODEC_READY))
	{
		if(GetTickCount() - uStart > READY_TIME)
		{
			return false;
		}
		Sleep(1);
	}
	outportw(gCodec + CODEC_RESET, 0); //All registers get their first values.
	outportw(gCodec + CODEC_POWER, 0);
	while(!(inportw(gCodec + CODEC_POWER) & POWER_DAC_READY))
	{
		if(GetTickCount() - uStart > READY_TIME)
		{
			return false;
		}
		Sleep(1);
	}
	return true;
}

//Returns the rate that the codec has now: that of the mixer if it can.
static uint SetRate(void)
{
	const ushort uCan = inportw(gCodec + CODEC_EXTENDED);
	if(uCan == 0xFFFF || !(uCan & EXTENDED_ANY_RATE))
	{
		return FIXED_RATE;
	}
	outportw(gCodec + CODEC_EXTENDED_SET, inportw(gCodec + CODEC_EXTENDED_SET) | EXTENDED_ANY_RATE);
	outportw(gCodec + CODEC_RATE, SOUND_RATE);
	const uint uRate = inportw(gCodec + CODEC_RATE);
	if(uRate == SOUND_RATE)
	{
		return uRate;
	}
	outportw(gCodec + CODEC_RATE, FIXED_RATE);
	return FIXED_RATE;
}

bool StartDriver(DRIVERSTART *pStart)
{
	const PCIDEVICE *pPci = pStart->pPci;
	if(pPci->uVendor == 0x8086)
	{
		PCI::Write(pPci, CONFIG_PORTS, PCI::Read(pPci, CONFIG_PORTS) | CONFIG_PORTS_ON); //The older ones have nothing there.
	}
	gCodec = (pPci->uBars[0] & 1) ? pPci->uBars[0] & 0xFFFC : 0;
	gBus = (pPci->uBars[1] & 1) ? pPci->uBars[1] & 0xFFFC : 0;
	if(!gCodec || !gBus)
	{
		Serial->Log("AC'97: it has no I/O ports");
		return false;
	}
	PCI::Enable(pPci, PCI_COMMAND_IO | PCI_COMMAND_BUSMASTER);
	if(!StartCodec())
	{
		Serial->Log("AC'97: the codec does not answer");
		return false;
	}
	for(uint uBuffer = 0; uBuffer < BUFFERS; uBuffer++)
	{
		gList[uBuffer].uAddress = DeviceAddress(gRing + uBuffer * BUFFER_FRAMES * SOUND_CHANNELS);
		gList[uBuffer].uSamples = BUFFER_FRAMES * SOUND_CHANNELS;
		gList[uBuffer].uFlags = 0; //Without an interrupt.
	}
	SetVolumes();

	SOUNDDEVICE *pSound = pStart->pSound;
	snprintf(pSound->sName, sizeof(pSound->sName), "AC'97 (codec %04X%04X)", (uint)inportw(gCodec + CODEC_VENDOR), (uint)inportw(gCodec + CODEC_VENDOR + 2));
	pSound->uRate = SetRate();
	pSound->pRing = gRing;
	pSound->uFrames = RING_FRAMES;
	pSound->Start = Start;
	pSound->Stop = Stop;
	pSound->GetPosition = GetPosition;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

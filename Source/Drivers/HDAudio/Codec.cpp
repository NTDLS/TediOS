////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HDAUDIO_CODEC_CPP_
#define _HDAUDIO_CODEC_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The codec of HD Audio. See HDAudio.cpp.

    A codec is a net of nodes, the "widgets": DACs, mixers, selectors and pins. A pin is a socket or a speaker. Each codec has another net, but it can be asked
        what there is, and what each widget gets its sound from. So there is no table of codecs here: from each pin that something can be heard on, it looks for
        the shortest way back to a DAC, and opens that way.

    The BIOS writes into each pin what is connected to it on this mainboard.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "HDAudio.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Commands. The last 8 or 16 bits are a value.
#define GET_PARAMETER			0xF0000
#define GET_CONNECTIONS			0xF0200		//The value is the first one that is wanted.
#define GET_PIN_SENSE			0xF0900
#define GET_PIN_CONFIG			0xF1C00
#define SET_CONNECTION			0x70100
#define SET_POWER				0x70500		//0 is on.
#define SET_STREAM				0x70600
#define SET_PIN_CONTROL			0x70700
#define SET_PIN_SENSE			0x70900		//Measures again.
#define SET_AMPLIFIER_ON		0x70C00		//"EAPD", the chip that drives the speakers.
#define SET_FORMAT				0x20000
#define SET_GAIN				0x30000

#define PARAMETER_ID			0x00
#define PARAMETER_NODES			0x04
#define PARAMETER_FUNCTION		0x05
#define PARAMETER_WIDGET		0x09
#define PARAMETER_FORMATS		0x0A
#define PARAMETER_PIN			0x0C
#define PARAMETER_GAIN_IN		0x0D
#define PARAMETER_CONNECTIONS	0x0E
#define PARAMETER_GAIN_OUT		0x12

#define FUNCTION_AUDIO			0x01

//PARAMETER_WIDGET:
#define WIDGET_TYPE(uFlags)		(((uFlags) >> 20) & 15)
#define TYPE_DAC				0
#define TYPE_MIXER				2
#define TYPE_SELECTOR			3
#define TYPE_PIN				4
#define WIDGET_GAIN_IN			0x0002
#define WIDGET_GAIN_OUT			0x0004
#define WIDGET_OWN_GAIN			0x0008		//Not the same as the whole function.
#define WIDGET_OWN_FORMAT		0x0010
#define WIDGET_CONNECTIONS		0x0100
#define WIDGET_DIGITAL			0x0200
#define WIDGET_POWER			0x0400

//PARAMETER_FORMATS:
#define FORMAT_CAN_44100		0x00020
#define FORMAT_CAN_16_BITS		0x20000

//For SET_FORMAT and the stream, two channels with 16 bits:
#define FORMAT_44100			0x4011
#define FORMAT_48000			0x0011

//SET_GAIN, and what PARAMETER_GAIN_* returns:
#define GAIN_FOR_OUT			0x8000
#define GAIN_FOR_IN				0x4000
#define GAIN_BOTH_CHANNELS		0x3000
#define GAIN_INPUT_SHIFT		8
#define GAIN_MUTE				0x0080
#define GAIN_NORMAL(uGain)		((uGain) & 0x7F)	//The step that does not change the volume.

//PARAMETER_PIN:
#define PIN_SENSE_ON_REQUEST	0x00002
#define PIN_CAN_SENSE			0x00004
#define PIN_CAN_HEADPHONES		0x00008
#define PIN_CAN_OUTPUT			0x00010
#define PIN_HAS_AMPLIFIER		0x10000

#define PIN_OUTPUT				0x40
#define PIN_HEADPHONES			0x80
#define AMPLIFIER_ON			0x02
#define SENSE_PLUGGED			0x80000000u

//What the BIOS wrote:
#define CONFIG_NOTHING(uConfig)	(((uConfig) >> 30) == 1)
#define CONFIG_DEVICE(uConfig)	(((uConfig) >> 20) & 15)
#define DEVICE_LINE_OUT			0
#define DEVICE_SPEAKER			1
#define DEVICE_HEADPHONES		2
#define CONFIG_NO_SENSE			0x0100

#define CONNECTION_LONG			0x80		//In PARAMETER_CONNECTIONS: the numbers have 16 bits.
#define CONNECTIONS(uCount)		((uCount) & 0x7F)

#define MAX_NODES				256u
#define MAX_CONNECTIONS			32u
#define MAX_DEPTH				8u
#define MAX_PINS				16u

typedef struct _tag_Widget {
	uint uFlags;				//0 if there is none.
	uint uGainIn;
	uint uGainOut;
	uint uUsed;					//A bit for each connection that sound comes through.
	uint uFailedDepth;			//While looking for a way: there is none that is this short.
	uint uConnections;
	byte uNodes[MAX_CONNECTIONS];
	bool bUsed;
} WIDGET;

typedef struct _tag_Pin {
	uint uNode;
	uint uDevice;				//DEVICE_*
	uint uControl;				//SET_PIN_CONTROL while it plays.
	bool bSense;				//It knows whether something is plugged in.
	bool bRequest;				//But only when it is asked to look.
} PIN;

static WIDGET gWidgets[MAX_NODES];
static PIN gPins[MAX_PINS];
static uint gPinCount;
static uint gCodec;
static uint gFunction;			//The node for everything about sound.
static uint gFirstNode;
static uint gEndNode;
static bool gSpeakersOff;

static uint Ask(uint uNode, uint uCommand)
{
	return AskCodec(gCodec, uNode, uCommand);
}

static uint Parameter(uint uNode, uint uParameter)
{
	return Ask(uNode, GET_PARAMETER | uParameter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What a widget can get its sound from. A number with its highest bit set means all from the one before it to this one.
static void ReadConnections(uint uNode, WIDGET *pWidget)
{
	const uint uLength = Parameter(uNode, PARAMETER_CONNECTIONS);
	const uint uBits = (uLength & CONNECTION_LONG) ? 16 : 8;
	const uint uRange = 1u << (uBits - 1);
	uint uAnswer = 0;
	uint uPrevious = 0;
	for(uint uEntry = 0; uEntry < CONNECTIONS(uLength); uEntry++)
	{
		const uint uPlace = uEntry % (32 / uBits);
		if(uPlace == 0)
		{
			uAnswer = Ask(uNode, GET_CONNECTIONS | uEntry);
		}
		const uint uValue = (uAnswer >> (uPlace * uBits)) & ((uRange << 1) - 1);
		const uint uTo = uValue & ~uRange;
		uint uFrom = ((uValue & uRange) && uPrevious) ? uPrevious + 1 : uTo;
		for(; uFrom <= uTo && uTo < MAX_NODES && pWidget->uConnections < MAX_CONNECTIONS; uFrom++)
		{
			pWidget->uNodes[pWidget->uConnections++] = (byte)uFrom;
		}
		uPrevious = uTo;
	}
}

static void ReadWidgets(void)
{
	const uint uGainIn = Parameter(gFunction, PARAMETER_GAIN_IN);
	const uint uGainOut = Parameter(gFunction, PARAMETER_GAIN_OUT);
	const uint uNodes = Parameter(gFunction, PARAMETER_NODES);
	gFirstNode = (uNodes >> 16) & 0xFF;
	gEndNode = gFirstNode + (uNodes & 0xFF);
	gEndNode = (gEndNode < MAX_NODES) ? gEndNode : MAX_NODES;
	memset(gWidgets, 0, sizeof(gWidgets));
	for(uint uNode = gFirstNode; uNode < gEndNode; uNode++)
	{
		WIDGET *pWidget = &gWidgets[uNode];
		pWidget->uFlags = Parameter(uNode, PARAMETER_WIDGET);
		if(pWidget->uFlags & WIDGET_GAIN_IN)
		{
			pWidget->uGainIn = (pWidget->uFlags & WIDGET_OWN_GAIN) ? Parameter(uNode, PARAMETER_GAIN_IN) : uGainIn;
		}
		if(pWidget->uFlags & WIDGET_GAIN_OUT)
		{
			pWidget->uGainOut = (pWidget->uFlags & WIDGET_OWN_GAIN) ? Parameter(uNode, PARAMETER_GAIN_OUT) : uGainOut;
		}
		if(pWidget->uFlags & WIDGET_CONNECTIONS)
		{
			ReadConnections(uNode, pWidget);
		}
		if(pWidget->uFlags & WIDGET_POWER)
		{
			(void)Ask(uNode, SET_POWER);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Looks for a way to a DAC with at most uDepth more widgets, and marks it. Everything but a mixer has one source at a time, so what another pin uses stays.
static bool FindWay(uint uNode, uint uDepth)
{
	WIDGET *pWidget = &gWidgets[uNode];
	const uint uType = WIDGET_TYPE(pWidget->uFlags);
	if(uNode < gFirstNode || uNode >= gEndNode || (pWidget->uFlags & WIDGET_DIGITAL))
	{
		return false;
	}
	if(uType == TYPE_DAC)
	{
		pWidget->bUsed = true;
		return true;
	}
	if(uDepth <= pWidget->uFailedDepth || (uType != TYPE_MIXER && uType != TYPE_SELECTOR && uType != TYPE_PIN))
	{
		return false;
	}
	pWidget->uFailedDepth = uDepth; //Also for a net that goes in a circle.
	for(uint uInput = 0; uInput < pWidget->uConnections; uInput++)
	{
		const uint uBit = 1u << uInput;
		if(uType != TYPE_MIXER && pWidget->uUsed && !(pWidget->uUsed & uBit))
		{
			continue;
		}
		if(WIDGET_TYPE(gWidgets[pWidget->uNodes[uInput]].uFlags) != TYPE_PIN && FindWay(pWidget->uNodes[uInput], uDepth - 1))
		{
			pWidget->uUsed |= uBit;
			pWidget->bUsed = true;
			return true;
		}
	}
	return false;
}

//The shortest one, because longer ones can go through the mixer for recording.
static bool ConnectPin(uint uNode)
{
	for(uint uDepth = 1; uDepth <= MAX_DEPTH; uDepth++)
	{
		for(uint uOther = gFirstNode; uOther < gEndNode; uOther++)
		{
			gWidgets[uOther].uFailedDepth = 0;
		}
		if(FindWay(uNode, uDepth))
		{
			return true;
		}
	}
	return false;
}

//Adds the pins that something can be heard on. With bAll also those that the BIOS did not describe, or as something else.
static void FindPins(bool bAll)
{
	for(uint uNode = gFirstNode; uNode < gEndNode && gPinCount < MAX_PINS; uNode++)
	{
		const uint uFlags = gWidgets[uNode].uFlags;
		if(WIDGET_TYPE(uFlags) != TYPE_PIN || (uFlags & WIDGET_DIGITAL))
		{
			continue;
		}
		const uint uCan = Parameter(uNode, PARAMETER_PIN);
		const uint uConfig = Ask(uNode, GET_PIN_CONFIG);
		const uint uDevice = CONFIG_DEVICE(uConfig);
		if(!(uCan & PIN_CAN_OUTPUT) || (!bAll && (CONFIG_NOTHING(uConfig) || uDevice > DEVICE_HEADPHONES)) || !ConnectPin(uNode))
		{
			continue;
		}
		PIN *pPin = &gPins[gPinCount++];
		pPin->uNode = uNode;
		pPin->uDevice = bAll ? DEVICE_LINE_OUT : uDevice;
		pPin->uControl = PIN_OUTPUT | ((pPin->uDevice == DEVICE_HEADPHONES && (uCan & PIN_CAN_HEADPHONES)) ? PIN_HEADPHONES : 0);
		pPin->bSense = (uCan & PIN_CAN_SENSE) && !(uConfig & CONFIG_NO_SENSE);
		pPin->bRequest = (uCan & PIN_SENSE_ON_REQUEST) != 0;
		if(uCan & PIN_HAS_AMPLIFIER)
		{
			(void)Ask(uNode, SET_AMPLIFIER_ON | AMPLIFIER_ON);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Opens the way through a widget, and closes its other inputs.
static void OpenWidget(uint uNode, const WIDGET *pWidget)
{
	const uint uType = WIDGET_TYPE(pWidget->uFlags);
	if(uType != TYPE_MIXER && uType != TYPE_DAC && pWidget->uConnections > 1)
	{
		uint uInput = 0;
		while(!(pWidget->uUsed & (1u << uInput)))
		{
			uInput++;
		}
		(void)Ask(uNode, SET_CONNECTION | uInput);
	}
	if(pWidget->uFlags & WIDGET_GAIN_OUT)
	{
		(void)Ask(uNode, SET_GAIN | GAIN_FOR_OUT | GAIN_BOTH_CHANNELS | GAIN_NORMAL(pWidget->uGainOut));
	}
	//The input of a pin is for recording, and has nothing to do with this.
	for(uint uInput = 0; (pWidget->uFlags & WIDGET_GAIN_IN) && uType != TYPE_PIN && uInput < pWidget->uConnections && uInput < 16; uInput++)
	{
		const uint uGain = (pWidget->uUsed & (1u << uInput)) ? GAIN_NORMAL(pWidget->uGainIn) : GAIN_MUTE;
		(void)Ask(uNode, SET_GAIN | GAIN_FOR_IN | GAIN_BOTH_CHANNELS | (uInput << GAIN_INPUT_SHIFT) | uGain);
	}
}

//Can all DACs that are used play the rate of the mixer? 48000 is always possible.
static bool CanMixerRate(void)
{
	const uint uAll = Parameter(gFunction, PARAMETER_FORMATS);
	for(uint uNode = gFirstNode; uNode < gEndNode; uNode++)
	{
		const WIDGET *pWidget = &gWidgets[uNode];
		if(pWidget->bUsed && WIDGET_TYPE(pWidget->uFlags) == TYPE_DAC)
		{
			const uint uOwn = (pWidget->uFlags & WIDGET_OWN_FORMAT) ? Parameter(uNode, PARAMETER_FORMATS) : 0;
			const uint uCan = uOwn ? uOwn : uAll;
			if((uCan & (FORMAT_CAN_44100 | FORMAT_CAN_16_BITS)) != (FORMAT_CAN_44100 | FORMAT_CAN_16_BITS))
			{
				return false;
			}
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CheckHeadphones(void)
{
	bool bPlugged = false;
	for(uint uPin = 0; uPin < gPinCount && !bPlugged; uPin++)
	{
		const PIN *pPin = &gPins[uPin];
		if(pPin->uDevice != DEVICE_HEADPHONES || !pPin->bSense)
		{
			continue;
		}
		if(pPin->bRequest)
		{
			(void)Ask(pPin->uNode, SET_PIN_SENSE);
		}
		bPlugged = (Ask(pPin->uNode, GET_PIN_SENSE) & SENSE_PLUGGED) != 0;
	}
	if(bPlugged == gSpeakersOff)
	{
		return;
	}
	gSpeakersOff = bPlugged;
	for(uint uPin = 0; uPin < gPinCount; uPin++)
	{
		if(gPins[uPin].uDevice == DEVICE_SPEAKER)
		{
			(void)Ask(gPins[uPin].uNode, SET_PIN_CONTROL | (bPlugged ? 0 : gPins[uPin].uControl));
		}
	}
}

//Realtek numbers its codecs so that the hexadecimal digits are the name that everybody knows.
static void NameCodec(uint uId, char *sName, uint uNameSize)
{
	static const struct { ushort uVendor; const char *sName; } Vendors[] = {
		{ 0x1002, "ATI" }, { 0x1013, "Cirrus Logic" }, { 0x1106, "VIA" }, { 0x111D, "IDT" }, { 0x11D4, "Analog Devices" }, { 0x14F1, "Conexant" },
		{ 0x1AF4, "QEMU" }, { 0x8384, "SigmaTel" }
	};
	const uint uVendor = uId >> 16;
	if(uVendor == 0x10EC)
	{
		snprintf(sName, uNameSize, "HD Audio (Realtek ALC%x)", uId & 0xFFFF);
		return;
	}
	for(uint uEntry = 0; uEntry < sizeof(Vendors) / sizeof(Vendors[0]); uEntry++)
	{
		if(Vendors[uEntry].uVendor == uVendor)
		{
			snprintf(sName, uNameSize, "HD Audio (%s %04X)", Vendors[uEntry].sName, uId & 0xFFFF);
			return;
		}
	}
	snprintf(sName, uNameSize, "HD Audio (codec %08X)", uId);
}

//Finds the function for sound. A codec can also have one for a modem.
static bool FindFunction(void)
{
	const uint uNodes = Parameter(0, PARAMETER_NODES);
	const uint uFirst = (uNodes >> 16) & 0xFF;
	for(uint uNode = uFirst; uNode < uFirst + (uNodes & 0xFF) && uNode < MAX_NODES; uNode++)
	{
		if((Parameter(uNode, PARAMETER_FUNCTION) & 0x7F) == FUNCTION_AUDIO)
		{
			gFunction = uNode;
			return true;
		}
	}
	return false;
}

bool SetUpCodec(uint uCodec, char *sName, uint uNameSize, uint *pFormat, uint *pRate)
{
	gCodec = uCodec;
	gPinCount = 0;
	gSpeakersOff = false;
	const uint uId = Parameter(0, PARAMETER_ID);
	if(!FindFunction())
	{
		return false;
	}
	(void)Ask(gFunction, SET_POWER);
	Sleep(10);
	ReadWidgets();
	FindPins(false);
	if(!gPinCount)
	{
		FindPins(true);
	}
	if(!gPinCount)
	{
		return false;
	}

	const bool bMixerRate = CanMixerRate();
	*pRate = bMixerRate ? SOUND_RATE : 48000;
	*pFormat = bMixerRate ? FORMAT_44100 : FORMAT_48000;
	for(uint uNode = gFirstNode; uNode < gEndNode; uNode++)
	{
		if(!gWidgets[uNode].bUsed)
		{
			continue;
		}
		OpenWidget(uNode, &gWidgets[uNode]);
		if(WIDGET_TYPE(gWidgets[uNode].uFlags) == TYPE_DAC)
		{
			(void)Ask(uNode, SET_STREAM | (STREAM_TAG << 4));
			(void)Ask(uNode, SET_FORMAT | *pFormat);
		}
	}
	for(uint uPin = 0; uPin < gPinCount; uPin++)
	{
		(void)Ask(gPins[uPin].uNode, SET_PIN_CONTROL | gPins[uPin].uControl);
		Serial->Log("HD Audio: codec %u, pin 0x%02x is %s", uCodec, gPins[uPin].uNode, (gPins[uPin].uDevice == DEVICE_SPEAKER) ? "a speaker"
			: (gPins[uPin].uDevice == DEVICE_HEADPHONES) ? "for headphones" : "a line output");
	}
	NameCodec(uId, sName, uNameSize);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

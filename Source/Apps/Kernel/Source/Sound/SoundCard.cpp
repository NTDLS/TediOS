////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUNDCARD_CPP_
#define _SOUNDCARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See SoundCard.h.

    How far ahead of the card the thread writes decides how late a sound is heard. It has to be long enough for the thread to come too late sometimes, in a
        virtual machine for example. If that was too long, the card plays silence: what it has played is cleared behind it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/sprintf.H"

#include "Mixer.h"
#include "SoundCard.h"
#include "SoundDevice.h"

#include "../Core/DriverLoader.h"
#include "../Core/Scheduler.h"
#include "../Drivers/PCI.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Milliseconds:
#define PERIOD_TIME			10			//How often the thread writes.
#define AHEAD_TIME			50
#define IDLE_TIME			2000		//The card goes on that long after the last stream: stopping and starting can click.
#define WATCH_TIME			1000
#define RETRY_TIME			2000

#define STUCK_LOOKS			50			//A card has stopped when it is at the same place so many times.
#define MAX_FAILED			3			//And it does not work when it never moved after so many starts.

#define CONVERT_FRAMES		256
#define KEEP_FRAMES			512u		//Right behind the position, they are not cleared yet: the card can have read less than it says.
#define JITTER_FRAMES		64u			//A position can also be a little before the last one.

static SOUNDDEVICE gDevice;
static bool gbPresent;
static WAITQUEUE gQueue;

//The rest is only used by the thread. Frames are counted from the start of the card, and their place in the ring is the rest of a division by its size.
static ui64 guPlayed;
static ui64 guWritten;
static ui64 guCleared;
static short gFrames[CONVERT_FRAMES * SOUND_CHANNELS];	//From the mixer.
static uint guFrame;					//The next one of them.
static short gBefore[SOUND_CHANNELS];	//Two frames that follow each other. What the card gets is between them, if its rate is another one.
static short gAfter[SOUND_CHANNELS];
static uint guBetween;					//How far, from 0 to the rate of the card.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next frame of the mixer.
static const short *NextFrame(void)
{
	if(guFrame == CONVERT_FRAMES)
	{
		Mixer::Play(gFrames, CONVERT_FRAMES);
		guFrame = 0;
	}
	return gFrames + SOUND_CHANNELS * guFrame++;
}

//Writes frames to one place of the ring.
static void Convert(short *pOut, uint uFrames)
{
	if(gDevice.uRate == SOUND_RATE)
	{
		Mixer::Play(pOut, uFrames);
		return;
	}
	for(uint uFrame = 0; uFrame < uFrames; uFrame++)
	{
		while(guBetween >= gDevice.uRate)
		{
			guBetween -= gDevice.uRate;
			memcpy(gBefore, gAfter, sizeof(gBefore));
			memcpy(gAfter, NextFrame(), sizeof(gAfter));
		}
		for(uint uChannel = 0; uChannel < SOUND_CHANNELS; uChannel++)
		{
			const long iStep = gAfter[uChannel] - gBefore[uChannel];
			*pOut++ = (short)(gBefore[uChannel] + iStep * (long)guBetween / (long)gDevice.uRate);
		}
		guBetween += SOUND_RATE;
	}
}

//Writes until uUntil.
static void Write(ui64 uUntil)
{
	while(guWritten < uUntil)
	{
		const uint uPlace = (uint)(guWritten % gDevice.uFrames);
		uint uFrames = gDevice.uFrames - uPlace;
		uFrames = (uUntil - guWritten < uFrames) ? (uint)(uUntil - guWritten) : uFrames;
		Convert(gDevice.pRing + uPlace * SOUND_CHANNELS, uFrames);
		guWritten += uFrames;
	}
}

//Clears what was played.
static void Clear(void)
{
	while(guCleared + KEEP_FRAMES < guPlayed)
	{
		memset(gDevice.pRing + (uint)(guCleared % gDevice.uFrames) * SOUND_CHANNELS, 0, SOUND_FRAME_BYTES);
		guCleared++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads where the card is. False if it did not move.
static bool Follow(uint *pPosition)
{
	const uint uPosition = gDevice.GetPosition() % gDevice.uFrames;
	const uint uMoved = (uPosition + gDevice.uFrames - *pPosition) % gDevice.uFrames;
	if(uMoved == 0 || uMoved > gDevice.uFrames - JITTER_FRAMES)
	{
		return false;
	}
	*pPosition = uPosition;
	guPlayed += uMoved;
	return true;
}

//Forgets what was in the ring.
static void Reset(void)
{
	guPlayed = 0;
	guWritten = 0;
	guCleared = 0;
	guFrame = CONVERT_FRAMES;
	guBetween = 0;
	memset(gBefore, 0, sizeof(gBefore));
	memset(gAfter, 0, sizeof(gAfter));
	memset(gDevice.pRing, 0, gDevice.uFrames * SOUND_FRAME_BYTES);
}

//Plays until nobody has needed the card for a while. False if it stopped. *pMoved is set to true if it played something.
static bool PlayStreams(bool *pMoved)
{
	const uint uAhead = gDevice.uRate / 1000 * AHEAD_TIME;
	uint uPosition = 0;
	Reset();
	Write(uAhead);
	if(!gDevice.Start())
	{
		return false;
	}
	uint uWanted = GetTickCount();
	uint uWatched = uWanted;
	uint uStill = 0;
	while(uStill < STUCK_LOOKS)
	{
		(void)Scheduler::Sleep(PERIOD_TIME, false);
		const uint uNow = GetTickCount();
		uStill++;
		if(Follow(&uPosition))
		{
			uStill = 0;
			*pMoved = true;
		}
		Clear();
		guWritten = (guWritten < guPlayed) ? guPlayed : guWritten; //Too late for these.
		Write(guPlayed + uAhead);
		if(Mixer::WantsCard())
		{
			uWanted = uNow;
		}
		else if(uNow - uWanted >= IDLE_TIME || Mixer::IsElsewhere())
		{
			break;
		}
		if(gDevice.Watch && uNow - uWatched >= WATCH_TIME)
		{
			uWatched = uNow;
			gDevice.Watch();
		}
	}
	gDevice.Stop();
	return uStill < STUCK_LOOKS;
}

static void SoundThread(void *pArgument)
{
	uint uFailed = 0;
	for(;;)
	{
		const uint uSeen = gQueue.uGeneration;
		if(!Mixer::WantsCard())
		{
			(void)Scheduler::Wait(&gQueue, uSeen, WAIT_FOREVER, false);
			continue;
		}
		Mixer::SetCardPlays(true);
		bool bMoved = false;
		const bool bWorks = PlayStreams(&bMoved);
		Mixer::SetCardPlays(false);
		if(bWorks)
		{
			continue;
		}
		//The streams go on by the clock, as without a card. A busy virtual machine can stop its card for a while.
		Serial->Log("Sound: %s has stopped", gDevice.sName);
		uFailed = bMoved ? 0 : uFailed + 1;
		if(uFailed == MAX_FAILED)
		{
			Serial->Log("Sound: it never moved, so it is not used anymore");
			gbPresent = false;
			Scheduler::ExitThread();
		}
		(void)Scheduler::Sleep(RETRY_TIME, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SoundCard::Initialize(BootStatusMsg bootStatusMsg)
{
	char sText[128];
	DRIVERSTART Start;
	memset(&Start, 0, sizeof(Start));
	Start.pSound = &gDevice;
	if(!DriverLoader::Start(DRIVERKIND_SOUND, &Start))
	{
		PCIDEVICE Card;
		if(PCI::FindClass(0x04, 0x01, &Card) || PCI::FindClass(0x04, 0x03, &Card))
		{
			snprintf(sText, sizeof(sText), "Sound: no driver works with the card %04x:%04x.", Card.uVendor, Card.uDeviceId);
			bootStatusMsg(BMS_VERBOSE, sText);
			Serial->Log("%s", sText);
		}
		return true;
	}
	if(!gDevice.uRate || gDevice.uFrames < SOUNDDEVICE_MIN_FRAMES)
	{
		Serial->Log("Sound: the driver for %s does not say how it plays", gDevice.sName);
		return false;
	}
	snprintf(sText, sizeof(sText), "Sound: %s, %u Hz.", gDevice.sName, gDevice.uRate);
	bootStatusMsg(BMS_VERBOSE, sText);
	Serial->Log("%s", sText);
	gbPresent = Scheduler::CreateThread("Sound", SoundThread, NULL, 16384) != NULL;
	return gbPresent;
}

const char *SoundCard::Name(void)
{
	return gbPresent ? gDevice.sName : "";
}

void SoundCard::Wake(void)
{
	Scheduler::WakeAll(&gQueue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

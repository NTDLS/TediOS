////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MIXER_CPP_
#define _MIXER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Mixer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "Mixer.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MIX_FRAMES			256				//That are mixed at once.
#define LISTEN_FRAMES		(SOUND_RATE / 2)	//What the listener can be late. After that, it loses the oldest.
#define MAX_CATCH_UP		(SOUND_MAX_BUFFER + LISTEN_FRAMES)	//No stream has more than that.
#define UNITY				65536u			//A volume of 100, for GainOf().

typedef struct _tag_Sound_Stream {
	uint uId;
	uint uProcessId;
	short *pData;				//A ring of uSize frames.
	uint uSize;
	uint uFirst;				//The next one to play.
	uint uUsed;
	uint uGain;
	bool bPaused;
	bool bFinish;				//Its process has closed it: it goes away when it is empty.
	struct _tag_Sound_Stream *pNext;
} SOUNDSTREAM;

MUTEX gSoundLock;

static SOUNDSTREAM *gpStreams;
static uint guStreams;
static uint guNextId = 1;
static ui64 guPlayed;			//Frames since the start of the system.
static uint guVolume = 50;
static bool gbMuted;

static uint guListener;			//The process that listens, 0 for none.
static short *gpHeard;			//What it did not read yet, a ring of LISTEN_FRAMES. NULL without one.
static uint guHeardFirst;
static uint guHeard;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//All of these are called with gSoundLock.

//Ears hear a volume that is twice as high as about four times the power: with a square, the steps sound alike.
static uint GainOf(uint uVolume)
{
	return uVolume * uVolume * (UNITY / 16) / (SOUND_MAX_VOLUME * SOUND_MAX_VOLUME / 16);
}

static SOUNDSTREAM *Find(uint uId)
{
	SOUNDSTREAM *pStream = gpStreams;
	while(pStream && (pStream->uId != uId || pStream->uProcessId != CurrentProcessId() || pStream->bFinish))
	{
		pStream = pStream->pNext;
	}
	return pStream;
}

//The stream that *ppLink points to.
static void Free(SOUNDSTREAM **ppLink)
{
	SOUNDSTREAM *pStream = *ppLink;
	*ppLink = pStream->pNext;
	free(pStream->pData);
	free(pStream);
	guStreams--;
}

//Takes the next frames out of a stream, and adds them to the others.
static void AddStream(SOUNDSTREAM *pStream, int *pMix, uint uFrames)
{
	uFrames = (uFrames > pStream->uUsed) ? pStream->uUsed : uFrames;
	for(uint uFrame = 0; uFrame < uFrames; uFrame++)
	{
		const short *pIn = pStream->pData + pStream->uFirst * SOUND_CHANNELS;
		pMix[2 * uFrame] += (pIn[0] * (int)pStream->uGain) >> 16;
		pMix[2 * uFrame + 1] += (pIn[1] * (int)pStream->uGain) >> 16;
		pStream->uFirst = (pStream->uFirst + 1 == pStream->uSize) ? 0 : pStream->uFirst + 1;
	}
	pStream->uUsed -= uFrames;
}

//For the listener. Without room, the oldest goes.
static void Hear(const int *pMix, uint uFrames)
{
	const uint uGain = gbMuted ? 0 : GainOf(guVolume);
	for(uint uFrame = 0; uFrame < uFrames; uFrame++)
	{
		if(guHeard == LISTEN_FRAMES)
		{
			guHeardFirst = (guHeardFirst + 1) % LISTEN_FRAMES;
			guHeard--;
		}
		short *pOut = gpHeard + (guHeardFirst + guHeard) % LISTEN_FRAMES * SOUND_CHANNELS;
		for(uint uChannel = 0; uChannel < SOUND_CHANNELS; uChannel++)
		{
			const long iValue = ((long)pMix[uFrame * SOUND_CHANNELS + uChannel] * uGain) >> 16; //All streams together do not fit in an int.
			pOut[uChannel] = (short)((iValue > 32767) ? 32767 : (iValue < -32768) ? -32768 : iValue);
		}
		guHeard++;
	}
}

//Plays what the time since the last call says.
static void CatchUp(void)
{
	const ui64 uMicroseconds = GetMicroseconds();
	const ui64 uNow = uMicroseconds / 1000000 * SOUND_RATE + uMicroseconds % 1000000 * SOUND_RATE / 1000000;
	ui64 uDue = (uNow > guPlayed) ? uNow - guPlayed : 0;
	guPlayed += uDue;
	if(!gpStreams && !gpHeard)
	{
		return;
	}
	uDue = (uDue > MAX_CATCH_UP) ? MAX_CATCH_UP : uDue;
	while(uDue)
	{
		int Mix[MIX_FRAMES * SOUND_CHANNELS];
		const uint uFrames = (uDue > MIX_FRAMES) ? MIX_FRAMES : (uint)uDue;
		memset(Mix, 0, sizeof(Mix));
		for(SOUNDSTREAM *pStream = gpStreams; pStream; pStream = pStream->pNext)
		{
			if(!pStream->bPaused)
			{
				AddStream(pStream, Mix, uFrames);
			}
		}
		if(gpHeard)
		{
			Hear(Mix, uFrames);
		}
		uDue -= uFrames;
	}
	for(SOUNDSTREAM **ppLink = &gpStreams; *ppLink; )
	{
		if((*ppLink)->bFinish && !(*ppLink)->uUsed)
		{
			Free(ppLink);
		}
		else{
			ppLink = &(*ppLink)->pNext;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Mixer::Open(uint uFrames)
{
	if(uFrames == 0 || uFrames > SOUND_MAX_BUFFER)
	{
		return 0;
	}
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	if(guStreams == SOUND_MAX_STREAMS)
	{
		return 0;
	}
	SOUNDSTREAM *pStream = (SOUNDSTREAM *)calloc(1, sizeof(SOUNDSTREAM));
	if(!pStream)
	{
		return 0;
	}
	pStream->pData = (short *)malloc(uFrames * SOUND_FRAME_BYTES);
	if(!pStream->pData)
	{
		free(pStream);
		return 0;
	}
	pStream->uId = guNextId++;
	guNextId += (guNextId == 0) ? 1 : 0;
	pStream->uProcessId = CurrentProcessId();
	pStream->uSize = uFrames;
	pStream->uGain = UNITY;
	pStream->pNext = gpStreams;
	gpStreams = pStream;
	guStreams++;
	return pStream->uId;
}

uint Mixer::Write(uint uId, const short *pIn, uint uFrames)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	SOUNDSTREAM *pStream = Find(uId);
	if(!pStream)
	{
		return SOUND_ERROR;
	}
	const uint uRoom = pStream->uSize - pStream->uUsed;
	uFrames = (uFrames > uRoom) ? uRoom : uFrames;
	const uint uAt = (pStream->uFirst + pStream->uUsed) % pStream->uSize;
	const uint uUntilEnd = pStream->uSize - uAt;
	const uint uPart = (uFrames > uUntilEnd) ? uUntilEnd : uFrames;
	memcpy(pStream->pData + uAt * SOUND_CHANNELS, pIn, uPart * SOUND_FRAME_BYTES);
	memcpy(pStream->pData, pIn + uPart * SOUND_CHANNELS, (uFrames - uPart) * SOUND_FRAME_BYTES);
	pStream->uUsed += uFrames;
	return uFrames;
}

uint Mixer::Pending(uint uId)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	const SOUNDSTREAM *pStream = Find(uId);
	return pStream ? pStream->uUsed : SOUND_ERROR;
}

bool Mixer::Control(uint uId, uint uWhat, uint uValue)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	SOUNDSTREAM *pStream = Find(uId);
	if(!pStream)
	{
		return false;
	}
	switch(uWhat)
	{
		case SOUNDCONTROL_VOLUME:
			if(uValue > SOUND_MAX_VOLUME)
			{
				return false;
			}
			pStream->uGain = GainOf(uValue);
			return true;
		case SOUNDCONTROL_PAUSE:
			pStream->bPaused = uValue != 0;
			return true;
		case SOUNDCONTROL_CLEAR:
			pStream->uUsed = 0;
			return true;
	}
	return false;
}

bool Mixer::Close(uint uId, bool bFinish)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	SOUNDSTREAM *pStream = Find(uId);
	if(!pStream)
	{
		return false;
	}
	if(bFinish && pStream->uUsed)
	{
		pStream->bFinish = true;
		pStream->bPaused = false;
		return true;
	}
	SOUNDSTREAM **ppLink = &gpStreams;
	while(*ppLink != pStream)
	{
		ppLink = &(*ppLink)->pNext;
	}
	Free(ppLink);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Mixer::SetVolume(uint uVolume, bool bMuted)
{
	if(uVolume > SOUND_MAX_VOLUME)
	{
		return false;
	}
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	guVolume = uVolume;
	gbMuted = bMuted;
	return true;
}

void Mixer::GetState(SYSSOUNDSTATE *pOut)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	pOut->uVolume = guVolume;
	pOut->bMuted = gbMuted;
	pOut->uStreams = guStreams;
	pOut->uListener = guListener;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//With gSoundLock.
static void StopListening(void)
{
	free(gpHeard);
	gpHeard = NULL;
	guHeard = 0;
	Serial->Log("Process %u does not listen to the sound anymore", guListener);
	guListener = 0;
}

bool Mixer::Listen(bool bStart)
{
	const uint uProcessId = CurrentProcessId();
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	if(guListener && guListener != uProcessId)
	{
		return false;
	}
	if(!bStart)
	{
		if(guListener)
		{
			StopListening();
		}
		return true;
	}
	if(!guListener)
	{
		gpHeard = (short *)malloc(LISTEN_FRAMES * SOUND_FRAME_BYTES);
		if(!gpHeard)
		{
			return false;
		}
		guListener = uProcessId;
		Serial->Log("Process %u listens to the sound", uProcessId);
	}
	guHeardFirst = 0;
	guHeard = 0; //Only what comes from now on.
	return true;
}

uint Mixer::Read(short *pOut, uint uFrames)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	if(!guListener || guListener != CurrentProcessId())
	{
		return SOUND_ERROR;
	}
	uFrames = (uFrames > guHeard) ? guHeard : uFrames;
	const uint uUntilEnd = LISTEN_FRAMES - guHeardFirst;
	const uint uPart = (uFrames > uUntilEnd) ? uUntilEnd : uFrames;
	memcpy(pOut, gpHeard + guHeardFirst * SOUND_CHANNELS, uPart * SOUND_FRAME_BYTES);
	memcpy(pOut + uPart * SOUND_CHANNELS, gpHeard, (uFrames - uPart) * SOUND_FRAME_BYTES);
	guHeardFirst = (guHeardFirst + uFrames) % LISTEN_FRAMES;
	guHeard -= uFrames;
	return uFrames;
}

//What it closed itself and is not finished yet goes too: its sound ends with it.
void Mixer::CloseProcess(uint uProcessId)
{
	MutexGuard Guard(&gSoundLock);
	CatchUp();
	for(SOUNDSTREAM **ppLink = &gpStreams; *ppLink; )
	{
		if((*ppLink)->uProcessId == uProcessId)
		{
			Free(ppLink);
		}
		else{
			ppLink = &(*ppLink)->pNext;
		}
	}
	if(guListener && guListener == uProcessId)
	{
		StopListening();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

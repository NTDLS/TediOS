////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PLAY_ENTRY_CPP_
#define _PLAY_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sound on the command line:

        PLAY <file>...                 Plays WAV files, one after the other.
        PLAY TONE <hertz> [ms]         Plays a tone.
        PLAY VOLUME [0-100|MUTE|ON]    Displays the volume, or sets it.
        PLAY RECORD <file> <seconds>   Writes what all applications play to a WAV file.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Sound/WaveFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FRAMES_AT_ONCE		2048
#define NUMBER_SIZE			16
#define TONE_TIME			500			//Milliseconds.
#define TONE_LOUD			12000.0f	//Of 32767.
#define TONE_EDGE			441			//Frames until it is that loud, and at the end: without that it clicks.
#define MAX_RECORD			3600		//Seconds.
#define WAVE_HEADER			44
#define TWO_PI				6.28318531f

static short gSamples[FRAMES_AT_ONCE * SOUND_CHANNELS];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Usage(void)
{
	printf("\nPLAY <file>...                 Plays WAV files.\n");
	printf("PLAY TONE <hertz> [ms]         Plays a tone.\n");
	printf("PLAY VOLUME [0-100|MUTE|ON]    Displays the volume, or sets it.\n");
	printf("PLAY RECORD <file> <seconds>   Writes everything that is played to a WAV file.\n");
	return 1;
}

//The next argument as a number. False if there is none, or if it is outside of the limits.
static bool NextNumber(const char **psArguments, uint uLowest, uint uHighest, uint *pOut)
{
	char sNumber[NUMBER_SIZE];
	if(!NextArgument(psArguments, sNumber, sizeof(sNumber)) || !IsNumeric(sNumber))
	{
		return false;
	}
	*pOut = atoi(sNumber);
	return *pOut >= uLowest && *pOut <= uHighest;
}

static bool OpenStream(SoundStream *pStream)
{
	if(!pStream->Open())
	{
		printf("\nThere is not enough memory, or there are too many sounds.\n");
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool PlayFile(const char *sName, SoundStream *pStream)
{
	char sPath[APPLICATION_MAX_PATH];
	WaveFile Wave;
	if(!FullPath(sName, sPath) || !Wave.Open(sPath))
	{
		printf("\n%s: %s\n", sName, *Wave.ErrorText() ? Wave.ErrorText() : "The path is too long.");
		return false;
	}
	const uint uSeconds = Wave.Frames() / SOUND_RATE;
	printf("\n%s: %u:%02u, %u Hz, %u bits, %s", sName, uSeconds / 60, uSeconds % 60, Wave.Rate(), Wave.Bits(),
		(Wave.Channels() == 1) ? "mono" : (Wave.Channels() == 2) ? "stereo" : "more than two channels");
	uint uFrames;
	while((uFrames = Wave.Read(gSamples, FRAMES_AT_ONCE)) != 0)
	{
		if(!pStream->Write(gSamples, uFrames))
		{
			return false;
		}
	}
	return pStream->Finish();
}

static int PlayFiles(const char *sArguments)
{
	SoundStream Stream;
	char sName[APPLICATION_MAX_PATH];
	bool bPlayed = OpenStream(&Stream);
	while(bPlayed && NextArgument(&sArguments, sName, sizeof(sName)))
	{
		bPlayed = PlayFile(sName, &Stream);
	}
	printf("\n");
	return bPlayed ? 0 : 1;
}

//The series of a sine, which starts with the angle and 2, or of a cosine, with 1 and 1. For angles up to PI.
static float Series(float fTerm, float fAngle, int iNext)
{
	float fSum = 0.0f;
	for(int iTerm = 0; iTerm < 10; iTerm++)
	{
		fSum += fTerm;
		fTerm *= -fAngle * fAngle / (float)(iNext * (iNext + 1));
		iNext += 2;
	}
	return fSum;
}

//A point that goes around a circle: its height is the wave. That needs no sine for each sample, only for the first step.
static int PlayTone(const char *sArguments)
{
	uint uHertz;
	uint uTime = TONE_TIME;
	if(!NextNumber(&sArguments, 20, 20000, &uHertz) || (*sArguments && !NextNumber(&sArguments, 1, 600000, &uTime)))
	{
		return Usage();
	}
	SoundStream Stream;
	if(!OpenStream(&Stream))
	{
		return 1;
	}
	const float fStep = TWO_PI * (float)uHertz / (float)SOUND_RATE;
	const float fSine = Series(fStep, fStep, 2);
	const float fCosine = Series(1.0f, fStep, 1);
	const uint uFrames = SOUND_FRAMES(uTime);
	float fX = 1.0f;
	float fY = 0.0f;
	uint uInBuffer = 0;
	for(uint uFrame = 0; uFrame < uFrames; uFrame++)
	{
		const uint uFromEnd = (uFrame < uFrames - 1 - uFrame) ? uFrame : uFrames - 1 - uFrame;
		const float fLoud = (uFromEnd < TONE_EDGE) ? TONE_LOUD * (float)uFromEnd / TONE_EDGE : TONE_LOUD;
		gSamples[uInBuffer * 2] = gSamples[uInBuffer * 2 + 1] = (short)(fY * fLoud);
		const float fNewX = fX * fCosine - fY * fSine;
		fY = fX * fSine + fY * fCosine;
		//Back to the circle: the errors add up otherwise.
		const float fFix = 1.5f - 0.5f * (fNewX * fNewX + fY * fY);
		fX = fNewX * fFix;
		fY *= fFix;
		if(++uInBuffer == FRAMES_AT_ONCE || uFrame + 1 == uFrames)
		{
			if(!Stream.Write(gSamples, uInBuffer))
			{
				return 1;
			}
			uInBuffer = 0;
		}
	}
	return Stream.Finish() ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Volume(const char *sArguments)
{
	SYSSOUNDSTATE State;
	char sValue[NUMBER_SIZE];
	Sound::GetState(&State);
	if(!NextArgument(&sArguments, sValue, sizeof(sValue)))
	{
		printf("\nThe volume is %u%s. ", State.uVolume, State.bMuted ? ", and the sound is off" : "");
		printf(State.sCard[0] ? "The sound card is %s." : "There is no sound card%s.", State.sCard);
		printf("%s\n", State.uListener ? " Another application gets the sound, like rdpserv." : "");
		return 0;
	}
	if(strcmpi(sValue, "mute") == 0 || strcmpi(sValue, "on") == 0)
	{
		return Sound::SetVolume(State.uVolume, strcmpi(sValue, "mute") == 0) ? 0 : 1;
	}
	return (IsNumeric(sValue) && Sound::SetVolume(atoi(sValue), false)) ? 0 : Usage();
}

static void PutDword(byte *pOut, uint uValue)
{
	memcpy(pOut, &uValue, sizeof(uValue));
}

static void MakeHeader(byte *pOut, uint uBytes)
{
	memcpy(pOut, "RIFF....WAVEfmt ", 16);
	PutDword(pOut + 4, uBytes + WAVE_HEADER - 8);
	PutDword(pOut + 16, 16);
	PutDword(pOut + 20, 1 | (SOUND_CHANNELS << 16));
	PutDword(pOut + 24, SOUND_RATE);
	PutDword(pOut + 28, SOUND_RATE * SOUND_FRAME_BYTES);
	PutDword(pOut + 32, SOUND_FRAME_BYTES | (16 << 16));
	memcpy(pOut + 36, "data", 4);
	PutDword(pOut + 40, uBytes);
}

static int Record(const char *sArguments)
{
	char sName[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	uint uSeconds;
	if(!NextArgument(&sArguments, sName, sizeof(sName)) || !NextNumber(&sArguments, 1, MAX_RECORD, &uSeconds) || !FullPath(sName, sPath))
	{
		return Usage();
	}
	byte Header[WAVE_HEADER];
	uint uLeft = uSeconds * SOUND_RATE;
	MakeHeader(Header, uLeft * SOUND_FRAME_BYTES);
	File Out;
	if(!Out.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) || Out.Write(Header, sizeof(Header)) != sizeof(Header))
	{
		printf("\n%s: %s\n", sName, FileSystem::LastErrorText());
		return 1;
	}
	if(!Sound::Listen(false))
	{
		printf("\nAnother application has the sound, like rdpserv.\n");
		return 1;
	}
	bool bWritten = true;
	while(uLeft && bWritten)
	{
		const uint uFrames = Sound::Read(gSamples, (uLeft < FRAMES_AT_ONCE) ? uLeft : FRAMES_AT_ONCE);
		bWritten = uFrames ? Out.Write(gSamples, uFrames * SOUND_FRAME_BYTES) == uFrames * SOUND_FRAME_BYTES : Sleep(20);
		uLeft -= uFrames;
	}
	Sound::StopListening();
	if(uLeft)
	{
		//Ended early: the file says how much there is.
		MakeHeader(Header, (uSeconds * SOUND_RATE - uLeft) * SOUND_FRAME_BYTES);
		(void)(Out.Seek(0) && Out.Write(Header, sizeof(Header)));
	}
	return uLeft ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	const char *sRest = sArguments;
	char sCommand[NUMBER_SIZE];
	if(!NextArgument(&sRest, sCommand, sizeof(sCommand)) || strcmp(sCommand, "/?") == 0)
	{
		return Usage();
	}
	return (strcmpi(sCommand, "tone") == 0) ? PlayTone(sRest) : (strcmpi(sCommand, "volume") == 0) ? Volume(sRest)
		: (strcmpi(sCommand, "record") == 0) ? Record(sRest) : PlayFiles(sArguments);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

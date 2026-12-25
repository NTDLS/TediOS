////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUND_SOUNDEFFECT_CPP_
#define _SOUND_SOUNDEFFECT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SoundEffect.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "SoundEffect.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SoundEffect::Load(const char *sPath)
{
	free(this->pSamples);
	this->pSamples = NULL;
	this->uFrames = 0;
	WaveFile Wave;
	if(!Wave.Open(sPath) || !Wave.Frames())
	{
		return false;
	}
	const uint uWanted = (Wave.Frames() > SOUND_MAX_BUFFER) ? SOUND_MAX_BUFFER : Wave.Frames();
	this->pSamples = (short *)malloc(uWanted * SOUND_FRAME_BYTES);
	this->uFrames = this->pSamples ? Wave.Read(this->pSamples, uWanted) : 0;
	return this->uFrames > 0;
}

bool SoundEffect::Load(const char *sApplicationName, const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(sApplicationName, sFile, sPath);
	return this->Load(sPath);
}

void SoundEffect::Play(uint uVolume) const
{
	SoundStream Stream;
	if(this->uFrames && Stream.OpenFrames(this->uFrames))
	{
		Stream.SetVolume(uVolume);
		Stream.TryWrite(this->pSamples, this->uFrames);
		Stream.CloseLater();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

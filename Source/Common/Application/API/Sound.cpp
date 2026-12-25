////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SOUND_CPP_
#define _API_SOUND_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Sound.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "Sound.h"
#include "Time.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SoundStream::Open(uint uMilliseconds)
{
	return this->OpenFrames(SOUND_FRAMES(uMilliseconds));
}

bool SoundStream::OpenFrames(uint uFrames)
{
	this->Close();
	this->uSize = uFrames;
	this->uId = SysCall(SYS_SOUND_OPEN, this->uSize);
	return this->uId != 0;
}

void SoundStream::Close(void)
{
	if(this->uId)
	{
		SysCall(SYS_SOUND_CLOSE, this->uId, false);
		this->uId = 0;
	}
}

void SoundStream::CloseLater(void)
{
	if(this->uId)
	{
		SysCall(SYS_SOUND_CLOSE, this->uId, true);
		this->uId = 0;
	}
}

uint SoundStream::TryWrite(const short *pIn, uint uFrames)
{
	const uint uTaken = (this->uId && uFrames) ? SysCall(SYS_SOUND_WRITE, this->uId, (uintptr_t)pIn, uFrames) : 0;
	return (uTaken == SOUND_ERROR) ? 0 : uTaken;
}

bool SoundStream::Write(const short *pIn, uint uFrames)
{
	if(!this->uId)
	{
		return false;
	}
	for(;;)
	{
		const uint uTaken = this->TryWrite(pIn, uFrames);
		pIn += uTaken * SOUND_CHANNELS;
		uFrames -= uTaken;
		if(!uFrames)
		{
			return true;
		}
		//Until a quarter of the buffer is free, or enough for the rest.
		const uint uWanted = (uFrames < this->uSize / 4) ? uFrames : this->uSize / 4;
		if(!Sleep(uWanted * 1000 / SOUND_RATE + 1))
		{
			return false;
		}
	}
}

bool SoundStream::Finish(void)
{
	uint uLeft;
	while((uLeft = this->Pending()) != 0)
	{
		if(!Sleep(uLeft * 1000 / SOUND_RATE + 1))
		{
			return false;
		}
	}
	return true;
}

uint SoundStream::Pending(void)
{
	const uint uLeft = this->uId ? SysCall(SYS_SOUND_PENDING, this->uId) : 0;
	return (uLeft == SOUND_ERROR) ? 0 : uLeft;
}

bool SoundStream::SetVolume(uint uVolume)
{
	return SysCall(SYS_SOUND_CONTROL, this->uId, SOUNDCONTROL_VOLUME, uVolume) != 0;
}

bool SoundStream::Pause(bool bPause)
{
	return SysCall(SYS_SOUND_CONTROL, this->uId, SOUNDCONTROL_PAUSE, bPause) != 0;
}

bool SoundStream::Clear(void)
{
	return SysCall(SYS_SOUND_CONTROL, this->uId, SOUNDCONTROL_CLEAR, 0) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Sound::SetVolume(uint uVolume, bool bMuted)
{
	return SysCall(SYS_SOUND_SETVOLUME, uVolume, bMuted) != 0;
}

void Sound::GetState(SYSSOUNDSTATE *pOut)
{
	SysCall(SYS_SOUND_GETSTATE, (uintptr_t)pOut);
}

bool Sound::Listen(bool bAlone)
{
	return SysCall(SYS_SOUND_LISTEN, bAlone ? SOUNDLISTEN_ALONE : SOUNDLISTEN_TOO) != 0;
}

void Sound::StopListening(void)
{
	SysCall(SYS_SOUND_LISTEN, SOUNDLISTEN_STOP);
}

uint Sound::Read(short *pOut, uint uFrames)
{
	const uint uRead = SysCall(SYS_SOUND_READ, (uintptr_t)pOut, uFrames);
	return (uRead == SOUND_ERROR) ? 0 : uRead;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

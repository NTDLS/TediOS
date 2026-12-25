////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MIXER_H_
#define _MIXER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The sound of all processes as one: each has streams, which are played at the same time.

    While the sound card plays, it is the clock: the thread of SoundCard.cpp takes the frames out of the streams that the card needs next.
    Without a card, or while it is stopped, there is no thread for it. The clock of the system says how many frames were played since the last time, and
        whoever uses a stream or listens first makes the mixer catch up: that many frames leave the streams. So a stream takes the time that it takes,
        whether something can be heard or not.
    The listener is a process that also gets the frames, to play them somewhere else like RdpServ, or to write them to a file.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Mutex;

extern struct _tag_Mutex gSoundLock;	//Nothing else is locked with it, but memory.

//The functions are those of the system calls SYS_SOUND_*.
namespace Mixer {
	uint Open(uint uFrames);
	uint Write(uint uId, const short *pIn, uint uFrames);
	uint Pending(uint uId);
	bool Control(uint uId, uint uWhat, uint uValue);
	bool Close(uint uId, bool bFinish);

	bool SetVolume(uint uVolume, bool bMuted);
	void GetState(SYSSOUNDSTATE *pOut);

	bool Listen(uint uMode);
	uint Read(short *pOut, uint uFrames);

	void CloseProcess(uint uProcessId);

	//For SoundCard.cpp:
	bool WantsCard(void);					//There is a stream, and it should be heard here.
	bool IsElsewhere(void);					//The listener is the only one that should hear it.
	void SetCardPlays(bool bPlays);			//While it does, time only goes on with Play().
	void Play(short *pOut, uint uFrames);	//Takes the next frames out of the streams.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

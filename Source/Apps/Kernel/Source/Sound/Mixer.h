////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MIXER_H_
#define _MIXER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The sound of all processes as one: each has streams, which are played at the same time.

    There is no thread for it. The clock says how many samples were played since the last time, and whoever uses a stream or listens first makes the
        mixer catch up: that many samples leave the streams, and go to the listener if there is one. So a stream takes the time that it takes,
        whether something can be heard or not.
    The listener is a process that plays it somewhere else, like RdpServ. The driver of a sound card would be another one.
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

	bool Listen(bool bStart);
	uint Read(short *pOut, uint uFrames);

	void CloseProcess(uint uProcessId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

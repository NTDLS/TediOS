////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SOUND_H_
#define _API_SOUND_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sound: samples that are played, together with those of the other applications. They always have the same format: SOUND_RATE frames each second,
        and a frame is two shorts, for the left and the right. Common/Sound has classes for WAV files and for short sounds.

            SoundStream Stream;
            if(Stream.Open())
            {
                Stream.Write(pSamples, uFrames);	//Waits while the buffer is full.
                Stream.Finish();
            }

    It works without anything to play it on: then it takes the same time, and nobody hears it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SOUND_DEFAULT_BUFFER	200		//Milliseconds.

class SoundStream {
public:
	SoundStream(void) : uId(0), uSize(0) { }
	~SoundStream(void) { this->Close(); }

	//A longer buffer needs less attention, a shorter one is heard sooner. At most 5 seconds. False without memory, or with too many streams.
	bool Open(uint uMilliseconds = SOUND_DEFAULT_BUFFER);
	bool OpenFrames(uint uFrames);					//The same, for an exact number.
	void Close(void);								//What was not played yet is lost.
	void CloseLater(void);							//When it was played, without waiting for that. The end of the application still ends it.
	bool IsOpen(void) const { return this->uId != 0; }

	uint TryWrite(const short *pIn, uint uFrames);	//As many as there is room for now.
	bool Write(const short *pIn, uint uFrames);		//Waits until there is room for all of them. False after Ctrl+C.
	bool Finish(void);								//Waits until everything was played. False after Ctrl+C.
	uint Pending(void);								//Frames that were not played yet.

	bool SetVolume(uint uVolume);					//0 to SOUND_MAX_VOLUME, only of this one.
	bool Pause(bool bPause);
	bool Clear(void);								//Forgets what was not played yet.

private:
	//Not copied: two objects would close the same stream.
	SoundStream(const SoundStream &);
	SoundStream &operator=(const SoundStream &);

	uint uId;
	uint uSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Sound {
	bool SetVolume(uint uVolume, bool bMuted);		//Of everything, 0 to SOUND_MAX_VOLUME.
	void GetState(SYSSOUNDSTATE *pOut);

	//Everything that is played, for an application that brings it somewhere else: one at a time. It has to read all the time, half a second is kept.
	//False if another one does this, or without memory. bAlone: the sound card is silent meanwhile, because somebody hears it at another place.
	bool Listen(bool bAlone);
	void StopListening(void);
	uint Read(short *pOut, uint uFrames);			//As many as there are, but at most uFrames. Silence too. 0 without Listen().
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

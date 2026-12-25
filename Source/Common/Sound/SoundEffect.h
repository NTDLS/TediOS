////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUND_SOUNDEFFECT_H_
#define _SOUND_SOUNDEFFECT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SoundEffect: a short sound, like for a game. It is kept in memory, and Play() returns at once. It can be played again before it has ended, then
        both are heard.

            SoundEffect Bang;
            Bang.Load("Minesweeper", "Explosion.wav");	//AppData\Minesweeper\Explosion.wav
            Bang.Play();

    Without the file, or with too many sounds, there is just nothing to hear.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "WaveFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SoundEffect {
public:
	SoundEffect(void) : pSamples(NULL), uFrames(0) { }
	~SoundEffect(void) { free(this->pSamples); }

	bool Load(const char *sPath);								//At most SOUND_MAX_BUFFER frames of it, 5 seconds.
	bool Load(const char *sApplicationName, const char *sFile);	//Of its directory in AppData.
	void Play(uint uVolume = SOUND_MAX_VOLUME) const;

private:
	//Not copied: two objects would free the same samples.
	SoundEffect(const SoundEffect &);
	SoundEffect &operator=(const SoundEffect &);

	short *pSamples;
	uint uFrames;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

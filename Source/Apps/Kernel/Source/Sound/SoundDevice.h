////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUNDDEVICE_H_
#define _SOUNDDEVICE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the kernel needs from the driver of a sound card.

    The card plays a ring of frames in memory, again and again, and says where it is. The thread in SoundCard.cpp writes what comes next a short time before
        the card gets there. It wakes by the clock, so a driver needs no interrupt: it only sets the card up.
    A frame is a sample for the left and one for the right, a short each. The card is stopped while there is nothing to play.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Sound_Device {
	char sName[SOUND_CARD_NAME_SIZE];	//Like "Intel HD Audio (ALC256)".
	uint uRate;					//The frames that it plays in a second. The mixer converts, if that is not SOUND_RATE.
	short *pRing;
	uint uFrames;				//In the ring: SOUNDDEVICE_MIN_FRAMES or more.
	//All of these are called by one thread, which can wait in them.
	bool (*Start)(void);		//Plays the ring from its first frame on.
	void (*Stop)(void);
	uint (*GetPosition)(void);	//The frame in the ring that is played now. Called at least every 50 ms while it plays.
	void (*Watch)(void);		//Called every second while it plays, for example to find out whether there are headphones. Can be NULL.
} SOUNDDEVICE;

#define SOUNDDEVICE_MIN_FRAMES	8192u

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

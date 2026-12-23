////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SYNTHETICVIDEO_H_
#define _SYNTHETICVIDEO_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The video device of Hyper-V, which sets the size of the screen of a generation 2 machine. See SyntheticVideo.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace SyntheticVideo {
	//Waits until Hyper-V has told which sizes there can be. Returns at once when there is no such device. Not with gDisplayLock: the thread
	//	that gets the answer can wait for that.
	void WaitUntilReady(void);

	//Whether SetSize() can set this size, with 4 bytes for each pixel.
	bool HasSize(uint uWidth, uint uHeight);

	//The screen is this part of the memory at BOOTEFI.uScreen from now on. Does not wait, also works in a blue screen.
	bool SetSize(uint uWidth, uint uHeight, uint uBytesPerLine);

	//Something was drawn there: Hyper-V only displays what it is told about. A thread sends it, so this is quick, also with gInputLock. Does
	//	nothing when Hyper-V does not want to know it.
	void Changed(uint uX, uint uY, uint uWidth, uint uHeight);
	//The whole screen, at once and without the thread: before the system halts.
	void ShowAll(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

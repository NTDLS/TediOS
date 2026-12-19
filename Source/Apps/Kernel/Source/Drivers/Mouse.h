////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MOUSE_H_
#define _MOUSE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Mouse driver. The mouse only works in graphics mode. "GraphicsScreen.h" draws the pointer.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define MOUSE_MAX_EVENTS	32

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


class Mouse {
public:
	bool Initialize(void);						//Returns false if there is no mouse.
	bool IsPresent(void) { return this->bPresent; }

	void Start(uint uWidth, uint uHeight);		//Graphics mode has started, this is the size of the screen.
	void Stop(void);

	bool GetEvent(MOUSEEVENT *pOut);			//Returns false if nothing has happened.
	bool TakeEvent(MOUSEEVENT *pOut);			//Like GetEvent(), for whichever console is in front. For the desktops.
	bool HasEvent(void) { return this->uEvents > 0; }

	void HandleByte(byte uByte);				//Called by the interrupt, for every byte from the mouse.

private:
	bool SetSampleRate(byte uRate);
	void HandlePacket(void);
	void AddEvent(int iWheel, ushort uChanged);

	bool bPresent;
	byte uPacketSize;		//In bytes. 4 if the mouse has a wheel, otherwise 3.
	byte uPacket[4];
	byte uPacketBytes;		//Number of bytes that have arrived.
	uint uLastByteTick;

	volatile bool bActive;	//We are in graphics mode.
	int iWidth;
	int iHeight;
	int iX;
	int iY;
	bool bReverseY;			//The mouse of Hyper-V reports up and down the other way around.
	ushort uButtons;

	MOUSEEVENT Events[MOUSE_MAX_EVENTS]; //Those that have not been read yet, the oldest one first.
	volatile uint uEvents;
};

extern class Mouse *Mouse; //Has the name of the class, so "class Mouse" is the type and "Mouse->" the object.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

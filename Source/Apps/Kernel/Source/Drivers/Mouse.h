////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MOUSE_H_
#define _MOUSE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Mouse driver. The mouse only works in graphics mode. "GraphicsScreen.h" draws the pointer.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"
#include "../Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define MOUSE_MAX_EVENTS	32
#define MOUSE_MAX_POSITION	32767	//For HandlePosition(): the right and the bottom of the screen.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


class Mouse {
public:
	bool Initialize(void);						//Returns false if there is no mouse.
	bool IsPresent(void) { return this->bPresent; }

	void Start(uint uWidth, uint uHeight);		//Graphics mode has started, this is the size of the screen.
	void Stop(void);

	bool GetEvent(MOUSEEVENT *pOut);			//Returns false if nothing has happened.
	bool TakeEvent(MOUSEEVENT *pOut);			//Like GetEvent(), for whichever console is in front. For the desktops.

	//The process that has the keyboard can capture the mouse: the pointer is hidden and stays where it is, and the process
	//	gets the movement itself.
	bool Capture(bool bCapture);				//For the current process. Returns false if it is not possible.
	bool GetMotion(MOUSEMOTION *pOut);			//Since the last time. False if the current process has not captured it.
	void EndCapture(void);						//Another process gets the mouse. This and Capture() with gDisplayLock.
	uint Captor(void) { return this->uCaptor; }	//The process that captured it, 0 for none.

	bool HasEvent(void) { return this->uEvents > 0; }
	bool HasRoom(void) { return this->uEvents < MOUSE_MAX_EVENTS; }	//The next event does not push the oldest one out.

	void HandleByte(byte uByte);				//Called by the interrupt, for every byte from the mouse. With gInputLock.
	//From a mouse that knows where it is, like the one of Hyper-V.
	//	bOnly: it never sends movements, so they are made of its positions while it is captured.
	void HandlePosition(uint uX, uint uY, byte uButtons, int iWheel, bool bOnly = false);
	void FollowHost(void);						//Goes to MOUSEHOST::GetPosition(). The buttons stay as they are. With gInputLock.
	void HandleMovement(int iMoveX, int iMoveY, byte uButtons, int iWheel);	//From a mouse that does not. Down is positive.
	bool HasPS2(void) { return this->uPacketSize != 0; }
	static void FindHost(BootStatusMsg bootStatusMsg);	//Starts the driver for the pointer of a virtual machine, if there is one. Then it can call FollowHost().
	bool Arrived(void);							//One was plugged in. Returns true if there was none before.

private:
	bool SetSampleRate(byte uRate);
	void HandlePacket(void);
	void SetPositionsWanted(bool bWanted);
	bool MoveToHost(byte uButtons, int iWheel);
	void Move(int iMoveX, int iMoveY, byte uButtons, int iWheel);
	void Update(int iNewX, int iNewY, ushort uNewButtons, int iWheel);
	void AddEvent(int iWheel, ushort uChanged);
	//From 0 to MOUSE_MAX_POSITION, to pixels.
	int ScreenX(uint uX) { return uX * (this->iWidth - 1) / MOUSE_MAX_POSITION; }
	int ScreenY(uint uY) { return uY * (this->iHeight - 1) / MOUSE_MAX_POSITION; }
	void MoveByPosition(int iNewX, int iNewY);
	void Push(void);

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

	volatile uint uCaptor;	//The process that captured it, 0 for none.
	int iMotionX;			//Since the last GetMotion().
	int iMotionY;
	int iLastX;				//The last position of a mouse that only sends those.
	int iLastY;
	uint uLastPosition;		//When that came.
	int iPushX;				//-1 or 1 while it went over the edge of the screen in that direction, else 0. See Push().
	int iPushY;
	uint uLastPush;
	uint uPushRest;			//What was too little for one step.
	bool bPointerBefore;	//It was visible before Capture().

	MOUSEEVENT Events[MOUSE_MAX_EVENTS]; //Those that have not been read yet, the oldest one first.
	volatile uint uEvents;
};

extern class Mouse *Mouse; //Has the name of the class, so "class Mouse" is the type and "Mouse->" the object.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

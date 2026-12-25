////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPINPUT_H_
#define _RDPSERV_RDPINPUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The keys and the mouse of a client, as the system wants them. A client sends which key was pressed, by the number that it has on a PC
        keyboard, and not which character that is. The kernel finds the character. Only LoginScreen needs it here, so this knows it too, for a US
        keyboard like the kernel.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "RdpPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INPUT_EVENTS	256		//More than that wait are left out, but for releases.

typedef struct _tag_Input_Event {
	SCREENINPUT Input;
	char cCharacter;		//When a key was pressed: also '\r', '\b' and 27 for Escape. 0 for a key without one.
	bool bClick;			//The left button was pressed now.
} INPUTEVENT;

class RdpInput {
public:
	RdpInput(void);

	void ReadFast(RdpReader *pIn, byte uFirst);	//A fast packet.
	void ReadNormal(RdpReader *pIn);			//The same as a normal message, "Input Event PDU". From the number of events.

	bool Next(INPUTEVENT *pOut);				//False if there is none.
	void RepeatLocks(void) { this->Locks(this->uLocks); }	//Num Lock and Caps Lock, for somebody who has not heard of them yet.

private:
	void Key(uint uCode, bool bReleased, bool bExtended, bool bPause);
	char CharacterOf(uint uCode, bool bExtended) const;
	void Character(uint uCharacter);
	void Mouse(uint uFlags, uint uX, uint uY);
	void Locks(uint uFlags);
	void Add(const INPUTEVENT *pEvent);

	bool bLeftShift;
	bool bRightShift;
	uint uLocks;			//As the client sent them.
	bool bCapsLock;
	bool bControl;			//Ctrl or Alt: no text then.
	bool bPauseKey;			//The next key is the rest of the Pause key.
	uint uButtons;			//MOUSEBUTTON_*
	int iMouseX;
	int iMouseY;
	int iWheelRest;			//What was too little for one step.
	INPUTEVENT Events[INPUT_EVENTS];
	uint uFirst;
	uint uCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPINPUT_H_
#define _RDPSERV_RDPINPUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The keys and the mouse of a client. A client sends which key was pressed, by the number that it has on a PC keyboard, and not which
        character that is: this finds it, as on a US keyboard, like the kernel does.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RdpPacket.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INPUT_EVENTS	256		//More than that wait are left out.

#define INPUT_KEY		1
#define INPUT_MOUSE		2

typedef struct _tag_Input_Event {
	uint uType;				//INPUT_*
	char cCharacter;		//INPUT_KEY: also '\r', '\b' and 27 for Escape. Keys without a character are left out.
	int iX;					//INPUT_MOUSE
	int iY;
	bool bLeft;				//The left button was pressed now.
} INPUTEVENT;

class RdpInput {
public:
	RdpInput(void);

	void ReadFast(RdpReader *pIn, byte uFirst);	//A fast packet.
	void ReadNormal(RdpReader *pIn);			//The same as a normal message, "Input Event PDU". From the number of events.

	bool Next(INPUTEVENT *pOut);				//False if there is none.

private:
	void Key(uint uCode, bool bReleased, bool bExtended);
	void Character(uint uCharacter);
	void Mouse(uint uFlags, uint uX, uint uY);
	void Lights(uint uFlags);
	void Add(const INPUTEVENT *pEvent);

	bool bLeftShift;
	bool bRightShift;
	bool bCapsLock;
	bool bControl;			//Ctrl or Alt: no text then.
	INPUTEVENT Events[INPUT_EVENTS];
	uint uFirst;
	uint uCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

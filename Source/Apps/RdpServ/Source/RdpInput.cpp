////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPINPUT_CPP_
#define _RDPSERV_RDPINPUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpInput.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RdpInput.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What a fast packet can have, in the high three bits of the first byte of each event.
#define FAST_KEY			0
#define FAST_MOUSE			1
#define FAST_MOUSE_EXTRA	2		//More buttons.
#define FAST_LOCKS			3
#define FAST_UNICODE		4
#define FAST_TIME			6
#define FAST_RELEASED		0x01
#define FAST_EXTENDED		0x02
#define FAST_PAUSE			0x04

//And a normal one.
#define EVENT_LOCKS		0
#define EVENT_KEY			4
#define EVENT_UNICODE		5
#define EVENT_MOUSE			0x8001
#define EVENT_EXTENDED		0x0100
#define EVENT_PAUSE			0x0200
#define EVENT_RELEASED		0x8000

#define MOUSE_PRESSED		0x8000
#define MOUSE_LEFT			0x1000
#define MOUSE_RIGHT			0x2000
#define MOUSE_MIDDLE		0x4000
#define MOUSE_WHEEL			0x0200	//The wheels have no position.
#define MOUSE_WHEEL_SIDE	0x0400
#define MOUSE_ROTATION		0x01FF
#define WHEEL_STEP			120
#define LOCK_NUM			0x02
#define LOCK_CAPS			0x04

#define CODE_CONTROL		0x1D
#define CODE_LEFT_SHIFT		0x2A
#define CODE_RIGHT_SHIFT	0x36
#define CODE_ALT			0x38
#define CODE_CAPS_LOCK		0x3A
#define CODE_NUM_LOCK		0x45
#define CODE_COUNT			0x80
#define CODE_ENTER			0x1C
#define CODE_SLASH			0x35

//The characters of the keys 0 to 57, without and with Shift. A space is a key without one, but for the last.
static const char gKeys[] =   " \0331234567890-=\b\tqwertyuiop[]\r asdfghjkl;'` \\zxcvbnm,./ *  ";
static const char gShifted[] = " \033!@#$%^&*()_+\b\tQWERTYUIOP{}\r ASDFGHJKL:\"~ |ZXCVBNM<>? *  ";
#define CODE_SPACE			0x39
#define KEYPAD_FIRST		0x47
static const char gKeypad[] = "789-456+1230.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpInput::RdpInput(void)
{
	this->bLeftShift = false;
	this->bRightShift = false;
	this->uLocks = LOCK_NUM;
	this->bCapsLock = false;
	this->bControl = false;
	this->bPauseKey = false;
	this->uButtons = 0;
	this->iMouseX = 0;
	this->iMouseY = 0;
	this->iWheelRest = 0;
	this->uFirst = 0;
	this->uCount = 0;
}

void RdpInput::Add(const INPUTEVENT *pEvent)
{
	//Movements in a row become one.
	INPUTEVENT *pLast = this->uCount ? &this->Events[(this->uFirst + this->uCount - 1) % INPUT_EVENTS] : NULL;
	const SCREENINPUT *pNew = &pEvent->Input;
	if(pLast && pLast->Input.uType == SCREENINPUT_MOUSE && pNew->uType == SCREENINPUT_MOUSE && pLast->Input.uButtons == pNew->uButtons
		&& !pNew->iWheel && !pLast->Input.iWheel)
	{
		pLast->Input.iX = pNew->iX;
		pLast->Input.iY = pNew->iY;
		return;
	}
	if(this->uCount == INPUT_EVENTS && (pNew->uType != SCREENINPUT_KEY || !pNew->bDown)) //Or the key would stay down.
	{
		this->uFirst = (this->uFirst + 1) % INPUT_EVENTS;
		this->uCount--;
	}
	if(this->uCount < INPUT_EVENTS)
	{
		this->Events[(this->uFirst + this->uCount++) % INPUT_EVENTS] = *pEvent;
	}
}

bool RdpInput::Next(INPUTEVENT *pOut)
{
	if(!this->uCount)
	{
		return false;
	}
	*pOut = this->Events[this->uFirst];
	this->uFirst = (this->uFirst + 1) % INPUT_EVENTS;
	this->uCount--;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpInput::Character(uint uCharacter)
{
	INPUTEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.Input.uType = SCREENINPUT_CHARACTER;
	Event.cCharacter = (uCharacter < 127) ? (char)uCharacter : '\0';
	Event.Input.uKey = Event.cCharacter;
	if(Event.cCharacter)
	{
		this->Add(&Event);
	}
}

//What a key types, 0 for nothing. Shift and the others are known already.
char RdpInput::CharacterOf(uint uCode, bool bExtended) const
{
	if(this->bControl || (bExtended && uCode != CODE_ENTER && uCode != CODE_SLASH))
	{
		return '\0';
	}
	if(uCode == CODE_SPACE)
	{
		return ' ';
	}
	if(uCode >= KEYPAD_FIRST && uCode < KEYPAD_FIRST + sizeof(gKeypad) - 1)
	{
		return gKeypad[uCode - KEYPAD_FIRST];
	}
	if(uCode > CODE_SPACE)
	{
		return '\0';
	}
	const bool bShift = this->bLeftShift || this->bRightShift;
	const bool bLetter = gKeys[uCode] >= 'a' && gKeys[uCode] <= 'z';
	const char cCharacter = ((bShift != (bLetter && this->bCapsLock)) && !bExtended) ? gShifted[uCode] : gKeys[uCode];
	return (cCharacter == ' ') ? '\0' : cCharacter;
}

void RdpInput::Key(uint uCode, bool bReleased, bool bExtended, bool bPause)
{
	if(this->bPauseKey || bPause)
	{
		this->bPauseKey = bPause; //It comes as two keys, which are others alone. TediOS does not have it.
		return;
	}
	if(uCode == 0 || uCode >= CODE_COUNT)
	{
		return;
	}
	if(uCode == CODE_LEFT_SHIFT || uCode == CODE_RIGHT_SHIFT)
	{
		if(bExtended)
		{
			return; //Those come with the arrows, and are no Shift.
		}
		bool *pShift = (uCode == CODE_LEFT_SHIFT) ? &this->bLeftShift : &this->bRightShift;
		*pShift = !bReleased;
	}
	else if(uCode == CODE_CONTROL || uCode == CODE_ALT)
	{
		this->bControl = !bReleased;
	}
	else if(uCode == CODE_CAPS_LOCK && !bReleased)
	{
		this->bCapsLock = !this->bCapsLock;
		this->uLocks ^= LOCK_CAPS;
	}
	else if(uCode == CODE_NUM_LOCK && !bExtended && !bReleased)
	{
		this->uLocks ^= LOCK_NUM;
	}

	INPUTEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.Input.uType = SCREENINPUT_KEY;
	Event.Input.uKey = (bExtended && uCode != CODE_ENTER) ? uCode + KEY_EXTENDED : uCode; //The Enter of the numeric keypad is the same.
	Event.Input.bDown = !bReleased;
	Event.cCharacter = bReleased ? '\0' : this->CharacterOf(uCode, bExtended);
	this->Add(&Event);
}

void RdpInput::Mouse(uint uFlags, uint uX, uint uY)
{
	INPUTEVENT Event;
	memset(&Event, 0, sizeof(Event));
	if(uFlags & MOUSE_WHEEL_SIDE)
	{
		return;
	}
	if(uFlags & MOUSE_WHEEL)
	{
		const int iRotation = (int)(uFlags & MOUSE_ROTATION);
		this->iWheelRest -= (iRotation & 0x100) ? iRotation - 0x200 : iRotation; //Up is positive for the client.
		Event.Input.iWheel = this->iWheelRest / WHEEL_STEP;
		this->iWheelRest %= WHEEL_STEP;
		if(!Event.Input.iWheel)
		{
			return;
		}
	}
	else{
		this->iMouseX = uX;
		this->iMouseY = uY;
		const uint uChanged = ((uFlags & MOUSE_LEFT) ? MOUSEBUTTON_LEFT : 0) | ((uFlags & MOUSE_RIGHT) ? MOUSEBUTTON_RIGHT : 0)
			| ((uFlags & MOUSE_MIDDLE) ? MOUSEBUTTON_MIDDLE : 0);
		this->uButtons = (uFlags & MOUSE_PRESSED) ? this->uButtons | uChanged : this->uButtons & ~uChanged;
		Event.bClick = (uFlags & MOUSE_PRESSED) && (uFlags & MOUSE_LEFT);
	}
	Event.Input.uType = SCREENINPUT_MOUSE;
	Event.Input.iX = this->iMouseX;
	Event.Input.iY = this->iMouseY;
	Event.Input.uButtons = this->uButtons;
	this->Add(&Event);
}

//The client says this when its window is activated: which locks are on, and that no key is held down.
void RdpInput::Locks(uint uFlags)
{
	INPUTEVENT Event;
	this->uLocks = uFlags;
	this->bCapsLock = (uFlags & LOCK_CAPS) != 0;
	this->bLeftShift = false;
	this->bRightShift = false;
	this->bControl = false;
	this->bPauseKey = false;
	this->uButtons = 0;
	memset(&Event, 0, sizeof(Event));
	Event.Input.uType = SCREENINPUT_LOCKS;
	Event.Input.uKey = ((uFlags & LOCK_NUM) ? SCREENLOCK_NUM : 0) | (this->bCapsLock ? SCREENLOCK_CAPS : 0);
	this->Add(&Event);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RdpInput::ReadFast(RdpReader *pIn, byte uFirstByte)
{
	uint uEvents = (uFirstByte >> 2) & 15;
	uEvents = uEvents ? uEvents : pIn->Byte();
	for(uint uEvent = 0; uEvent < uEvents && pIn->Left(); uEvent++)
	{
		const uint uHeader = pIn->Byte();
		const uint uFlags = uHeader & 31;
		const uint uKind = uHeader >> 5;
		if(uKind == FAST_KEY)
		{
			this->Key(pIn->Byte(), (uFlags & FAST_RELEASED) != 0, (uFlags & FAST_EXTENDED) != 0, (uFlags & FAST_PAUSE) != 0);
		}
		else if(uKind == FAST_MOUSE)
		{
			const uint uMouse = pIn->Word();
			const uint uX = pIn->Word();
			this->Mouse(uMouse, uX, pIn->Word());
		}
		else if(uKind == FAST_LOCKS)
		{
			this->Locks(uFlags);
		}
		else if(uKind == FAST_UNICODE)
		{
			const uint uCharacter = pIn->Word();
			this->Character((uFlags & FAST_RELEASED) ? 0 : uCharacter);
		}
		else if(uKind == FAST_MOUSE_EXTRA)
		{
			pIn->Skip(6);
		}
		else if(uKind == FAST_TIME)
		{
			pIn->Skip(4);
		}
		else{
			return; //How long it is, is not known.
		}
	}
}

void RdpInput::ReadNormal(RdpReader *pIn)
{
	const uint uEvents = pIn->Word();
	pIn->Skip(2);
	for(uint uEvent = 0; uEvent < uEvents && pIn->Left(); uEvent++)
	{
		pIn->Skip(4);
		const uint uKind = pIn->Word();
		const uint uFlags = pIn->Word();
		const uint uCode = pIn->Word();
		const uint uMore = pIn->Word();
		if(uKind == EVENT_KEY)
		{
			this->Key(uCode, (uFlags & EVENT_RELEASED) != 0, (uFlags & EVENT_EXTENDED) != 0, (uFlags & EVENT_PAUSE) != 0);
		}
		else if(uKind == EVENT_UNICODE)
		{
			this->Character((uFlags & EVENT_RELEASED) ? 0 : uCode);
		}
		else if(uKind == EVENT_MOUSE)
		{
			this->Mouse(uFlags, uCode, uMore);
		}
		else if(uKind == EVENT_LOCKS)
		{
			this->Locks(uCode); //Two bytes of nothing are before the flags.
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

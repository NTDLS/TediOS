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
#define FAST_LIGHTS			3
#define FAST_UNICODE		4
#define FAST_TIME			6
#define FAST_RELEASED		0x01
#define FAST_EXTENDED		0x02

//And a normal one.
#define EVENT_LIGHTS		0
#define EVENT_KEY			4
#define EVENT_UNICODE		5
#define EVENT_MOUSE			0x8001
#define EVENT_EXTENDED		0x0100
#define EVENT_RELEASED		0x8000

#define MOUSE_PRESSED		0x8000
#define MOUSE_LEFT			0x1000
#define MOUSE_WHEEL			0x0300	//The wheels have no position.
#define LIGHT_CAPS_LOCK		0x04

#define CODE_CONTROL		0x1D
#define CODE_LEFT_SHIFT		0x2A
#define CODE_RIGHT_SHIFT	0x36
#define CODE_ALT			0x38
#define CODE_CAPS_LOCK		0x3A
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
	this->bCapsLock = false;
	this->bControl = false;
	this->uFirst = 0;
	this->uCount = 0;
}

void RdpInput::Add(const INPUTEVENT *pEvent)
{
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
	Event.uType = INPUT_KEY;
	Event.cCharacter = (uCharacter < 127) ? (char)uCharacter : '\0';
	if(Event.cCharacter)
	{
		this->Add(&Event);
	}
}

void RdpInput::Key(uint uCode, bool bReleased, bool bExtended)
{
	if(uCode == CODE_LEFT_SHIFT || uCode == CODE_RIGHT_SHIFT)
	{
		if(!bExtended) //Those come with the arrows, and are no Shift.
		{
			bool *pShift = (uCode == CODE_LEFT_SHIFT) ? &this->bLeftShift : &this->bRightShift;
			*pShift = !bReleased;
		}
		return;
	}
	if(uCode == CODE_CONTROL || uCode == CODE_ALT)
	{
		this->bControl = !bReleased;
		return;
	}
	if(bReleased || (bExtended && uCode != CODE_ENTER && uCode != CODE_SLASH))
	{
		return;
	}
	if(uCode == CODE_CAPS_LOCK)
	{
		this->bCapsLock = !this->bCapsLock;
		return;
	}
	if(this->bControl)
	{
		return;
	}

	const bool bShift = this->bLeftShift || this->bRightShift;
	char cCharacter = '\0';
	if(uCode == CODE_SPACE)
	{
		cCharacter = ' ';
	}
	else if(uCode < CODE_SPACE)
	{
		cCharacter = gKeys[uCode];
		const bool bLetter = cCharacter >= 'a' && cCharacter <= 'z';
		cCharacter = ((bShift != (bLetter && this->bCapsLock)) && !bExtended) ? gShifted[uCode] : cCharacter;
		cCharacter = (cCharacter == ' ') ? '\0' : cCharacter;
	}
	else if(uCode >= KEYPAD_FIRST && uCode < KEYPAD_FIRST + sizeof(gKeypad) - 1)
	{
		cCharacter = gKeypad[uCode - KEYPAD_FIRST];
	}
	this->Character(cCharacter);
}

void RdpInput::Mouse(uint uFlags, uint uX, uint uY)
{
	if(uFlags & MOUSE_WHEEL)
	{
		return;
	}
	INPUTEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = INPUT_MOUSE;
	Event.iX = uX;
	Event.iY = uY;
	Event.bLeft = (uFlags & MOUSE_PRESSED) && (uFlags & MOUSE_LEFT);
	this->Add(&Event);
}

//The client says this when its window is activated: which locks are on, and that no key is held down.
void RdpInput::Lights(uint uFlags)
{
	this->bCapsLock = (uFlags & LIGHT_CAPS_LOCK) != 0;
	this->bLeftShift = false;
	this->bRightShift = false;
	this->bControl = false;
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
			this->Key(pIn->Byte(), (uFlags & FAST_RELEASED) != 0, (uFlags & FAST_EXTENDED) != 0);
		}
		else if(uKind == FAST_MOUSE)
		{
			const uint uMouse = pIn->Word();
			const uint uX = pIn->Word();
			this->Mouse(uMouse, uX, pIn->Word());
		}
		else if(uKind == FAST_LIGHTS)
		{
			this->Lights(uFlags);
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
			this->Key(uCode, (uFlags & EVENT_RELEASED) != 0, (uFlags & EVENT_EXTENDED) != 0);
		}
		else if(uKind == EVENT_UNICODE)
		{
			this->Character((uFlags & EVENT_RELEASED) ? 0 : uCode);
		}
		else if(uKind == EVENT_MOUSE)
		{
			this->Mouse(uFlags, uCode, uMore);
		}
		else if(uKind == EVENT_LIGHTS)
		{
			this->Lights(uCode); //Two bytes of nothing are before the flags.
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

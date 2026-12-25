////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_TERMINALKEYS_CPP_
#define _SSH_TERMINALKEYS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TerminalKeys.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "TerminalKeys.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ESCAPE			27
#define DELETE_CODE		127		//What most terminals send for Backspace.

//The keys of a US keyboard by their characters: a row starts at a key, the second text is with Shift.
static const struct {
	uint uFirstKey;
	const char *sPlain;
	const char *sShift;
} gRows[] = {
	{ 2, "1234567890-=", "!@#$%^&*()_+" },
	{ 16, "qwertyuiop[]", "QWERTYUIOP{}" },
	{ 30, "asdfghjkl;'`", "ASDFGHJKL:\"~" },
	{ 43, "\\zxcvbnm,./", "|ZXCVBNM<>?" }
};

//ESC [ number ~
static const struct {
	uint uNumber;
	ushort uKey;
} gNumbers[] = {
	{ 1, KEY_HOME }, { 2, KEY_INSERT }, { 3, KEY_DELETE }, { 4, KEY_END }, { 5, KEY_PAGEUP }, { 6, KEY_PAGEDOWN },
	{ 7, KEY_HOME }, { 8, KEY_END }, { 11, KEY_F1 }, { 12, KEY_F2 }, { 13, KEY_F3 }, { 14, KEY_F4 }, { 15, KEY_F5 },
	{ 17, KEY_F6 }, { 18, KEY_F7 }, { 19, KEY_F8 }, { 20, KEY_F9 }, { 21, KEY_F10 }, { 23, KEY_F11 }, { 24, KEY_F12 }
};

//ESC [ letter, or ESC O letter
static const struct {
	char cLetter;
	ushort uKey;
} gLetters[] = {
	{ 'A', KEY_ARROWUP }, { 'B', KEY_ARROWDOWN }, { 'C', KEY_ARROWRIGHT }, { 'D', KEY_ARROWLEFT }, { 'H', KEY_HOME },
	{ 'F', KEY_END }, { 'P', KEY_F1 }, { 'Q', KEY_F2 }, { 'R', KEY_F3 }, { 'S', KEY_F4 }, { 'M', KEY_RETURN }
};

const ushort gCodePage[256] = {
	0x0020, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,
	0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC,
	0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027, 0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
	0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
	0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
	0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
	0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
	0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x2302,
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
	0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
	0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
	0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ToUtf8(uint uCode, char *sOut)
{
	if(uCode < 0x80)
	{
		sOut[0] = (char)uCode;
		return 1;
	}
	if(uCode < 0x800)
	{
		sOut[0] = (char)(0xC0 | (uCode >> 6));
		sOut[1] = (char)(0x80 | (uCode & 0x3F));
		return 2;
	}
	sOut[0] = (char)(0xE0 | (uCode >> 12));
	sOut[1] = (char)(0x80 | ((uCode >> 6) & 0x3F));
	sOut[2] = (char)(0x80 | (uCode & 0x3F));
	return 3;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SetKey(KEYPRESS *pOut, uint uKey, uint uModifiers, uchar cCharacter)
{
	pOut->uKey = uKey;
	pOut->uModifiers = uModifiers;
	pOut->cCharacter = cCharacter;
}

//A character as Unicode: the key that types it. Those that no key has, like most of the world, only have their character.
bool TerminalKeys::Character(uint uCode, KEYPRESS *pOut)
{
	if(uCode == ' ')
	{
		SetKey(pOut, KEY_SPACE, 0, ' ');
		return true;
	}
	if(uCode < 0x80)
	{
		for(uint uRow = 0; uRow < sizeof(gRows) / sizeof(gRows[0]); uRow++)
		{
			for(uint uAt = 0; gRows[uRow].sPlain[uAt]; uAt++)
			{
				const bool bShift = gRows[uRow].sShift[uAt] == (char)uCode;
				if(bShift || gRows[uRow].sPlain[uAt] == (char)uCode)
				{
					SetKey(pOut, gRows[uRow].uFirstKey + uAt, bShift ? KEYMOD_SHIFT : 0, (uchar)uCode);
					return true;
				}
			}
		}
		return false;
	}
	for(uint uCharacter = 0x80; uCharacter < 256; uCharacter++)
	{
		if(gCodePage[uCharacter] == uCode)
		{
			SetKey(pOut, 0, 0, (uchar)uCharacter);
			return true;
		}
	}
	return false; //The screen does not have it.
}

//The bytes below the space: keys with their own, and the letters with Ctrl.
bool TerminalKeys::Control(byte uByte, KEYPRESS *pOut)
{
	switch(uByte)
	{
		case '\r':
		case '\n':
			SetKey(pOut, KEY_RETURN, 0, '\r');
			return true;
		case '\t':
			SetKey(pOut, KEY_TAB, 0, '\t');
			return true;
		case '\b':
		case DELETE_CODE:
			SetKey(pOut, KEY_BACKSPACE, 0, '\b');
			return true;
		case 0:
			SetKey(pOut, KEY_SPACE, KEYMOD_CTRL, 0);
			return true;
		default:
			if(uByte <= 26 && this->Character('a' + uByte - 1, pOut))
			{
				SetKey(pOut, pOut->uKey, KEYMOD_CTRL, 0);
				return true;
			}
			return false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A complete sequence of Text: ESC [ numbers letter, ESC O letter, or ESC and the character of a key with Alt.
bool TerminalKeys::Sequence(KEYPRESS *pOut)
{
	const char cLast = (char)this->Text[this->uLength - 1];
	if(this->Text[1] != '[' && this->Text[1] != 'O')
	{
		const byte uByte = this->Text[1];
		if(!((uByte < ' ' || uByte == DELETE_CODE) ? this->Control(uByte, pOut) : this->Character(uByte, pOut)))
		{
			return false;
		}
		SetKey(pOut, pOut->uKey, pOut->uModifiers | KEYMOD_ALT, 0);
		return true;
	}

	uint uNumbers[2] = { 0, 0 };
	uint uNumber = 0;
	for(uint uAt = 2; uAt < this->uLength - 1; uAt++)
	{
		const byte uByte = this->Text[uAt];
		if(uByte == ';')
		{
			uNumber++;
		}
		else if(uByte >= '0' && uByte <= '9' && uNumber < 2 && uNumbers[uNumber] < 1000)
		{
			uNumbers[uNumber] = uNumbers[uNumber] * 10 + uByte - '0';
		}
	}
	uint uModifiers = 0;
	if(uNumbers[1] > 1) //1 and then a bit for each.
	{
		uModifiers |= ((uNumbers[1] - 1) & 1) ? KEYMOD_SHIFT : 0;
		uModifiers |= ((uNumbers[1] - 1) & 2) ? KEYMOD_ALT : 0;
		uModifiers |= ((uNumbers[1] - 1) & 4) ? KEYMOD_CTRL : 0;
	}

	if(cLast == 'Z')
	{
		SetKey(pOut, KEY_TAB, KEYMOD_SHIFT, '\t');
		return true;
	}
	if(cLast == '~')
	{
		for(uint uAt = 0; uAt < sizeof(gNumbers) / sizeof(gNumbers[0]); uAt++)
		{
			if(gNumbers[uAt].uNumber == uNumbers[0])
			{
				SetKey(pOut, gNumbers[uAt].uKey, uModifiers, 0);
				return true;
			}
		}
		return false;
	}
	for(uint uAt = 0; uAt < sizeof(gLetters) / sizeof(gLetters[0]); uAt++)
	{
		if(gLetters[uAt].cLetter == cLast)
		{
			SetKey(pOut, gLetters[uAt].uKey, uModifiers, (gLetters[uAt].uKey == KEY_RETURN) ? '\r' : 0);
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TerminalKeys::Add(byte uByte, KEYPRESS *pOut)
{
	if(this->uLength == 0)
	{
		if(uByte >= ' ' && uByte < DELETE_CODE)
		{
			return this->Character(uByte, pOut);
		}
		if(uByte != ESCAPE && (uByte < ' ' || uByte == DELETE_CODE))
		{
			return this->Control(uByte, pOut);
		}
		if(uByte != ESCAPE && (uByte < 0xC2 || uByte > 0xEF))
		{
			return false; //Not the start of a character, or of one that the screen does not have.
		}
		this->Text[this->uLength++] = uByte;
		return false;
	}

	if(this->Text[0] != ESCAPE)
	{
		if((uByte & 0xC0) != 0x80)
		{
			this->uLength = 0; //The character before it was cut off.
			return this->Add(uByte, pOut);
		}
		this->Text[this->uLength++] = uByte;
		if(this->uLength < ((this->Text[0] >= 0xE0) ? 3u : 2u))
		{
			return false;
		}
		const uint uCode = (this->uLength == 2) ? ((this->Text[0] & 0x1F) << 6) | (uByte & 0x3F)
			: ((this->Text[0] & 0x0F) << 12) | ((this->Text[1] & 0x3F) << 6) | (uByte & 0x3F);
		this->uLength = 0;
		return this->Character(uCode, pOut);
	}

	if(this->uLength == 1 && uByte == ESCAPE)
	{
		SetKey(pOut, KEY_ESCAPE, 0, ESCAPE); //The first one was the key. The second can be the start of another.
		return true;
	}
	this->Text[this->uLength++] = uByte;
	const bool bLong = this->Text[1] == '[' || this->Text[1] == 'O';
	const bool bComplete = !bLong || (this->uLength > 2 && uByte >= '@' && uByte <= '~');
	if(!bComplete)
	{
		this->uLength = (this->uLength == KEYS_SEQUENCE) ? 0 : this->uLength; //No key is that long.
		return false;
	}
	const bool bKey = this->Sequence(pOut);
	this->uLength = 0;
	return bKey;
}

bool TerminalKeys::End(KEYPRESS *pOut)
{
	if(this->uLength != 1 || this->Text[0] != ESCAPE)
	{
		return false;
	}
	this->uLength = 0;
	SetKey(pOut, KEY_ESCAPE, 0, ESCAPE);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//ESC [ number ; modifiers letter, where 1 is no modifier. sprintf.H is not needed for that.
static uint WriteSequence(char *sOut, char cKind, uint uNumber, uint uModifiers, char cLetter)
{
	uint uLength = 0;
	sOut[uLength++] = ESCAPE;
	sOut[uLength++] = (uModifiers > 1) ? '[' : cKind;
	if(uModifiers > 1 && uNumber == 0)
	{
		uNumber = 1;
	}
	if(uNumber >= 10)
	{
		sOut[uLength++] = (char)('0' + uNumber / 10);
	}
	if(uNumber)
	{
		sOut[uLength++] = (char)('0' + uNumber % 10);
	}
	if(uModifiers > 1)
	{
		sOut[uLength++] = ';';
		sOut[uLength++] = (char)('0' + uModifiers);
	}
	sOut[uLength++] = cLetter;
	return uLength;
}

uint KeyToTerminal(const KEYPRESS *pKey, bool bApplication, char *sOut)
{
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bAlt = (pKey->uModifiers & KEYMOD_ALT) != 0;
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	const uint uModifiers = 1 + (bShift ? 1 : 0) + (bAlt ? 2 : 0) + (bCtrl ? 4 : 0);
	uint uLength = 0;
	if(bAlt)
	{
		sOut[uLength++] = ESCAPE; //For all that has a character. The others have it in their sequence.
	}
	switch(pKey->uKey)
	{
		case KEY_BACKSPACE:
			sOut[uLength++] = bCtrl ? '\b' : DELETE_CODE;
			return uLength;
		case KEY_TAB:
			if(bShift)
			{
				return WriteSequence(sOut, '[', 0, 1, 'Z');
			}
			sOut[uLength++] = '\t';
			return uLength;
		case KEY_ESCAPE:
			sOut[uLength++] = ESCAPE;
			return uLength;
		case KEY_RETURN:
			sOut[uLength++] = '\r';
			return uLength;
		case KEY_SPACE:
			sOut[uLength++] = bCtrl ? '\0' : ' ';
			return uLength;
	}
	for(uint uAt = 0; uAt < sizeof(gLetters) / sizeof(gLetters[0]); uAt++)
	{
		if(gLetters[uAt].uKey == pKey->uKey)
		{
			const bool bFunction = gLetters[uAt].cLetter >= 'P' && gLetters[uAt].cLetter <= 'S';
			return WriteSequence(sOut, (bFunction || bApplication) ? 'O' : '[', 0, uModifiers, gLetters[uAt].cLetter);
		}
	}
	for(uint uAt = 0; uAt < sizeof(gNumbers) / sizeof(gNumbers[0]); uAt++)
	{
		if(gNumbers[uAt].uKey == pKey->uKey)
		{
			return WriteSequence(sOut, '[', gNumbers[uAt].uNumber, uModifiers, '~');
		}
	}

	char cCharacter = pKey->cCharacter;
	if(!cCharacter || bCtrl || bAlt)
	{
		for(uint uRow = 0; uRow < sizeof(gRows) / sizeof(gRows[0]); uRow++) //Ctrl and Alt can leave the character out.
		{
			const uint uAt = pKey->uKey - gRows[uRow].uFirstKey;
			if(pKey->uKey >= gRows[uRow].uFirstKey && uAt < strlen(gRows[uRow].sPlain))
			{
				cCharacter = (bShift ? gRows[uRow].sShift : gRows[uRow].sPlain)[uAt];
				break;
			}
		}
		if(bCtrl && cCharacter && !(pKey->cCharacter && bAlt)) //With both and a character it is AltGr, which types one.
		{
			const char cUpper = (cCharacter >= 'a' && cCharacter <= 'z') ? cCharacter - 32 : cCharacter;
			if((cUpper >= '@' && cUpper <= '_') || cUpper == '/' || cUpper == '-')
			{
				sOut[uLength++] = (cUpper == '/' || cUpper == '-') ? 31 : (char)(cUpper & 31); //Ctrl+/ is Undo in many applications.
				return uLength;
			}
			return 0;
		}
		if(bCtrl && pKey->cCharacter && bAlt)
		{
			cCharacter = pKey->cCharacter;
			uLength = 0;
		}
	}
	if((uchar)cCharacter < ' ')
	{
		sOut[uLength] = cCharacter; //Like the Enter of the numeric keypad.
		return cCharacter ? uLength + 1 : 0;
	}
	return uLength + ToUtf8(gCodePage[(uchar)cCharacter], sOut + uLength);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

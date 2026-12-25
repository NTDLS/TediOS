////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_TERMINALKEYS_H_
#define _SSH_TERMINALKEYS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Turns what a terminal sends for its keys into the keys of TediOS. Most keys are their character, in UTF-8. The others are
        Escape and more characters, like ESC [ A for the arrow up, as xterm does it and all others after it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KEYS_SEQUENCE	32

class TerminalKeys {
public:
	TerminalKeys(void) { this->uLength = 0; }

	//Takes the next byte. True if a key is complete. CTRL+C is a KEY_C with KEYMOD_CTRL.
	bool Add(byte uByte, KEYPRESS *pOut);

	//After the last byte of what was sent together. An Escape that nothing came after is that key.
	bool End(KEYPRESS *pOut);

private:
	bool Control(byte uByte, KEYPRESS *pOut);
	bool Sequence(KEYPRESS *pOut);
	bool Character(uint uCode, KEYPRESS *pOut);

	byte Text[KEYS_SEQUENCE];	//Of a key that is not complete.
	uint uLength;
};

//The other way around: what a terminal sends for a key. At most KEYS_SEQUENCE bytes, 0 if it has none. bApplication is a mode that applications can set for
//	the arrows.
uint KeyToTerminal(const KEYPRESS *pKey, bool bApplication, char *sOut);

//The characters of the screen of TediOS, code page 437, as the numbers of Unicode.
extern const ushort gCodePage[256];

//Writes it as UTF-8. Returns the bytes, at most 3.
uint ToUtf8(uint uCode, char *sOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

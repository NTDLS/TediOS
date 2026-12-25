////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KEYBOARD_H_
#define _KEYBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Keyboard driver. The codes of the keys are in "Common/SysCall.H", see "LineEditor.h" for typing a line of text.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SOFT_BUFFER_SIZE 16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The keys that are never passed on, with those in "SysCall.H":
#define KEY_CAPSLOCK     58
#define KEY_NUMLOCK      69
#define KEY_SCROLLLOCK   70

#define KEY_NUMPAD_FIRST 71
#define KEY_NUMPAD_MINUS 74
#define KEY_NUMPAD_5     76
#define KEY_NUMPAD_PLUS  78
#define KEY_NUMPAD_LAST  83
#define KEY_NUMPAD_SLASH (53 + KEY_EXTENDED)

/*
 * Scan codes with a special meaning.
 */
#define SCAN_RELEASED	 0x80		/* bit: the key has been released */
#define SCAN_EXTENDED	 0xe0		/* the next byte is one of the keys that the first PC did not have */
#define SCAN_PAUSE	     0xe1		/* the next two bytes belong to the Pause key */

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Keyboard {
public:
	bool Initialize(void);

	//Only for the console in front, or the keys that its host sent for a hosted one, see Consoles.h. GetNextKey() waits for a key, it returns false if the end of the
	//	process stopped it. GetLastKey() returns false if no key has been pressed.
	bool GetNextKey(KEYPRESS *pKeyPress);
	bool GetLastKey(KEYPRESS *pKeyPress);
	bool TakeKey(KEYPRESS *pKeyPress);	//Like GetLastKey(), for whichever console is in front. For the desktops.
	void ClearKeys(void);
	void AddKey(const KEYPRESS *pKeyPress);	//As if it was pressed, for the console in front.

	bool HasKey(void) { return this->iCurrentChars > 0; }
	bool HasRoom(void) { return this->iCurrentChars < SOFT_BUFFER_SIZE; }	//The next key does not push the oldest one out.
	bool CanGetKey(void);			//GetLastKey() would return one: also on a hosted console, see Consoles.h.

	bool KillCommand(void);			//CTRL+C has been pressed on the console of the current process.
	bool KillCommand(bool bValue);	//Returns the previous value.
	ushort Modifiers(void) { return this->uModifiers | this->uRightModifiers; } //KEYMOD_* that are down now.

	//Does the current process get the keys? Its console is in front, or on a desktop, the active form is its own.
	bool IsMine(void);

	//The keys that are down now. False, and no keys, if the current process does not have the keyboard.
	bool GetState(KEYSTATE *pOut);

	void Pause(void);
	void Pause(const char *sText);

	void HandleScanCode(byte uScanCode); //Called by the interrupt, for every byte from the keyboard. With gInputLock.
	void HandleKeyChange(ushort uKey, bool bDown);	//The same for a keyboard that sends keys, also when one repeats. With gInputLock.
	void HandleCharacter(uchar cCharacter);			//For text that arrives without keys: as if someone typed it. With gInputLock.
	void SetLocks(bool bNum, bool bCaps);			//Num Lock and Caps Lock, as another system has them. With gInputLock.
	bool TakeDump(void);				//Was Scroll Lock pressed since the last time? With gInputLock.

private:
	void HandleKey(ushort uKey);
	void StoreKey(const KEYPRESS *pKeyPress);	//With gInputLock.
	bool HandleModifier(ushort uKey, bool bDown);
	void HandleWindowsKey(bool bDown, bool bRepeated);
	uchar GetCharacter(ushort uKey);
	bool UpdateLEDs(void);

	KEYPRESS KeyPress[SOFT_BUFFER_SIZE]; //Keys that have not been read yet.
	volatile ushort iCurrentChars;
	bool bDump;

	ushort uModifiers;		//KEYMOD_* that are down.
	ushort uRightModifiers;	//The same for the keys on the right, both can be down at the same time.
	KEYSTATE State;			//The keys that are down, changed by the interrupt.
	bool bExtended;			//The next byte is the rest of a key that starts with SCAN_EXTENDED.
	byte uSkip;				//Number of bytes to ignore.
	bool bWindowsAlone;		//A Windows key is down, and no other key was pressed since.


	bool bCapsLock;
	bool bScrollLock;
	bool bNumLock;
};

extern Keyboard *KBD;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

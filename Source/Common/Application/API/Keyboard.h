////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_KEYBOARD_H_
#define _API_KEYBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The keyboard.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KEYBOARD_LINE_SIZE	1536		//Including the terminating null.

namespace Keyboard {
	char *GetText(char *sOutBuf, int iMaxSize, int *iOutSize); //Returns NULL if CTRL+C cancelled it, or Ctrl+Z ended the input. With an input, see HasPipeInput(): its next line, NULL at the end.
	//The same for a line of any length, for free(). One that is typed has at most KEYBOARD_LINE_SIZE characters: it has to fit on the screen.
	//	pOutLength can be NULL. Also NULL if there is not enough memory.
	//	pComplete is called when Tab is pressed, with the line and the position of the cursor in it. It can change both, and returns if it did. The line
	//	keeps room for uMaxSize characters with the null. bBack: it was Shift+Tab.
	typedef bool (*COMPLETEPROC)(void *pUserData, char *sLine, uint uMaxSize, int *pPosition, bool bBack);
	char *GetLine(uint *pOutLength = NULL, COMPLETEPROC pComplete = NULL, void *pUserData = NULL);
	void Pause(const char *sText);
	char GetKey(void);				//Waits for a key. Returns 0 for a key without a character, like the arrows.
	void GetKey(KEYPRESS *pOut);	//Waits for a key. Also has the arrows, function keys, Shift, Ctrl and Alt.
	bool TryGetKey(KEYPRESS *pOut);	//The same, but returns false if no key has been pressed.
	char GetAnswer(const char *sKeys);	//Waits for one of these capital letters, like "YN", and displays it. 0 if CTRL+C cancelled it.
	//The keys that are down now, for games. False, and no keys, if another application has the keyboard. A key that was pressed and
	//	released in between is missing: use KEYPRESSes for what must never be missed.
	bool GetState(KEYSTATE *pOut);
	inline bool IsDown(const KEYSTATE *pState, uint uKey) { return (pState->uDown[(uKey & 0xFF) / 32] >> (uKey % 32)) & 1; }

	bool KillCommand(void);			//CTRL+C has been pressed.
	bool KillCommand(bool bValue);	//Returns the previous value.
	//With true, CTRL+C is a KEY_C with KEYMOD_CTRL like all other keys, and KillCommand() stays false: for an application that passes the keys on,
	//	like Ssh. Returns the previous value.
	bool SetBreakAsKey(bool bKey);
};


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

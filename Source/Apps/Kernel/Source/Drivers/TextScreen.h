////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXTSCREEN_H_
#define _TEXTSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Text on a screen that has no text mode, as with UEFI: this draws the characters. A TextConsole that is on the screen then keeps its text in memory,
        and calls Changed() after everything that it writes.

    While the kernel starts, and on the blue screen, that draws at once. After that a thread does it: an application can write many lines before
        the monitor displays one picture. Only the characters that are not on the screen yet are drawn.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Text_Picture { //What has to be on the screen.
	const ushort *pText;	//Each with the character in the lower half, and its colors in the upper half.
	uint uCursor;			//Which character has the cursor.
	uint uCursorTop;		//The lines of it that are the cursor, from 0 to 15. None if the first one is above that.
	uint uCursorBottom;
} TEXTPICTURE;

namespace TextScreen {
	bool Initialize(void);	//False if the screen has a text mode, or there is no screen.
	bool IsUsed(void);
	uint Width(void);		//In characters.
	uint Height(void);

	bool StartDrawing(void);	//Starts the thread. Before that, and after StopDrawing(), Changed() draws at once.
	void StopDrawing(void);		//For the last text, when no thread will run anymore.

	void Changed(const TEXTPICTURE *pPicture);	//With the lock of the console.
	void Draw(const TEXTPICTURE *pPicture);
	void Clear(void);		//Makes all of it black, also what graphics has left. With gDisplayLock.
	const byte *Font(void);	//GRAPHICS_FONT_BYTES in size.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

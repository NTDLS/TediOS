////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXTSCREEN_H_
#define _TEXTSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What full screen applications in text mode have in common, in the style of the tools of MS-DOS: a background with a title, a row of
        buttons, boxes and a progress bar. Make a class of it, see ScanDisk and Defrag.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXTSCREEN_MAX_BUTTONS	5
#define TEXTSCREEN_LEFT			4		//Where lines start.
#define TEXTSCREEN_BOX_WIDTH	64

//Instead of the index of a button.
#define NO_BUTTON		0xFFFFFFFFu
#define BUTTON_CANCEL	0xFFFFFFFEu	//Escape or CTRL+C.

//Characters of code page 437, for lines and bars.
#define CHAR_LINE		196
#define CHAR_VERTICAL	179
#define CHAR_TOP_LEFT	218
#define CHAR_TOP_RIGHT	191
#define CHAR_BOT_LEFT	192
#define CHAR_BOT_RIGHT	217
#define CHAR_BAR		219
#define CHAR_BAR_EMPTY	176

class TextScreen {
protected:
	TextScreen(void);

	void DrawBackground(const char *sTitle);
	void DrawText(ushort uY, uchar uColor, const char *sText);	//Replaces a whole line.
	void DrawProgress(uint uPercent);

	//Draws a box with two texts, the second can be NULL, and waits for a button. These are below it, or in the box itself.
	uint ShowBox(const char *sTitle, const char *sText, const char *sMore, bool bButtonsInBox = false);
	//Draws a box with a text and a list to choose from: the arrow keys move, Enter chooses, Escape or CTRL+C cancels. Returns the
	//	index of the item or BUTTON_CANCEL. uFirst is the item that is chosen first. The lines of an item are at most BOX_WIDTH - 8.
	uint ShowList(const char *sTitle, const char *sText, const char * const *sItems, uint uCount, uint uFirst = 0);
	static void DrawFrame(uint uX, uint uY, uint uFrameWidth, uint uFrameHeight, const char *sTitle);	//In the current color.

	//The text of a button is not copied. Its first letter also chooses it.
	void ClearButtons(void);
	void AddButton(const char *sText);	//The first one is selected.
	void DrawButtons(void);

	//These return the index of a button, BUTTON_CANCEL or NO_BUTTON.
	uint HandleKey(const KEYPRESS *pKey);
	uint WaitForButton(void);
	bool WaitForKey(KEYPRESS *pOut);	//False if CTRL+C came.

	//Takes the next line of at most uMax characters from a text. sLine must have room for one more.
	static uint CutLine(const char **sText, uint uMax, char *sLine);

	ushort uWidth;
	ushort uHeight;

	const char *sButtons[TEXTSCREEN_MAX_BUTTONS];
	uint uButtons;
	uint uSelected;

private:
	bool bButtonsInBox;
	uint uBoxButtonsY;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

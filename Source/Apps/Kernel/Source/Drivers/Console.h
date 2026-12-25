////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CONSOLE_H_
#define _CONSOLE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A text screen. Every virtual console has one (see Consoles.h), and the one in front is on the screen. The others write
        to their own copy of the screen in memory, and so does the one in front while it is in graphics mode.

    "Console" is the text screen of the current process, like the class that processes have in "Common/Application/API.h".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../Core/Locks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define	VGA_MISC_READ	0x3CC
#define	VGA_COLOR_TEXT	0xB8000u	//Address of the text on a color screen.
#define TEXT_MAX_CELLS	CONSOLE_MAX_CELLS	//The largest text mode that is supported, in characters.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Console_XY {
    ushort iX;
    ushort iY;
} CONSOLEXY, *LPCONSOLEXY;

struct _tag_Virtual_Console;

//Threads of several processes can use the same console, and others on other CPUs their own. Each has a mutex (Lock), which every function takes that
//	changes or copies the text. For the order of the locks, see Locks.h: code with this one must not take gDisplayLock.
class TextConsole {
public:
	bool Initialize(uint uIndex);					//The first one: finds out what the BIOS or the loader has set up. It is on the screen.
	void InitializeLike(uint uIndex, const TextConsole *pFirst); //The others, the same size, not on the screen.
	//Another size than the screen, for a hosted console. Clears it. False if that is too large. From then on it is never on the screen: Attach()
	//	does nothing.
	bool SetSize(uint uWidth, uint uHeight);
	void UseScreenSize(void);						//The size of the screen again, for the blue screen.

	void PutCh(uchar c, bool bScroll = true);
	void PutS(const char *sText);
	void Clear(void);
	void DrawHRule(void); //Draws a line across the screen at the current line.

	void SetColor(uchar uForeColor, uchar uBackColor);
	void SetAttributes(ushort uAttributes); //Both colors in one value.

	void GetXY(CONSOLEXY *xy);
	uint GetScrollCount(void) { return this->uScrollCount; }	//Lines that scrolled off since the start, to find a position again.
	void GetXY(ushort *uX, ushort *uY);
	void GotoXY(CONSOLEXY xy);
	void GotoXY(ushort uX, ushort uY);
	void MoveCursorBack(void);
	void MoveCursorForward(void);

	void ShowCursor(void);
	void HideCursor(void);
	void SetCursorSize(ushort uTop, ushort uBottom);
	bool IsCursorShown(void) { return this->uCursorTop <= this->uCursorBottom && this->uCursorTop < 16; }

	//Copy the visible page to or from a buffer.
	bool ReadPage(void *pOut, uint uBytes);
	bool WritePage(const void *pIn, uint uBytes);
	void GetInfo(SYSSCREENINFO *pOut);

	//Puts it on the screen, or takes it off: then all text goes to its copy in memory. The screen must be in text mode
	//	to attach.
	void Attach(void);
	void Detach(void);
	bool IsAttached(void) { return this->bAttached; }

	//For a hosted console, see Consoles.h: keeps the lines that scroll off the screen, and tells its host about changes.
	void StartHosting(struct _tag_Virtual_Console *pConsole);	//The console that this is the text of.
	void EndHosting(void);
	void GetHostInfo(SYSCONSOLEINFO *pOut);	//Only the fields about the text. The next change is told again.
	bool ReadLines(uint uLine, uint uCount, ushort *pOut);
	bool HasChanged(void) { return this->bChangeTold; }	//Since GetHostInfo().
	void Changed(void);						//Tells the host, once until it asked for the info.
	ushort GetTextMode(void) { return this->uTextMode; } //For the BIOS.
	void DrawScreen(void);					//For a screen without text mode, see TextScreen.h: what is not on it yet. Nothing if this console is not in front.

private:
	void Scroll(void);
	void UpdateCursor(void);
	void ScreenChanged(void);	//For a screen without text mode.
	void GetPicture(struct _tag_Text_Picture *pOut);
	void Log(uchar c);		//To the serial log.
	void Draw(uchar c, bool bScroll);

	MUTEX Lock;
	struct _tag_Virtual_Console *pHosted;	//While it is hosted, else NULL.

	ushort *pText;			//The video memory while attached, otherwise Buffer. Always Buffer if the screen has no text mode.
	bool bAttached;
	bool bHoldDrawing;		//More text comes at once.
	uint uIndex;			//Of the console, 0 for the shell, see Consoles.h.
	uint uPageBytes;

	ushort uWidth;			//Number of text columns.
	ushort uHeight;			//Number of text lines.
	ushort uAttributes;
	ushort uScreenWidth;	//Those of the screen while SetSize() has set others, else 0.
	ushort uScreenHeight;
	ushort uTextMode;		//BIOS number of the text mode.

	ushort uCRTCAddress;
	ushort uCursorTop;
	ushort uCursorBottom;

	int iX;
	int iY;

	volatile bool bChangeTold;
	ushort *pHistory;		//The last CONSOLE_HISTORY_LINES that scrolled off, in a circle. NULL without memory.
	uint uScrolled;			//Number of lines that scrolled off.
	uint uScrollCount;		//The same, but also counted without history, and never reset.
	uint uFirstLine;		//The oldest one that is kept.

	ushort Buffer[TEXT_MAX_CELLS];
};

TextConsole *CurrentTextConsole(void); //See Consoles.cpp.
#define Console (CurrentTextConsole())

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

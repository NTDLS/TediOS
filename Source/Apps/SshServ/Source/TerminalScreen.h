////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_TERMINALSCREEN_H_
#define _SSHSERV_TERMINALSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays a hosted console (see HostedConsole.h) on a terminal somewhere else. An application of TediOS does not print sequences for a
        terminal, it changes characters and colors on its screen. This keeps what the terminal displays, compares it with the
        screen, and makes the text that changes the one into the other, with the sequences of xterm (ECMA-48).

    Lines that scroll off the screen are written before they do, so that the terminal can scroll back to them. A terminal with
        more lines than the screen also displays those before it, and one with less displays the part with the cursor.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TERMINAL_MIN_COLUMNS	10
#define TERMINAL_MIN_ROWS		2
#define TERMINAL_MAX_COLUMNS	500
#define TERMINAL_MAX_ROWS		200
#define TERMINAL_PIECE			8192	//Of the output.

//Gets the output, in pieces.
class TerminalOutput {
public:
	virtual ~TerminalOutput(void) {}
	virtual bool SendOutput(const char *pText, uint uBytes) = 0;	//False if there is nobody any more.
};

class TerminalScreen {
public:
	TerminalScreen(TerminalOutput *pOutput);
	~TerminalScreen(void);

	//The size of the terminal, at the start and when it changes. Everything is drawn again after it. False without memory.
	bool SetSize(uint uColumns, uint uRows);

	//Draws what changed on the console of this process. False if the output can not be sent any more. bAgain if there is more.
	bool Update(uint uProcessId, const SYSCONSOLEINFO *pInfo, bool *pAgain);

	//The process exited: the colors of the terminal itself again, below the text.
	bool End(void);

private:
	uint FindTop(const SYSCONSOLEINFO *pInfo);
	void DrawRow(uint uRow, const ushort *pCells, uint uWidth);
	void ScrollUp(void);
	void PlaceCursor(const SYSCONSOLEINFO *pInfo);

	void MoveTo(uint uColumn, uint uRow);
	void SetColors(uint uColors);
	void Put(uint uCharacter);						//At the cursor, which moves on.
	void Write(const char *pText, uint uBytes);
	void Write(const char *sText) { this->Write(sText, strlen(sText)); }
	bool Flush(void);

	TerminalOutput *pOutput;
	char Piece[TERMINAL_PIECE];
	uint uPiece;
	bool bFailed;

	uint uColumns;
	uint uRows;
	ushort *pShown;				//What the terminal displays, uRows lines of uColumns characters with their colors.
	bool bDrawAll;
	uint uTop;					//The line at its top, as the console counts them.

	uint uCursorX;				//Where the cursor of the terminal is. TERMINAL_UNKNOWN after the last column of a line.
	uint uCursorY;
	bool bCursorShown;
	uint uColors;				//That it writes with now.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

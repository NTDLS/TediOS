////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_TERMINAL_H_
#define _SSH_TERMINAL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A terminal like xterm, on the text screen of the console: it carries out what the other system writes, with its escape sequences.

    The screen is kept here, and Flush() writes all of it to the console at once. The lines that go off its top are printed there, so that they are in
        the history of the console. The colors become the nearest of the 16 that there are, and characters those of the code page of the screen.

    A server sends questions too, like where the cursor is. The answers go to TerminalAnswers.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TERMINAL_TYPE		"xterm-256color"	//What the server gets as the name.
#define TERMINAL_NUMBERS	16					//Of one sequence.

class TerminalAnswers {
public:
	virtual ~TerminalAnswers(void) {}
	virtual void OnAnswer(const char *sText, uint uLength) = 0;
};

class Terminal {
public:
	Terminal(void);
	~Terminal(void);

	//Goes on where the console is. bLines: the text is that of a command, which only has "\n" between its lines. False without memory.
	bool Start(TerminalAnswers *pAnswers, bool bLines);
	void Write(const byte *pData, uint uBytes);
	void Flush(void);
	void End(void);				//The console is again as an application expects it, with the cursor after the text.

	uint Columns(void) const { return this->uColumns; }
	uint Rows(void) const { return this->uRows; }
	bool ApplicationKeys(void) const { return this->bApplicationKeys; }	//What the arrows send. Any thread.

private:
	struct POSITION {			//What ESC 7 keeps.
		uint uX, uY;
		bool bWrap;
		ushort uFore, uBack;
		uint uStyle;
		bool bLineCharacters[2];
		uint uCharacterSet;
		bool bOrigin;
	};

	void Reset(void);
	ushort Attributes(void) const;
	ushort *Line(uint uY) { return this->pCells + uY * this->uColumns; }
	void ClearCells(uint uFirst, uint uEnd);
	void ScrollUp(uint uTop, uint uCount, bool bHistory);
	void ScrollDown(uint uTop, uint uCount);
	void KeepLine(const ushort *pLine);
	void LineFeed(void);
	void GoTo(uint uX, uint uY);

	void Add(byte uByte);
	void PutCode(uint uCode);
	void PutCell(uchar cCharacter);
	void Control(byte uByte);
	void Escape(byte uByte);
	void Sequence(char cLast);
	void SetModes(bool bSet);
	void SetStyle(void);
	uint TakeColor(uint *pNumber);
	void UseOther(bool bOther);
	void Answer(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));
	uint Number(uint uIndex, uint uDefault) const;

	TerminalAnswers *pAnswers;
	uint uColumns;
	uint uRows;
	ushort uPlain;				//The colors that the console had.

	ushort *pCells;				//The screen that is displayed.
	ushort *pMain;				//The other one, while a full screen application has its own. NULL otherwise.
	ushort *pLines;				//Lines that went off the top, and are not in the history of the console yet.
	uint uLines;

	POSITION Now;
	POSITION Saved;
	POSITION MainPosition;		//Of pMain.
	uint uTop;					//The lines that scroll, uBottom is after the last one.
	uint uBottom;
	bool bAutoWrap;
	bool bInsert;
	bool bNewLine;				//"\n" also goes to the start of the line.
	bool bLines;
	bool bCursor;
	volatile bool bApplicationKeys;
	uchar cLast;				//For repeating it.

	//Of what is not complete yet:
	uint uState;				//STATE_*
	uint uCode;					//A character of UTF-8.
	uint uMore;					//The bytes that it still needs.
	uint uNumbers[TERMINAL_NUMBERS];
	uint uNumberCount;
	char cPrivate;				//The ? of ESC [ ? 25 h
	char cBetween;				//A character before the last one, like the space of ESC [ 2 SPACE q
	uint uSet;					//The character set that ESC ( or ESC ) selects.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

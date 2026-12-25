////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_TERMINAL_CPP_
#define _SSH_TERMINAL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Terminal.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Ssh/TerminalKeys.h"
#include "Terminal.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ESCAPE			27
#define TAB_SIZE		8
#define MAX_LINES		500		//That are kept until Flush().
#define NO_CODE			0xFFFD	//For a character that is not valid.
#define NO_COLOR		0xFF	//The one of the console.

#define STATE_TEXT		0
#define STATE_ESCAPE	1		//After ESC
#define STATE_NUMBERS	2		//After ESC [
#define STATE_SET		3		//After ESC ( or ESC )
#define STATE_STRING	4		//After ESC ], ESC P and others: until BEL or ESC \, and all of it is left out.
#define STATE_SKIP		5		//One more character that does not matter.
#define STATE_STRING_ESCAPE	6

#define STYLE_BOLD		0x01
#define STYLE_DIM		0x02
#define STYLE_REVERSE	0x04
#define STYLE_HIDDEN	0x08

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Colors:

//The 8 colors of a terminal have red as the lowest bit, and the screen has blue.
static const byte gOrder[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };

//What the 16 colors of the screen look like.
static const byte gScreenColors[16][3] = {
	{ 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0xAA }, { 0x00, 0xAA, 0x00 }, { 0x00, 0xAA, 0xAA },
	{ 0xAA, 0x00, 0x00 }, { 0xAA, 0x00, 0xAA }, { 0xAA, 0x55, 0x00 }, { 0xAA, 0xAA, 0xAA },
	{ 0x55, 0x55, 0x55 }, { 0x55, 0x55, 0xFF }, { 0x55, 0xFF, 0x55 }, { 0x55, 0xFF, 0xFF },
	{ 0xFF, 0x55, 0x55 }, { 0xFF, 0x55, 0xFF }, { 0xFF, 0xFF, 0x55 }, { 0xFF, 0xFF, 0xFF }
};

static uint NearestColor(uint uRed, uint uGreen, uint uBlue)
{
	uint uBest = 0;
	int iBest = 0x7FFFFFFF;
	for(uint uColor = 0; uColor < 16; uColor++)
	{
		const int iRed = (int)uRed - gScreenColors[uColor][0];
		const int iGreen = (int)uGreen - gScreenColors[uColor][1];
		const int iBlue = (int)uBlue - gScreenColors[uColor][2];
		const int iDistance = iRed * iRed * 3 + iGreen * iGreen * 4 + iBlue * iBlue * 2; //The eye sees green best.
		if(iDistance < iBest)
		{
			iBest = iDistance;
			uBest = uColor;
		}
	}
	return uBest;
}

//One of the 256 colors of xterm: 16, a cube with 6 steps for each of red, green and blue, and 24 grays.
static uint ColorOf(uint uIndex)
{
	if(uIndex < 16)
	{
		return gOrder[uIndex & 7] | (uIndex & 8);
	}
	if(uIndex >= 232)
	{
		const uint uGray = 8 + (uIndex - 232) * 10;
		return NearestColor(uGray, uGray, uGray);
	}
	const uint uCube = uIndex - 16;
	const uint uRed = uCube / 36, uGreen = uCube / 6 % 6, uBlue = uCube % 6;
	return NearestColor(uRed ? 55 + uRed * 40 : 0, uGreen ? 55 + uGreen * 40 : 0, uBlue ? 55 + uBlue * 40 : 0);
}

ushort Terminal::Attributes(void) const
{
	uint uFore = (this->Now.uFore == NO_COLOR) ? this->uPlain & 15 : this->Now.uFore;
	uint uBack = (this->Now.uBack == NO_COLOR) ? (this->uPlain >> 4) & 15 : this->Now.uBack;
	if((this->Now.uStyle & STYLE_BOLD) && uFore < 8)
	{
		uFore += 8;
	}
	if((this->Now.uStyle & STYLE_DIM) && uFore != uBack)
	{
		uFore = (uFore >= 8) ? uFore - 8 : 8;
	}
	if(this->Now.uStyle & STYLE_REVERSE)
	{
		const uint uSwap = uFore;
		uFore = uBack;
		uBack = uSwap;
	}
	if(this->Now.uStyle & STYLE_HIDDEN)
	{
		uFore = uBack;
	}
	return (ushort)((uFore | (uBack << 4)) << 8);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Characters:

//Characters that the screen does not have, but something like it. Each range has the text for its first ones, a space is one that there is nothing for.
static const struct {
	ushort uFirst;
	const char *sSame;
} gSimilar[] = {
	{ 0x2010, "------" }, { 0x2018, "''''\"\"\"\"" }, { 0x2026, "." }, { 0x2032, "'\"" }, { 0x2039, "<>" }, { 0x2212, "-" }, { 0x2044, "/" },
	{ 0x2713, "\xFB\xFB" }, { 0x2717, "xx" }, { 0x276F, ">" }, { 0x25CF, "\x07" }, { 0x25AA, "\xFE\xFE" }, { 0x25B6, "\x10\x10\x10" },
	{ 0x25C0, "\x11\x11\x11" }, { 0x25C6, "\x04\x04" }, { 0x2605, "**" }, { 0x2581, "____\xDC\xDC\xDC" }, { 0x2589, "\xDB\xDB\xDB" },
	{ 0x00A9, "c" }, { 0x00AE, "r" }, { 0x00B4, "'" }, { 0x00D7, "x" }, { 0x00D8, "O" }, { 0x00F8, "o" }, { 0x00C0, "AAAA" }, { 0x00C8, "E" },
	{ 0x00CA, "EEIIII" }, { 0x00D2, "OOOO" }, { 0x00D9, "UUU" }, { 0x00E3, "a" }, { 0x00F5, "o" }, { 0x20AC, "E" }, { 0x2122, "t" },
	//Lines: heavy, dashed and round ones as the light ones.
	{ 0x2501, "\xC4\xB3\xB3\xC4\xC4\xB3\xB3\xC4\xC4\xB3\xB3" }, { 0x250D, "\xDA\xDA\xDA" }, { 0x2511, "\xBF\xBF\xBF" }, { 0x2515, "\xC0\xC0\xC0" },
	{ 0x2519, "\xD9\xD9\xD9" }, { 0x251D, "\xC3\xC3\xC3\xC3\xC3\xC3\xC3" }, { 0x2525, "\xB4\xB4\xB4\xB4\xB4\xB4\xB4" },
	{ 0x252D, "\xC2\xC2\xC2\xC2\xC2\xC2\xC2" }, { 0x2535, "\xC1\xC1\xC1\xC1\xC1\xC1\xC1" },
	{ 0x253D, "\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC4\xC4\xB3\xB3" }, { 0x256D, "\xDA\xBF\xD9\xC0" },
	{ 0x2574, "\xC4\xB3\xC4\xB3\xC4\xB3\xC4\xB3\xC4\xB3\xC4\xB3" }
};

//What the letters from ` to ~ are after ESC ( 0: lines.
static const char gLineCharacters[] = "\x04\xB1\t\f\r\n\xF8\xF1\n\v\xD9\xBF\xDA\xC0\xC5\xC4\xC4\xC4\xC4_\xC3\xB4\xC1\xC2\xB3\xF3\xF2\xE3=\x9C\xFA";

static uchar CharacterOf(uint uCode)
{
	if(uCode >= ' ' && uCode < 127)
	{
		return (uchar)uCode;
	}
	for(uint uCharacter = 128; uCharacter < 256 + ' '; uCharacter++) //Those above first: the space is also in the first ones.
	{
		if(gCodePage[uCharacter % 256] == uCode)
		{
			return (uchar)uCharacter;
		}
	}
	for(uint uRange = 0; uRange < sizeof(gSimilar) / sizeof(gSimilar[0]); uRange++)
	{
		const uint uAt = uCode - gSimilar[uRange].uFirst;
		if(uCode >= gSimilar[uRange].uFirst && uAt < strlen(gSimilar[uRange].sSame))
		{
			return (uchar)gSimilar[uRange].sSame[uAt];
		}
	}
	return '?';
}

//Those that belong to the character before them.
static bool HasNoWidth(uint uCode)
{
	return (uCode >= 0x0300 && uCode <= 0x036F) || (uCode >= 0x200B && uCode <= 0x200F) || (uCode >= 0xFE00 && uCode <= 0xFE0F) || uCode == 0xFEFF
		|| (uCode >= 0x20D0 && uCode <= 0x20FF) || uCode == 0x2060 || (uCode >= 0x80 && uCode < 0xA0);
}

//Those of East Asia and the small pictures are two columns wide. An application counts on that.
static bool IsWide(uint uCode)
{
	return (uCode >= 0x1100 && uCode <= 0x115F) || (uCode >= 0x2E80 && uCode <= 0xA4CF) || (uCode >= 0xAC00 && uCode <= 0xD7A3)
		|| (uCode >= 0xF900 && uCode <= 0xFAFF) || (uCode >= 0xFE30 && uCode <= 0xFE6F) || (uCode >= 0xFF00 && uCode <= 0xFF60)
		|| (uCode >= 0xFFE0 && uCode <= 0xFFE6) || (uCode >= 0x1F300 && uCode <= 0x1F64F) || (uCode >= 0x1F680 && uCode <= 0x1F6FF)
		|| (uCode >= 0x1F900 && uCode <= 0x1F9FF) || (uCode >= 0x20000 && uCode <= 0x3FFFD);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Terminal::Terminal(void)
{
	this->pAnswers = NULL;
	this->uColumns = 0;
	this->uRows = 0;
	this->uPlain = 7;
	this->pCells = NULL;
	this->pMain = NULL;
	this->pLines = NULL;
	this->uLines = 0;
	this->bLines = false;
	this->Reset();
}

Terminal::~Terminal(void)
{
	free(this->pCells);
	free(this->pMain);
	free(this->pLines);
}

//All but the text on the screen.
void Terminal::Reset(void)
{
	memset(&this->Now, 0, sizeof(this->Now));
	this->Now.uFore = NO_COLOR;
	this->Now.uBack = NO_COLOR;
	this->Saved = this->Now;
	this->MainPosition = this->Now;
	this->uTop = 0;
	this->uBottom = this->uRows;
	this->bAutoWrap = true;
	this->bInsert = false;
	this->bNewLine = this->bLines;
	this->bCursor = true;
	this->bApplicationKeys = false;
	this->cLast = ' ';
	this->uState = STATE_TEXT;
	this->uCode = 0;
	this->uMore = 0;
	this->uNumberCount = 0;
	this->cPrivate = 0;
	this->cBetween = 0;
	this->uSet = 0;
}

bool Terminal::Start(TerminalAnswers *pAnswers, bool bLines)
{
	this->pAnswers = pAnswers;
	this->bLines = bLines;
	this->uPlain = Console::GetAttributes();
	SYSSCREENINFO Info;
	SysCall(SYS_SCREEN_GETINFO, (uintptr_t)&Info);
	const uint uCells = (uint)Info.uWidth * Info.uHeight;
	this->pCells = (ushort *)malloc(uCells * sizeof(ushort));
	this->pLines = (ushort *)malloc(MAX_LINES * Info.uWidth * sizeof(ushort));
	if(!this->pCells || !this->pLines || !SysCall(SYS_SCREEN_READ, (uintptr_t)this->pCells, uCells * sizeof(ushort)))
	{
		return false;
	}
	this->uColumns = Info.uWidth;
	this->uRows = Info.uHeight;
	this->Reset();
	this->GoTo(Info.uX, Info.uY);
	return true;
}

//Lines that went off the top are displayed first, a screen at a time, and scroll away there.
void Terminal::Flush(void)
{
	const uint uPage = this->uColumns * this->uRows;
	if(this->uLines)
	{
		ushort *pPage = (ushort *)malloc(uPage * sizeof(ushort));
		Console::SetAttributes(this->uPlain);
		for(uint uDone = 0; pPage && uDone < this->uLines; uDone += this->uRows)
		{
			const uint uLeft = this->uLines - uDone;
			const uint uPart = (uLeft < this->uRows) ? uLeft : this->uRows;
			memcpy(pPage, this->pLines + uDone * this->uColumns, uPart * this->uColumns * sizeof(ushort));
			memcpy(pPage + uPart * this->uColumns, this->pCells, (this->uRows - uPart) * this->uColumns * sizeof(ushort));
			SysCall(SYS_SCREEN_WRITE, (uintptr_t)pPage, uPage * sizeof(ushort));
			Console::GotoXY(0, this->uRows - 1);
			for(uint uLine = 0; uLine < uPart; uLine++)
			{
				Console::PutCh('\n');
			}
		}
		free(pPage);
		this->uLines = 0;
	}
	SysCall(SYS_SCREEN_WRITE, (uintptr_t)this->pCells, uPage * sizeof(ushort));
	Console::GotoXY(this->Now.uX, this->Now.uY);
	if(this->bCursor)
	{
		Console::ShowCursor();
	}
	else{
		Console::HideCursor();
	}
}

void Terminal::End(void)
{
	if(!this->pCells)
	{
		return;
	}
	this->UseOther(false);
	this->bCursor = true;
	this->Flush();
	Console::SetAttributes(this->uPlain);
	if(this->Now.uX > 0 || this->Now.bWrap)
	{
		printf("\n");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The screen:

//New space has the color of the background that is selected now, as in xterm.
void Terminal::ClearCells(uint uFirst, uint uEnd)
{
	POSITION Keep = this->Now;
	this->Now.uStyle = 0;
	const ushort uBlank = ' ' | this->Attributes();
	this->Now = Keep;
	for(uint uCell = uFirst; uCell < uEnd; uCell++)
	{
		this->pCells[uCell] = uBlank;
	}
}

void Terminal::KeepLine(const ushort *pLine)
{
	if(this->uLines == MAX_LINES)
	{
		this->Flush();
	}
	memcpy(this->pLines + this->uLines * this->uColumns, pLine, this->uColumns * sizeof(ushort));
	this->uLines++;
}

//The lines from uFrom to uBottom.
void Terminal::ScrollUp(uint uFrom, uint uCount, bool bHistory)
{
	const uint uHeight = this->uBottom - uFrom;
	uCount = (uCount < uHeight) ? uCount : uHeight;
	if(bHistory && uFrom == 0 && !this->pMain)
	{
		for(uint uLine = 0; uLine < uCount; uLine++)
		{
			this->KeepLine(this->Line(uLine));
		}
	}
	memmove(this->Line(uFrom), this->Line(uFrom + uCount), (uHeight - uCount) * this->uColumns * sizeof(ushort));
	this->ClearCells((this->uBottom - uCount) * this->uColumns, this->uBottom * this->uColumns);
}

void Terminal::ScrollDown(uint uFrom, uint uCount)
{
	const uint uHeight = this->uBottom - uFrom;
	uCount = (uCount < uHeight) ? uCount : uHeight;
	memmove(this->Line(uFrom + uCount), this->Line(uFrom), (uHeight - uCount) * this->uColumns * sizeof(ushort));
	this->ClearCells(uFrom * this->uColumns, (uFrom + uCount) * this->uColumns);
}

void Terminal::LineFeed(void)
{
	if(this->Now.uY + 1 == this->uBottom)
	{
		this->ScrollUp(this->uTop, 1, true);
	}
	else if(this->Now.uY + 1 < this->uRows)
	{
		this->Now.uY++;
	}
	this->Now.bWrap = false;
}

//Too large ones are the last ones.
void Terminal::GoTo(uint uX, uint uY)
{
	this->Now.uX = (uX < this->uColumns) ? uX : this->uColumns - 1;
	this->Now.uY = (uY < this->uRows) ? uY : this->uRows - 1;
	this->Now.bWrap = false;
}

//After the last column the cursor stays there, and only the next character goes to the next line.
void Terminal::PutCell(uchar cCharacter)
{
	if(this->Now.bWrap && this->bAutoWrap)
	{
		this->Now.uX = 0;
		this->LineFeed();
	}
	ushort *pCell = this->Line(this->Now.uY) + this->Now.uX;
	if(this->bInsert)
	{
		memmove(pCell + 1, pCell, (this->uColumns - this->Now.uX - 1) * sizeof(ushort));
	}
	*pCell = cCharacter | this->Attributes();
	if(this->Now.uX + 1 < this->uColumns)
	{
		this->Now.uX++;
	}
	else{
		this->Now.bWrap = true;
	}
}

void Terminal::PutCode(uint uCode)
{
	if(HasNoWidth(uCode))
	{
		return;
	}
	if(this->Now.bLineCharacters[this->Now.uCharacterSet] && uCode >= '`' && uCode <= '~')
	{
		this->cLast = (uchar)gLineCharacters[uCode - '`'];
	}
	else{
		this->cLast = CharacterOf(uCode);
	}
	if(IsWide(uCode))
	{
		if(this->Now.uX + 1 == this->uColumns && !this->Now.bWrap)
		{
			this->PutCell(' '); //Both halves are on the next line.
		}
		this->PutCell(this->cLast);
		this->cLast = ' ';
	}
	this->PutCell(this->cLast);
}

//The other screen has no history, and the first one comes back as it was.
void Terminal::UseOther(bool bOther)
{
	if(bOther == (this->pMain != NULL))
	{
		return;
	}
	const uint uCells = this->uColumns * this->uRows;
	if(bOther)
	{
		ushort *pNew = (ushort *)malloc(uCells * sizeof(ushort));
		if(!pNew)
		{
			return;
		}
		this->Flush(); //The history first.
		this->MainPosition = this->Now;
		this->pMain = this->pCells;
		this->pCells = pNew;
		this->ClearCells(0, uCells);
		return;
	}
	free(this->pCells);
	this->pCells = this->pMain;
	this->pMain = NULL;
	this->Now = this->MainPosition;
	this->uTop = 0;
	this->uBottom = this->uRows;
	this->GoTo(this->Now.uX, this->Now.uY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The sequences:

void Terminal::Write(const byte *pData, uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		this->Add(pData[uByte]);
	}
}

void Terminal::Answer(const char *sFormat, ...)
{
	char sText[64];
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, Arguments);
	va_end(Arguments);
	this->pAnswers->OnAnswer(sText, strlen(sText));
}

//A number that is missing or 0 has a default.
uint Terminal::Number(uint uIndex, uint uDefault) const
{
	return (uIndex < this->uNumberCount && this->uNumbers[uIndex]) ? this->uNumbers[uIndex] : uDefault;
}

void Terminal::Add(byte uByte)
{
	if(this->uState == STATE_STRING || this->uState == STATE_STRING_ESCAPE)
	{
		if(uByte == '\a' || uByte == 0x18 || (this->uState == STATE_STRING_ESCAPE && uByte == '\\'))
		{
			this->uState = STATE_TEXT;
		}
		else{
			this->uState = (uByte == ESCAPE) ? STATE_STRING_ESCAPE : STATE_STRING;
		}
		return;
	}
	if(uByte < ' ' || uByte == 127) //They also work in the middle of a sequence.
	{
		this->uMore = 0;
		this->Control(uByte);
		return;
	}
	switch(this->uState)
	{
		case STATE_TEXT:
			if(uByte < 0x80)
			{
				this->uMore = 0;
				this->PutCode(uByte);
			}
			else if((uByte & 0xC0) == 0x80)
			{
				if(this->uMore)
				{
					this->uCode = (this->uCode << 6) | (uByte & 0x3F);
					if(--this->uMore == 0)
					{
						this->PutCode(this->uCode);
					}
				}
				else{
					this->PutCode(NO_CODE);
				}
			}
			else{
				this->uMore = (uByte >= 0xF0) ? 3 : (uByte >= 0xE0) ? 2 : 1;
				this->uCode = uByte & (0x3F >> this->uMore);
			}
			break;
		case STATE_ESCAPE:
			this->uState = STATE_TEXT;
			this->Escape(uByte);
			break;
		case STATE_SET:
			this->Now.bLineCharacters[this->uSet] = uByte == '0';
			this->uState = STATE_TEXT;
			break;
		case STATE_SKIP:
			this->uState = STATE_TEXT;
			break;
		case STATE_NUMBERS:
			if(uByte >= '0' && uByte <= '9')
			{
				this->uNumberCount = this->uNumberCount ? this->uNumberCount : 1;
				uint *pNumber = &this->uNumbers[this->uNumberCount - 1];
				*pNumber = (*pNumber < 10000) ? *pNumber * 10 + uByte - '0' : *pNumber;
			}
			else if(uByte == ';' || uByte == ':')
			{
				this->uNumberCount = this->uNumberCount ? this->uNumberCount : 1;
				if(this->uNumberCount < TERMINAL_NUMBERS)
				{
					this->uNumbers[this->uNumberCount++] = 0;
				}
			}
			else if(uByte >= '<' && uByte <= '?')
			{
				this->cPrivate = (char)uByte;
			}
			else if(uByte < '0')
			{
				this->cBetween = (char)uByte;
			}
			else{
				this->uState = STATE_TEXT;
				if(uByte < 0x80)
				{
					this->Sequence((char)uByte);
				}
			}
			break;
	}
}

void Terminal::Control(byte uByte)
{
	switch(uByte)
	{
		case ESCAPE:
			this->uState = STATE_ESCAPE;
			break;
		case 0x18: //Cancels a sequence.
		case 0x1A:
			this->uState = STATE_TEXT;
			break;
		case '\r':
			this->Now.uX = 0;
			this->Now.bWrap = false;
			break;
		case '\n':
		case '\v':
		case '\f':
			if(this->bNewLine)
			{
				this->Now.uX = 0;
			}
			this->LineFeed();
			break;
		case '\b':
			this->Now.uX -= this->Now.uX ? 1 : 0;
			this->Now.bWrap = false;
			break;
		case '\t':
			this->GoTo((this->Now.uX / TAB_SIZE + 1) * TAB_SIZE, this->Now.uY);
			break;
		case 14: //The second character set, and the first one again.
		case 15:
			this->Now.uCharacterSet = (uByte == 14) ? 1 : 0;
			break;
	}
}

void Terminal::Escape(byte uByte)
{
	switch(uByte)
	{
		case '[':
			this->uState = STATE_NUMBERS;
			this->uNumberCount = 0;
			this->cPrivate = 0;
			this->cBetween = 0;
			this->uNumbers[0] = 0;
			break;
		case '(':
		case ')':
			this->uSet = (uByte == '(') ? 0 : 1;
			this->uState = STATE_SET;
			break;
		case ']':
		case 'P':
		case 'X':
		case '^':
		case '_':
			this->uState = STATE_STRING;
			break;
		case '7':
			this->Saved = this->Now;
			break;
		case '8':
			this->Now = this->Saved;
			this->GoTo(this->Now.uX, this->Now.uY);
			break;
		case 'E':
			this->Now.uX = 0;
			this->LineFeed();
			break;
		case 'D':
			this->LineFeed();
			break;
		case 'M':
			if(this->Now.uY == this->uTop)
			{
				this->ScrollDown(this->uTop, 1);
			}
			else{
				this->Now.uY -= this->Now.uY ? 1 : 0;
			}
			this->Now.bWrap = false;
			break;
		case 'c':
			this->UseOther(false);
			this->Reset();
			this->ClearCells(0, this->uColumns * this->uRows);
			break;
		default:
			if(uByte < '0') //Like ESC # 8 and ESC %% G.
			{
				this->uState = STATE_SKIP;
			}
			break;
	}
}

//After ESC [: the numbers, and the letter that tells what to do.
void Terminal::Sequence(char cLast)
{
	const uint uX = this->Now.uX;
	const uint uY = this->Now.uY;
	const uint uCount = this->Number(0, 1);
	const uint uHere = uY * this->uColumns + uX;
	const uint uLine = uY * this->uColumns;
	const uint uLineLeft = this->uColumns - uX;
	const uint uPart = (uCount < uLineLeft) ? uCount : uLineLeft;
	const bool bInside = uY >= this->uTop && uY < this->uBottom;
	if(this->cBetween || (this->cPrivate && cLast != 'h' && cLast != 'l' && cLast != 'c' && cLast != 'n' && cLast != 'J' && cLast != 'K'))
	{
		return; //The shape of the cursor, for example.
	}
	switch(cLast)
	{
		case 'A': //Up and down stay in the lines that scroll.
			this->GoTo(uX, (bInside && uY - this->uTop < uCount) ? this->uTop : (uCount > uY) ? 0 : uY - uCount);
			break;
		case 'B':
		case 'e':
			this->GoTo(uX, (bInside && uY + uCount >= this->uBottom) ? this->uBottom - 1 : uY + uCount);
			break;
		case 'C':
		case 'a':
			this->GoTo(uX + uCount, uY);
			break;
		case 'D':
			this->GoTo((uCount > uX) ? 0 : uX - uCount, uY);
			break;
		case 'E':
			this->GoTo(0, uY + uCount);
			break;
		case 'F':
			this->GoTo(0, (uCount > uY) ? 0 : uY - uCount);
			break;
		case 'G':
		case '`':
			this->GoTo(uCount - 1, uY);
			break;
		case 'd':
			this->GoTo(uX, uCount - 1 + (this->Now.bOrigin ? this->uTop : 0));
			break;
		case 'H':
		case 'f':
			this->GoTo(this->Number(1, 1) - 1, uCount - 1 + (this->Now.bOrigin ? this->uTop : 0));
			break;
		case 'I':
			this->GoTo((uX / TAB_SIZE + uCount) * TAB_SIZE, uY);
			break;
		case 'Z':
			this->GoTo(((uX + TAB_SIZE - 1) / TAB_SIZE > uCount) ? ((uX + TAB_SIZE - 1) / TAB_SIZE - uCount) * TAB_SIZE : 0, uY);
			break;
		case 'J':
			switch(this->Number(0, 0))
			{
				case 0: this->ClearCells(uHere, this->uColumns * this->uRows); break;
				case 1: this->ClearCells(0, uHere + 1); break;
				case 2: this->ClearCells(0, this->uColumns * this->uRows); break;
			}
			break;
		case 'K':
			switch(this->Number(0, 0))
			{
				case 0: this->ClearCells(uHere, uLine + this->uColumns); break;
				case 1: this->ClearCells(uLine, uHere + 1); break;
				case 2: this->ClearCells(uLine, uLine + this->uColumns); break;
			}
			break;
		case 'L':
		case 'M':
			if(bInside)
			{
				(cLast == 'L') ? this->ScrollDown(uY, uCount) : this->ScrollUp(uY, uCount, false);
				this->GoTo(0, uY);
			}
			break;
		case 'S':
			this->ScrollUp(this->uTop, uCount, true);
			break;
		case 'T':
			this->ScrollDown(this->uTop, uCount);
			break;
		case '@':
			memmove(this->pCells + uHere + uPart, this->pCells + uHere, (uLineLeft - uPart) * sizeof(ushort));
			this->ClearCells(uHere, uHere + uPart);
			break;
		case 'P':
			memmove(this->pCells + uHere, this->pCells + uHere + uPart, (uLineLeft - uPart) * sizeof(ushort));
			this->ClearCells(uLine + this->uColumns - uPart, uLine + this->uColumns);
			break;
		case 'X':
			this->ClearCells(uHere, uHere + uPart);
			break;
		case 'b':
			for(uint uCell = 0; uCell < uCount && uCell < this->uColumns * this->uRows; uCell++)
			{
				this->PutCell(this->cLast);
			}
			break;
		case 'm':
			this->SetStyle();
			break;
		case 'h':
		case 'l':
			this->SetModes(cLast == 'h');
			break;
		case 'r':
		{
			const uint uTop = uCount - 1;
			const uint uBottom = this->Number(1, this->uRows);
			this->uTop = 0;
			this->uBottom = this->uRows;
			if(uTop + 1 < uBottom && uBottom <= this->uRows)
			{
				this->uTop = uTop;
				this->uBottom = uBottom;
			}
			this->GoTo(0, this->Now.bOrigin ? this->uTop : 0);
			break;
		}
		case 's':
			this->Saved = this->Now;
			break;
		case 'u':
			this->Now = this->Saved;
			this->GoTo(this->Now.uX, this->Now.uY);
			break;
		case 'n':
			if(this->Number(0, 0) == 5 && !this->cPrivate)
			{
				this->Answer("\x1B[0n"); //All is well.
			}
			else if(this->Number(0, 0) == 6)
			{
				this->Answer("\x1B[%s%u;%uR", this->cPrivate ? "?" : "", uY + 1 - (this->Now.bOrigin ? this->uTop : 0), uX + 1);
			}
			break;
		case 'c':
			if(this->Number(0, 0) == 0 && this->cPrivate != '=')
			{
				this->Answer((this->cPrivate == '>') ? "\x1B[>0;10;1c" : "\x1B[?1;2c"); //A VT100 with its options.
			}
			break;
	}
}

void Terminal::SetModes(bool bSet)
{
	for(uint uIndex = 0; uIndex < this->uNumberCount; uIndex++)
	{
		const uint uMode = this->uNumbers[uIndex];
		if(!this->cPrivate)
		{
			if(uMode == 4)
			{
				this->bInsert = bSet;
			}
			else if(uMode == 20)
			{
				this->bNewLine = bSet;
			}
			continue;
		}
		switch(uMode)
		{
			case 1:
				this->bApplicationKeys = bSet;
				break;
			case 6:
				this->Now.bOrigin = bSet;
				this->GoTo(0, bSet ? this->uTop : 0);
				break;
			case 7:
				this->bAutoWrap = bSet;
				break;
			case 25:
				this->bCursor = bSet;
				break;
			case 1048:
				if(bSet)
				{
					this->Saved = this->Now;
				}
				else{
					this->Now = this->Saved;
					this->GoTo(this->Now.uX, this->Now.uY);
				}
				break;
			case 47:
			case 1047:
			case 1049:
				this->UseOther(bSet);
				break;
		}
	}
}

//After 38 or 48: 5 and a number, or 2 and red, green and blue. *pNumber is where they start, and gets the last one of them.
uint Terminal::TakeColor(uint *pNumber)
{
	const uint uAt = *pNumber;
	if(uAt + 1 < this->uNumberCount && this->uNumbers[uAt] == 5)
	{
		*pNumber = uAt + 1;
		return ColorOf(this->uNumbers[uAt + 1] & 0xFF);
	}
	if(uAt + 3 < this->uNumberCount && this->uNumbers[uAt] == 2)
	{
		*pNumber = uAt + 3;
		return NearestColor(this->uNumbers[uAt + 1] & 0xFF, this->uNumbers[uAt + 2] & 0xFF, this->uNumbers[uAt + 3] & 0xFF);
	}
	*pNumber = this->uNumberCount;
	return NO_COLOR;
}

void Terminal::SetStyle(void)
{
	POSITION *pNow = &this->Now;
	this->uNumberCount = this->uNumberCount ? this->uNumberCount : 1; //None is a 0.
	for(uint uIndex = 0; uIndex < this->uNumberCount; uIndex++)
	{
		const uint uNumber = this->uNumbers[uIndex];
		switch(uNumber)
		{
			case 0:
				pNow->uStyle = 0;
				pNow->uFore = NO_COLOR;
				pNow->uBack = NO_COLOR;
				break;
			case 1: pNow->uStyle |= STYLE_BOLD; break;
			case 2: pNow->uStyle |= STYLE_DIM; break;
			case 7: pNow->uStyle |= STYLE_REVERSE; break;
			case 8: pNow->uStyle |= STYLE_HIDDEN; break;
			case 22: pNow->uStyle &= ~(STYLE_BOLD | STYLE_DIM); break;
			case 27: pNow->uStyle &= ~STYLE_REVERSE; break;
			case 28: pNow->uStyle &= ~STYLE_HIDDEN; break;
			case 38:
				uIndex++;
				pNow->uFore = (ushort)this->TakeColor(&uIndex);
				break;
			case 39: pNow->uFore = NO_COLOR; break;
			case 48:
				uIndex++;
				pNow->uBack = (ushort)this->TakeColor(&uIndex);
				break;
			case 49: pNow->uBack = NO_COLOR; break;
			default:
				if(uNumber >= 30 && uNumber <= 37)
				{
					pNow->uFore = gOrder[uNumber - 30];
				}
				else if(uNumber >= 40 && uNumber <= 47)
				{
					pNow->uBack = gOrder[uNumber - 40];
				}
				else if(uNumber >= 90 && uNumber <= 97)
				{
					pNow->uFore = gOrder[uNumber - 90] | 8;
				}
				else if(uNumber >= 100 && uNumber <= 107)
				{
					pNow->uBack = gOrder[uNumber - 100] | 8;
				}
				break;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

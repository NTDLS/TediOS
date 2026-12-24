////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_OUTPUT_CPP_
#define _GIT_OUTPUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions and the class of Output.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Output.h"
#include "../../../Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PRINT_SIZE			2048
#define TAB_WIDTH			4
#define PROGRESS_INTERVAL	150		//Milliseconds.

static bool gbPager;
static bool gbPagerOff;
static bool gbStopped;
static bool gbColor;				//gColors has the color of the start.
static ushort gColors;
static uint guColumn;
static uint guLines;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Output::StartPager(void)
{
	char sValue[16];
	gbPager = !gbPagerOff && !(GetEnv("GIT_PAGER", sValue, sizeof(sValue)) && (strcmpi(sValue, "cat") == 0 || strcmpi(sValue, "off") == 0));
}

void Output::DisablePager(void)
{
	gbPagerOff = true;
}

bool Output::Stopped(void)
{
	return gbStopped || Keyboard::KillCommand();
}

void Output::SetColor(uint uColor)
{
	if(!gbColor)
	{
		gColors = Console::GetAttributes();
		gbColor = true;
	}
	Console::SetAttributes(uColor == BLACK ? gColors : (ushort)((gColors & 0xF0) | uColor));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Waits at the end of a screen: Enter for a line, Q to stop, any other key for the next screen.
static void WaitForKey(void)
{
	static const char sPrompt[] = "-- More -- (Space, Enter, Q)";
	const ushort uColors = Console::GetAttributes();
	Output::SetColor(BLACK);
	printf("%s", sPrompt);
	KEYPRESS Key;
	memset(&Key, 0, sizeof(Key));
	while(!Keyboard::TryGetKey(&Key) || !Key.cCharacter)
	{
		if(!Sleep(20))
		{
			break;		//Ctrl+C
		}
	}
	const char cKey = ToUpper((char)Key.cCharacter);
	gbStopped = (cKey == 'Q' || Keyboard::KillCommand());
	guLines = (cKey == '\r' || cKey == '\n') ? guLines - 1 : 0;
	printf("\r");
	for(uint uChar = 0; uChar < sizeof(sPrompt) - 1; uChar++)
	{
		printf(" ");
	}
	printf("\r");
	Console::SetAttributes(uColors);
}

//Prints text that the screen can display, and counts the lines.
static void Write(const char *sText)
{
	if(!gbPager)
	{
		Console::PutS(sText);
		return;
	}
	const uint uWidth = Console::Width();
	const uint uHeight = Console::Height();
	char sPiece[PRINT_SIZE];
	uint uPiece = 0;
	for(; *sText && !Output::Stopped(); sText++)
	{
		sPiece[uPiece++] = *sText;
		guColumn++;
		const bool bEnd = (*sText == '\n' || guColumn >= uWidth);
		if(bEnd || uPiece == sizeof(sPiece) - 1)
		{
			sPiece[uPiece] = '\0';
			uPiece = 0;
			Console::PutS(sPiece);
		}
		if(bEnd)
		{
			//A line that is exactly as wide as the screen has gone to the next one already.
			guColumn = 0;
			if(++guLines + 1 >= uHeight)
			{
				WaitForKey();
			}
		}
	}
	sPiece[uPiece] = '\0';
	Console::PutS(sPiece);
}

void Output::Print(const char *sFormat, ...)
{
	char sText[PRINT_SIZE];
	va_list args;
	va_start(args, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, args);
	va_end(args);
	if(!gbStopped)
	{
		Write(sText);
	}
}

void Output::PrintText(const char *pText, uint uLength)
{
	if(gbStopped)
	{
		return;
	}
	TextBuffer Line;
	const char *pEnd = pText + uLength;
	uint uColumn = 0;
	while(pText < pEnd)
	{
		const byte uChar = (byte)*pText;
		if(uChar == '\n')
		{
			Line.Add('\n');
			uColumn = 0;
			pText++;
		}
		else if(uChar == '\t')
		{
			do {
				Line.Add(' ');
			} while(++uColumn % TAB_WIDTH);
			pText++;
		}
		else if(uChar < ' ' || uChar == 127)
		{
			if(uChar != '\r')
			{
				Line.Add('.');
				uColumn++;
			}
			pText++;
		}
		else{
			const uint uCode = (uChar < 128) ? *pText++ : Charset::NextUTF8(&pText, pEnd);
			if(uCode >= ' ' && (uCode < 127 || uCode >= 160))
			{
				Charset::AddForFont(&Line, uCode);
			}
			uColumn++;
		}
	}
	Write(Line.Text());
}

void Output::PrintText(const char *sText)
{
	PrintText(sText, strlen(sText));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Progress::Progress(void)
{
	this->sTitle = "";
	this->bQuiet = false;
	this->bShown = false;
	this->uLastTime = 0;
	this->sLast[0] = '\0';
}

void Progress::Start(const char *sText)
{
	this->sTitle = sText;
	this->bShown = false;
	this->uLastTime = GetTickCount();
	this->sLast[0] = '\0';
}

void Progress::Show(const char *sText)
{
	snprintf(this->sLast, sizeof(this->sLast), "%s: %s", this->sTitle, sText);
	const uint uNow = GetTickCount();
	if(!this->bQuiet && uNow - this->uLastTime >= PROGRESS_INTERVAL)
	{
		this->uLastTime = uNow;
		this->bShown = true;
		printf("\r%s", this->sLast);
	}
}

void Progress::Update(uint uDone, uint uTotal)
{
	char sText[64];
	snprintf(sText, sizeof(sText), "%u%% (%u/%u)", uTotal ? (uint)((ui64)uDone * 100 / uTotal) : 100, uDone, uTotal);
	this->Show(sText);
}

void Progress::UpdateBytes(ui64 uBytes)
{
	char sSize[32], sText[64];
	FriendlySize(sSize, sizeof(sSize), uBytes, 1);
	snprintf(sText, sizeof(sText), "%s   ", sSize);	//It can get shorter.
	this->Show(sText);
}

void Progress::Finish(void)
{
	if(!this->bQuiet && this->sLast[0])
	{
		printf("\r%s\n", this->sLast);
	}
	this->sLast[0] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

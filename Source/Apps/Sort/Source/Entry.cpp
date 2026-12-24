////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SORT_ENTRY_CPP_
#define _SORT_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sorts the lines of files or of what another command prints:
        sort names.txt [/R] [/N] [/U] [/C]
        dir /b | sort /r > names.txt
    /R is the other way around, /N sorts by the number at the start of each line, /U leaves out lines that are the same as the one before,
        and /C sorts capitals before small letters. Lines that count as the same stay in their order.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OPTION_REVERSE		0x01
#define OPTION_NUMBERS		0x02
#define OPTION_UNIQUE		0x04
#define OPTION_CAPITALS		0x08

#define FIRST_LINES			4096			//Space for this many, it doubles when there are more.
#define BLOCK_SIZE			(256 * 1024)	//The text is kept in blocks, freed when this exits.

typedef struct _tag_Line {
	const char *sText;
	uint uLength;
} LINE;

static uint guOptions;
static LINE *gLines;
static uint guCount;
static uint guSpace;
static char *gpBlock;
static uint guBlockLeft;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool NoMemory(void)
{
	printf("There is not enough memory to sort that.\n");
	return false;
}

//Keeps a copy of the line.
static bool AddLine(const char *sText, uint uLength)
{
	if(guCount == guSpace)
	{
		const uint uSpace = guSpace ? guSpace * 2 : FIRST_LINES;
		LINE *pMore = (uSpace < 0xFFFFFFFFu / sizeof(LINE)) ? (LINE *)realloc(gLines, uSpace * sizeof(LINE)) : NULL;
		if(!pMore)
		{
			return NoMemory();
		}
		gLines = pMore;
		guSpace = uSpace;
	}
	if(uLength + 1 > guBlockLeft)
	{
		guBlockLeft = (uLength + 1 > BLOCK_SIZE) ? uLength + 1 : BLOCK_SIZE;
		gpBlock = (char *)malloc(guBlockLeft);
		if(!gpBlock)
		{
			guBlockLeft = 0;
			return NoMemory();
		}
	}
	memcpy(gpBlock, sText, uLength + 1);
	gLines[guCount].sText = gpBlock;
	gLines[guCount++].uLength = uLength;
	gpBlock += uLength + 1;
	guBlockLeft -= uLength + 1;
	return true;
}

static bool ReadLines(const char *sPath)
{
	TextInput Input;
	if(!Input.Open(sPath))
	{
		printf("%s: %s\n", FileSystem::LastErrorText(), sPath);
		return false;
	}
	const char *sLine;
	uint uLength;
	while((sLine = Input.ReadLine(&uLength)) != NULL)
	{
		if(!AddLine(sLine, uLength))
		{
			return false;
		}
	}
	if(Input.Failed())
	{
		printf("%s\n", sPath ? FileSystem::LastErrorText() : "There is not enough memory to sort that.");
	}
	return !Input.Failed() && !Keyboard::KillCommand();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The number at the start of a line: its digits without zeros in front, so that it can have any length. What is behind the point is not used.
typedef struct _tag_Number {
	const char *sDigits;
	uint uDigits;
	bool bNegative;
} NUMBER;

static NUMBER ReadNumber(const LINE *pLine)
{
	NUMBER Number;
	const char *sPos = pLine->sText;
	while(*sPos == ' ' || *sPos == '\t')
	{
		sPos++;
	}
	Number.bNegative = *sPos == '-';
	sPos += Number.bNegative ? 1 : 0;
	while(*sPos == '0')
	{
		sPos++;
	}
	Number.sDigits = sPos;
	while(*sPos >= '0' && *sPos <= '9')
	{
		sPos++;
	}
	Number.uDigits = (uint)(sPos - Number.sDigits);
	Number.bNegative = Number.bNegative && Number.uDigits;
	return Number;
}

static int CompareNumbers(const LINE *pLeft, const LINE *pRight)
{
	const NUMBER Left = ReadNumber(pLeft);
	const NUMBER Right = ReadNumber(pRight);
	if(Left.bNegative != Right.bNegative)
	{
		return Left.bNegative ? -1 : 1;
	}
	int iResult = (Left.uDigits != Right.uDigits) ? (Left.uDigits < Right.uDigits ? -1 : 1) : 0;
	for(uint uDigit = 0; uDigit < Left.uDigits && !iResult; uDigit++)
	{
		iResult = Left.sDigits[uDigit] - Right.sDigits[uDigit];
	}
	return Left.bNegative ? -iResult : iResult;
}

static int CompareText(const LINE *pLeft, const LINE *pRight)
{
	const bool bCapitals = (guOptions & OPTION_CAPITALS) != 0;
	const uint uLength = (pLeft->uLength < pRight->uLength) ? pLeft->uLength : pRight->uLength;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		char cLeft = pLeft->sText[uChar];
		char cRight = pRight->sText[uChar];
		if(cLeft != cRight)
		{
			cLeft = bCapitals ? cLeft : ToLower(cLeft);
			cRight = bCapitals ? cRight : ToLower(cRight);
			if(cLeft != cRight)
			{
				return (int)(byte)cLeft - (int)(byte)cRight;
			}
		}
	}
	return (pLeft->uLength == pRight->uLength) ? 0 : (pLeft->uLength < pRight->uLength) ? -1 : 1;
}

static int Compare(const LINE *pLeft, const LINE *pRight)
{
	const int iResult = (guOptions & OPTION_NUMBERS) ? CompareNumbers(pLeft, pRight) : CompareText(pLeft, pRight);
	return (guOptions & OPTION_REVERSE) ? -iResult : iResult;
}

//Merges sorted parts that get twice as long each time.
static bool SortLines(void)
{
	LINE *pOther = (LINE *)malloc((guCount + 1) * sizeof(LINE));
	if(!pOther)
	{
		return NoMemory();
	}
	LINE *pFrom = gLines;
	for(ui64 uPart = 1; uPart < guCount; uPart *= 2)
	{
		for(ui64 uStart = 0; uStart < guCount; uStart += uPart * 2)
		{
			const uint uMiddle = (uint)((uStart + uPart < guCount) ? uStart + uPart : guCount);
			const uint uEnd = (uint)((uStart + uPart * 2 < guCount) ? uStart + uPart * 2 : guCount);
			uint uLeft = (uint)uStart;
			uint uRight = uMiddle;
			for(uint uAt = (uint)uStart; uAt < uEnd; uAt++)
			{
				const bool bLeft = uLeft < uMiddle && (uRight == uEnd || Compare(&pFrom[uLeft], &pFrom[uRight]) <= 0);
				pOther[uAt] = pFrom[bLeft ? uLeft++ : uRight++];
			}
		}
		LINE *pSorted = pOther;
		pOther = pFrom;
		pFrom = pSorted;
		if(Keyboard::KillCommand())
		{
			return false;
		}
	}
	gLines = pFrom;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Sets the option of a word like "/R". False if it is not one.
static bool ReadOption(const char *sWord)
{
	static const char sLetters[] = "RNUC";
	const int iLetter = (sWord[0] == '/' && sWord[1] && !sWord[2]) ? IndexOf(sLetters, ToUpper(sWord[1])) : -1;
	if(iLetter >= 0)
	{
		guOptions |= 1u << iLetter;
	}
	return iLetter >= 0;
}

extern "C" int ApplicationMain(void)
{
	char sWord[APPLICATION_MAX_PATH], sPath[APPLICATION_MAX_PATH];
	const char *sArguments = GetArguments();
	bool bAny = false;
	if(!IsOutputPiped())
	{
		printf("\n");
	}
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(ReadOption(sWord))
		{
			continue;
		}
		bAny = true;
		if(!FullPath(sWord, sPath) || !ReadLines(sPath))
		{
			return 1;
		}
	}
	if(!bAny && !HasPipeInput())
	{
		printf("Usage: sort <files> [/R] [/N] [/U] [/C], or: command | sort\n"
			"/R the other way around, /N by the number at the start, /U each line only once,\n/C capitals before small letters.\n");
		return 1;
	}
	if((!bAny && !ReadLines(NULL)) || !SortLines())
	{
		return 1;
	}
	for(uint uLine = 0; uLine < guCount && !Keyboard::KillCommand(); uLine++)
	{
		if(uLine && (guOptions & OPTION_UNIQUE) && Compare(&gLines[uLine - 1], &gLines[uLine]) == 0)
		{
			continue;
		}
		Console::PutS(gLines[uLine].sText);
		Console::PutS("\n");
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

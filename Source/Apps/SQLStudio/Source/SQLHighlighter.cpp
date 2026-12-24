////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_SQLHIGHLIGHTER_CPP_
#define _SQLSTUDIO_SQLHIGHLIGHTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SQLHighlighter, see SQLHighlighter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/SQLite/sqlite3.h"

#include "SQLHighlighter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The state between lines: 0, STATE_COMMENT, or the character that ends the string or name that is open.
#define STATE_COMMENT	1

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsDigit(char cChar)
{
	return cChar >= '0' && cChar <= '9';
}

//Of a name or keyword, also as its first character. Everything above 127 is a letter for SQLite.
static bool IsNameStart(char cChar)
{
	return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z') || cChar == '_' || (byte)cChar >= 128;
}

static bool IsNameChar(char cChar)
{
	return IsNameStart(cChar) || IsDigit(cChar) || cChar == '$';
}

//Where the comment, string or name that is open ends, after its last character. iLength if it goes on in the next line, else iState is 0.
static int FindEnd(const char *pText, int iLength, int iPos, int *pState)
{
	for(; iPos < iLength; iPos++)
	{
		if(*pState == STATE_COMMENT)
		{
			if(pText[iPos] == '*' && iPos + 1 < iLength && pText[iPos + 1] == '/')
			{
				*pState = 0;
				return iPos + 2;
			}
		}
		else if(pText[iPos] == (char)*pState)
		{
			//Twice is the character itself, but not in names like [this].
			if(*pState != ']' && iPos + 1 < iLength && pText[iPos + 1] == (char)*pState)
			{
				iPos++;
				continue;
			}
			*pState = 0;
			return iPos + 1;
		}
	}
	return iLength;
}

static int KindOf(int iState)
{
	return (iState == STATE_COMMENT) ? SYNTAX_COMMENT : (iState == '\'') ? SYNTAX_STRING : SYNTAX_NAME;
}

//After a number, like 12, 1.5e-3, .5 or 0xFF.
static int NumberEnd(const char *pText, int iLength, int iPos)
{
	const bool bHex = pText[iPos] == '0' && iPos + 1 < iLength && (pText[iPos + 1] == 'x' || pText[iPos + 1] == 'X');
	for(iPos++; iPos < iLength; iPos++)
	{
		const char cChar = pText[iPos];
		const bool bExponent = !bHex && (pText[iPos - 1] == 'e' || pText[iPos - 1] == 'E');
		if(!IsNameChar(cChar) && cChar != '.' && !(bExponent && (cChar == '+' || cChar == '-')))
		{
			break;
		}
	}
	return iPos;
}

int SQLHighlighter::HighlightLine(const char *pText, int iLength, int iState, byte *pKinds)
{
	int iPos = 0;
	while(iPos < iLength)
	{
		const int iStart = iPos;
		const char cChar = pText[iPos];
		const char cNext = (iPos + 1 < iLength) ? pText[iPos + 1] : '\0';
		int iKind = SYNTAX_TEXT;
		if(iState != 0)
		{
			iKind = KindOf(iState);
			iPos = FindEnd(pText, iLength, iPos, &iState);
		}
		else if(cChar == '-' && cNext == '-')
		{
			iKind = SYNTAX_COMMENT;
			iPos = iLength;
		}
		else if((cChar == '/' && cNext == '*') || ((cChar == 'x' || cChar == 'X') && cNext == '\''))
		{
			//A comment, or a blob like x'00FF'.
			iState = (cChar == '/') ? STATE_COMMENT : '\'';
			iKind = KindOf(iState);
			iPos = FindEnd(pText, iLength, iPos + 2, &iState);
		}
		else if(cChar == '\'' || cChar == '"' || cChar == '`' || cChar == '[')
		{
			iState = (cChar == '[') ? ']' : cChar;
			iKind = KindOf(iState);
			iPos = FindEnd(pText, iLength, iPos + 1, &iState);
		}
		else if(IsDigit(cChar) || (cChar == '.' && IsDigit(cNext)))
		{
			iKind = SYNTAX_NUMBER;
			iPos = NumberEnd(pText, iLength, iPos);
		}
		else if(IsNameStart(cChar) || ((cChar == '?' || cChar == ':' || cChar == '@' || cChar == '$') && IsNameChar(cNext)))
		{
			for(iPos++; iPos < iLength && IsNameChar(pText[iPos]); iPos++)
			{
			}
			if(!IsNameStart(cChar))
			{
				iKind = SYNTAX_NAME; //A parameter, like :name.
			}
			else if((iStart == 0 || pText[iStart - 1] != '.') && sqlite3_keyword_check(pText + iStart, iPos - iStart))
			{
				iKind = SYNTAX_KEYWORD; //After a "." it is a column.
			}
		}
		else{
			iPos++;
		}
		if(iKind != SYNTAX_TEXT)
		{
			memset(pKinds + iStart, iKind, iPos - iStart);
		}
	}
	return iState;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

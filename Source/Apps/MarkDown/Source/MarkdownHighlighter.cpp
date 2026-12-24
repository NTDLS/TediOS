////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWNHIGHLIGHTER_CPP_
#define _MARKDOWN_MARKDOWNHIGHLIGHTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MarkdownHighlighter, see MarkdownHighlighter.h. It looks at one line at a time, so it is simpler than the parser of the preview.

        Headings and lines like "---"       SYNTAX_KEYWORD
        Code                                SYNTAX_STRING
        Links and pictures                  SYNTAX_NAME
        Quotes and comments                 SYNTAX_COMMENT
        List marks, bold and italic text    SYNTAX_NUMBER
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Markdown.h"
#include "MarkdownHighlighter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The state between lines: 0, STATE_COMMENT, or how many characters the fence of the code has, with STATE_TILDE for "~".
#define STATE_COMMENT	0x10000
#define STATE_TILDE		0x20000
#define STATE_FENCE		0x0FFFF

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Mark(byte *pKinds, int iStart, int iEnd, int iKind)
{
	if(iEnd > iStart)
	{
		memset(pKinds + iStart, iKind, iEnd - iStart);
	}
}

//Where sFind starts, from iPos on. -1 if it is not there.
static int FindText(const char *pText, int iLength, int iPos, const char *sFind)
{
	const int iFind = strlen(sFind);
	for(; iPos + iFind <= iLength; iPos++)
	{
		if(strncmp(pText + iPos, sFind, iFind) == 0)
		{
			return iPos;
		}
	}
	return -1;
}

static int RunLength(const char *pText, int iLength, int iPos)
{
	int iEnd = iPos;
	while(iEnd < iLength && pText[iEnd] == pText[iPos])
	{
		iEnd++;
	}
	return iEnd - iPos;
}

//Only "-", "*", "_" or "=", at least three of them. In a table also "|" and ":".
static bool IsLine(const char *pText, int iLength, int iPos)
{
	int iCount = 0;
	for(; iPos < iLength; iPos++)
	{
		if(IndexOf("-*_=|:", pText[iPos]) < 0 && !IsSpace(pText[iPos]))
		{
			return false;
		}
		iCount += (IndexOf("-*_=", pText[iPos]) >= 0) ? 1 : 0;
	}
	return iCount >= 3;
}

//The mark of a list at iPos, with the box of a task. Returns where the text starts.
static int MarkList(const char *pText, int iLength, int iPos, byte *pKinds)
{
	int iEnd = iPos;
	while(iEnd < iLength && isdigit(pText[iEnd]))
	{
		iEnd++;
	}
	const bool bMark = iEnd < iLength && ((iEnd > iPos) ? (pText[iEnd] == '.' || pText[iEnd] == ')') : (IndexOf("-*+", pText[iEnd]) >= 0));
	if(!bMark || (iEnd + 1 < iLength && !IsSpace(pText[iEnd + 1])))
	{
		return iPos;
	}
	iEnd++;
	Mark(pKinds, iPos, iEnd, SYNTAX_NUMBER);
	if(iEnd + 4 <= iLength && pText[iEnd + 1] == '[' && pText[iEnd + 3] == ']')
	{
		Mark(pKinds, iEnd + 1, iEnd + 4, SYNTAX_NUMBER);
		iEnd += 4;
	}
	return iEnd;
}

//The end of the link at iPos, "[text](address)" or "[text][name]", or iPos if it is none.
static int LinkEnd(const char *pText, int iLength, int iPos)
{
	int iOpen = 0;
	int iEnd = iPos;
	for(; iEnd < iLength; iEnd++)
	{
		iOpen += (pText[iEnd] == '[') ? 1 : (pText[iEnd] == ']') ? -1 : 0;
		if(iOpen == 0)
		{
			break;
		}
		iEnd += (pText[iEnd] == '\\') ? 1 : 0;
	}
	if(iEnd + 1 >= iLength || (pText[iEnd + 1] != '(' && pText[iEnd + 1] != '[' && pText[iEnd + 1] != ':'))
	{
		return iPos;
	}
	if(pText[iEnd + 1] == ':')
	{
		return iLength; //"[name]: address"
	}
	const char cOpen = pText[iEnd + 1];
	const char cClose = (cOpen == '(') ? ')' : ']';
	iOpen = 0;
	for(iEnd++; iEnd < iLength; iEnd++)
	{
		iOpen += (pText[iEnd] == cOpen) ? 1 : (pText[iEnd] == cClose) ? -1 : 0;
		if(iOpen == 0)
		{
			return iEnd + 1;
		}
	}
	return iPos;
}

int MarkdownHighlighter::HighlightLine(const char *pText, int iLength, int iState, byte *pKinds)
{
	int iPos = 0;
	char cFence = '\0';
	int iInfo;
	const int iFence = (iState & STATE_COMMENT) ? 0 : MarkdownFence(pText, iLength, &cFence, &iInfo);
	if(iState & STATE_FENCE)
	{
		Mark(pKinds, 0, iLength, SYNTAX_STRING);
		while(iFence && iInfo < iLength && IsSpace(pText[iInfo]))
		{
			iInfo++;
		}
		const bool bEnd = iFence >= (iState & STATE_FENCE) && (cFence == '~') == ((iState & STATE_TILDE) != 0) && iInfo == iLength;
		return bEnd ? 0 : iState;
	}
	if(iFence)
	{
		Mark(pKinds, 0, iLength, SYNTAX_STRING);
		return ((iFence < STATE_FENCE) ? iFence : STATE_FENCE) | ((cFence == '~') ? STATE_TILDE : 0);
	}

	Mark(pKinds, 0, iLength, SYNTAX_TEXT);
	if(!(iState & STATE_COMMENT))
	{
		//What the line starts with. A quote can have a list, or a heading.
		int iText = SYNTAX_TEXT;
		while(iPos < iLength && (IsSpace(pText[iPos]) || pText[iPos] == '>'))
		{
			iText = (pText[iPos] == '>') ? SYNTAX_COMMENT : iText;
			iPos++;
		}
		Mark(pKinds, 0, iLength, iText);
		const int iHashes = (iPos < iLength && pText[iPos] == '#') ? RunLength(pText, iLength, iPos) : 0;
		if((iHashes >= 1 && iHashes <= 6 && (iPos + iHashes == iLength || IsSpace(pText[iPos + iHashes]))) || IsLine(pText, iLength, iPos))
		{
			Mark(pKinds, iPos, iLength, SYNTAX_KEYWORD);
			return 0;
		}
		iPos = MarkList(pText, iLength, iPos, pKinds);
	}

	bool bMoreLinks = true;		//Without an end for one, the next ones are not looked at, so that a long line does not take long.
	bool bMoreCode = true;
	while(iPos < iLength)
	{
		const int iStart = iPos;
		const char cChar = pText[iPos];
		if((iState & STATE_COMMENT) || strncmp(pText + iPos, "<!--", (iLength - iPos < 4) ? 0 : 4) == 0)
		{
			if((iState & STATE_COMMENT) || iLength - iPos >= 4)
			{
				const int iEnd = FindText(pText, iLength, (iState & STATE_COMMENT) ? iPos : iPos + 4, "-->");
				iPos = (iEnd < 0) ? iLength : iEnd + 3;
				iState = (iEnd < 0) ? STATE_COMMENT : 0;
				Mark(pKinds, iStart, iPos, SYNTAX_COMMENT);
				continue;
			}
		}
		if(cChar == '\\')
		{
			iPos += (iPos + 1 < iLength) ? 2 : 1;
		}
		else if(cChar == '`')
		{
			const int iTicks = RunLength(pText, iLength, iPos);
			int iEnd = iPos + iTicks;
			while(bMoreCode && iEnd < iLength && (pText[iEnd] != '`' || RunLength(pText, iLength, iEnd) != iTicks))
			{
				iEnd += (pText[iEnd] == '`') ? RunLength(pText, iLength, iEnd) : 1;
			}
			bMoreCode = bMoreCode && iEnd < iLength;
			iPos += iTicks;
			if(bMoreCode)
			{
				iPos = iEnd + iTicks;
				Mark(pKinds, iStart, iPos, SYNTAX_STRING);
			}
		}
		else if(bMoreLinks && (cChar == '[' || (cChar == '!' && iPos + 1 < iLength && pText[iPos + 1] == '[')))
		{
			const int iOpen = iPos + ((cChar == '!') ? 1 : 0);
			const int iEnd = LinkEnd(pText, iLength, iOpen);
			iPos = (iEnd > iOpen) ? iEnd : iOpen + 1;
			bMoreLinks = iEnd > iOpen || iLength < 4096;
			Mark(pKinds, iStart, (iEnd > iOpen) ? iEnd : iStart, SYNTAX_NAME);
		}
		else if((cChar == 'h' || cChar == '<') && (FindText(pText, (iLength < iPos + 9) ? iLength : iPos + 9, iPos, "://") >= 0))
		{
			while(iPos < iLength && !IsSpace(pText[iPos]) && pText[iPos] != ')' && (pText[iPos] != '<' || iPos == iStart))
			{
				iPos++;
			}
			Mark(pKinds, iStart, iPos, SYNTAX_NAME);
		}
		else if(cChar == '*' || cChar == '_')
		{
			//"**bold**" and "_italic_", until the same mark. Not in the middle of a_name_like_this.
			const int iMarks = RunLength(pText, iLength, iPos);
			const bool bOpens = iMarks <= 3 && iPos + iMarks < iLength && !IsSpace(pText[iPos + iMarks])
				&& (cChar == '*' || iPos == 0 || !IsLetterOrDigit(pText[iPos - 1]));
			int iEnd = iPos + iMarks;
			while(bOpens && iEnd < iLength && iEnd - iPos < 1000 && !(pText[iEnd] == cChar && !IsSpace(pText[iEnd - 1]) && RunLength(pText, iLength, iEnd) >= iMarks))
			{
				iEnd++;
			}
			iPos += iMarks;
			if(bOpens && iEnd < iLength && pText[iEnd] == cChar)
			{
				iPos = iEnd + iMarks;
				Mark(pKinds, iStart, iPos, SYNTAX_NUMBER);
			}
		}
		else{
			iPos++;
		}
	}
	return iState;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

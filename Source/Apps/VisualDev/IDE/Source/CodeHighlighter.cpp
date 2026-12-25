////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VISUALDEV_CODEHIGHLIGHTER_CPP_
#define _VISUALDEV_CODEHIGHLIGHTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeHighlighter, see CodeHighlighter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "CodeHighlighter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The state between lines, 0 when nothing goes on.
#define STATE_COMMENT		1		//Between "/*" and its end.
#define STATE_LINECOMMENT	2		//After "//", and the line ended with "\".
#define STATE_STRING		3		//Also ended with "\".
#define STATE_RAW			0x40000000	//In R"name( ... )name", with the hash of the name.

#define MAX_RAW_NAME		16		//Characters, by the standard.

//By name, for the search.
static const char * const gCppWords[] = {
	"alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "char16_t", "char32_t", "char8_t", "class", "co_await",
	"co_return", "co_yield", "concept", "const", "const_cast", "consteval", "constexpr", "constinit", "continue", "decltype", "default", "delete",
	"do", "double", "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "final", "float", "for", "friend", "goto", "if", "inline",
	"int", "long", "mutable", "namespace", "new", "noexcept", "not", "nullptr", "operator", "or", "override", "private", "protected", "public",
	"register", "reinterpret_cast", "requires", "restrict", "return", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct",
	"switch", "template", "this", "thread_local", "throw", "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual",
	"void", "volatile", "wchar_t", "while", "xor"
};
static const char * const gJsonWords[] = { "false", "null", "true" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsDigit(char cChar)
{
	return cChar >= '0' && cChar <= '9';
}

static bool IsNameChar(char cChar)
{
	return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z') || cChar == '_' || IsDigit(cChar) || (byte)cChar >= 128;
}

static int HashOf(const char *pName, int iLength)
{
	uint uHash = 5381;
	for(int iChar = 0; iChar < iLength; iChar++)
	{
		uHash = uHash * 33 + (byte)pName[iChar];
	}
	return (int)(uHash & (STATE_RAW - 1)) | STATE_RAW;
}

//The characters between iPos and the next cEnd, -1 if there are more than a raw string can have in its name.
static int RawName(const char *pText, int iLength, int iPos, char cEnd)
{
	for(int iName = 0; iName <= MAX_RAW_NAME && iPos + iName < iLength; iName++)
	{
		const char cChar = pText[iPos + iName];
		if(cChar == cEnd)
		{
			return iName;
		}
		if(cChar == ' ' || cChar == ')' || cChar == '\\' || cChar == '"')
		{
			break;
		}
	}
	return -1;
}

//After the comment or raw string of *pState that is open at iPos. *pState is 0 if it ended.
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
		else if(pText[iPos] == ')')
		{
			const int iName = RawName(pText, iLength, iPos + 1, '"');
			if(iName >= 0 && HashOf(pText + iPos + 1, iName) == *pState)
			{
				*pState = 0;
				return iPos + iName + 2;
			}
		}
	}
	return iLength;
}

//After the string or character that started before iPos.
static int StringEnd(const char *pText, int iLength, int iPos, char cQuote)
{
	for(; iPos < iLength; iPos++)
	{
		if(pText[iPos] == '\\')
		{
			iPos++;
		}
		else if(pText[iPos] == cQuote)
		{
			return iPos + 1;
		}
	}
	return iLength;
}

//After a number, like 12, 1.5e-3f, 0xFFul or 1'000.
static int NumberEnd(const char *pText, int iLength, int iPos)
{
	const bool bHex = pText[iPos] == '0' && iPos + 1 < iLength && (pText[iPos + 1] == 'x' || pText[iPos + 1] == 'X');
	for(iPos++; iPos < iLength; iPos++)
	{
		const char cChar = pText[iPos];
		const bool bExponent = !bHex && (pText[iPos - 1] == 'e' || pText[iPos - 1] == 'E');
		if(!IsNameChar(cChar) && cChar != '.' && !(bExponent && (cChar == '+' || cChar == '-'))
			&& !(cChar == '\'' && iPos + 1 < iLength && IsNameChar(pText[iPos + 1])))
		{
			break;
		}
	}
	return iPos;
}

bool CodeHighlighter::IsKeyword(const char *pWord, int iLength)
{
	const char * const *pWords = (this->eLanguage == LANGUAGE_CPP) ? gCppWords : gJsonWords;
	int iFirst = 0;
	int iLast = (this->eLanguage == LANGUAGE_CPP) ? sizeof(gCppWords) / sizeof(gCppWords[0]) - 1
		: (this->eLanguage == LANGUAGE_JSON) ? sizeof(gJsonWords) / sizeof(gJsonWords[0]) - 1 : -1;
	while(iFirst <= iLast)
	{
		const int iMiddle = (iFirst + iLast) / 2;
		int iCompare = strncmp(pWord, pWords[iMiddle], iLength);
		iCompare = (iCompare == 0 && pWords[iMiddle][iLength]) ? -1 : iCompare;
		if(iCompare == 0)
		{
			return true;
		}
		if(iCompare < 0)
		{
			iLast = iMiddle - 1;
		}
		else{
			iFirst = iMiddle + 1;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CodeHighlighter::HighlightLine(const char *pText, int iLength, int iState, byte *pKinds)
{
	const bool bC = this->eLanguage == LANGUAGE_CPP || this->eLanguage == LANGUAGE_GAS;
	const bool bGoesOn = iLength > 0 && pText[iLength - 1] == '\\';
	int iPos = 0;
	bool bFirst = true;			//Only spaces before.
	bool bInclude = false;		//<...> is a file.
	while(iPos < iLength)
	{
		const int iStart = iPos;
		const char cChar = pText[iPos];
		const char cNext = (iPos + 1 < iLength) ? pText[iPos + 1] : '\0';
		int iKind = SYNTAX_TEXT;
		if(iState == STATE_LINECOMMENT)
		{
			iKind = SYNTAX_COMMENT;
			iPos = iLength;
		}
		else if(iState == STATE_STRING)
		{
			iState = 0;
			iKind = SYNTAX_STRING;
			iPos = StringEnd(pText, iLength, iPos, '"');
			if(iPos == iLength && bGoesOn)
			{
				iState = STATE_STRING;
			}
		}
		else if(iState != 0)
		{
			iKind = (iState == STATE_COMMENT) ? SYNTAX_COMMENT : SYNTAX_STRING;
			iPos = FindEnd(pText, iLength, iPos, &iState);
		}
		else if((bC && cChar == '/' && cNext == '/') || (this->eLanguage == LANGUAGE_NASM && cChar == ';') || (this->eLanguage == LANGUAGE_GAS && cChar == '#'))
		{
			iKind = SYNTAX_COMMENT;
			iPos = iLength;
			iState = (cChar == '/') ? STATE_LINECOMMENT : 0;
		}
		else if(bC && cChar == '/' && cNext == '*')
		{
			iState = STATE_COMMENT;
			iKind = SYNTAX_COMMENT;
			iPos = FindEnd(pText, iLength, iPos + 2, &iState);
		}
		else if(cChar == '"' || (cChar == '\'' && this->eLanguage != LANGUAGE_JSON) || (cChar == '<' && bInclude))
		{
			iKind = SYNTAX_STRING;
			iPos = StringEnd(pText, iLength, iPos + 1, (cChar == '<') ? '>' : cChar);
			if(cChar == '"' && iPos == iLength && bGoesOn && bC)
			{
				iState = STATE_STRING;
			}
		}
		else if(cChar == '#' && bFirst && this->eLanguage == LANGUAGE_CPP)
		{
			//The directive with its "#". What comes after it is C.
			for(iPos++; iPos < iLength && (pText[iPos] == ' ' || pText[iPos] == '\t'); iPos++)
			{
			}
			const int iName = iPos;
			for(; iPos < iLength && IsNameChar(pText[iPos]); iPos++)
			{
			}
			iKind = SYNTAX_NAME;
			bInclude = iPos - iName >= 7 && strncmp(pText + iName, "include", 7) == 0;
		}
		else if(cChar == '%' && this->eLanguage == LANGUAGE_NASM && IsNameChar(cNext) && !IsDigit(cNext))
		{
			for(iPos++; iPos < iLength && IsNameChar(pText[iPos]); iPos++)
			{
			}
			iKind = SYNTAX_NAME;
		}
		else if(IsDigit(cChar) || (cChar == '.' && IsDigit(cNext)))
		{
			iKind = SYNTAX_NUMBER;
			iPos = NumberEnd(pText, iLength, iPos);
		}
		else if(IsNameChar(cChar) || (cChar == '.' && this->eLanguage == LANGUAGE_GAS && IsNameChar(cNext)))
		{
			for(iPos++; iPos < iLength && IsNameChar(pText[iPos]); iPos++)
			{
			}
			const int iName = (iPos < iLength && pText[iPos] == '"' && pText[iPos - 1] == 'R' && iPos - iStart <= 3) ? RawName(pText, iLength, iPos + 1, '(') : -1;
			if(iName >= 0 && this->eLanguage == LANGUAGE_CPP)
			{
				iState = HashOf(pText + iPos + 1, iName);
				iKind = SYNTAX_STRING;
				iPos = FindEnd(pText, iLength, iPos + iName + 2, &iState);
			}
			else if(cChar == '.')
			{
				iKind = SYNTAX_NAME; //A directive of as.
			}
			else if(this->IsKeyword(pText + iStart, iPos - iStart))
			{
				iKind = SYNTAX_KEYWORD;
			}
		}
		else{
			iPos++;
		}
		bFirst = bFirst && (cChar == ' ' || cChar == '\t');
		if(iKind != SYNTAX_TEXT)
		{
			memset(pKinds + iStart, iKind, iPos - iStart);
		}
	}
	return (iState == STATE_LINECOMMENT && !bGoesOn) ? 0 : iState;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Has(const char *pText, int iLength, const char *sFind)
{
	const int iFind = strlen(sFind);
	for(int iAt = 0; iAt + iFind <= iLength; iAt++)
	{
		if(strncmp(pText + iAt, sFind, iFind) == 0)
		{
			return true;
		}
	}
	return false;
}

int OutputHighlighter::HighlightLine(const char *pText, int iLength, int iState, byte *pKinds)
{
	const int iKind = (Has(pText, iLength, "error: ") || Has(pText, iLength, "undefined reference to")) ? SYNTAX_STRING
		: Has(pText, iLength, "warning: ") ? SYNTAX_NAME : (iLength > 4 && strncmp(pText, "----", 4) == 0) ? SYNTAX_KEYWORD : SYNTAX_TEXT;
	memset(pKinds, iKind, iLength);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

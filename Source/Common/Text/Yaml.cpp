////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DATA_YAML_CPP_
#define _DATA_YAML_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    YAML, the part that settings files use:
        - mappings (key: value) and sequences (- item), nested by indenting with spaces;
        - values plain, in 'single' or "double" quotes, or block text after | or > (with - or + after it);
        - [a, b] and {a: 1, b: 2}, on one line;
        - comments, and --- and ... around the document. Only the first document is read.
    Not: anchors (&a), aliases (*a) and tags (!tag), which fail with DATA_ERROR_UNSUPPORTED; ? keys; a value that goes
        on over more lines without | or >, or in quotes or brackets over more lines.

    Values stay text, as they were written: true, 12 and 1.5 too. An empty value, ~ and null have no text.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "TextParser.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct YamlLine {
	const char *pBegin;		//The start of the line.
	const char *pStart;		//After the spaces that indent it.
	const char *pEnd;		//Before a comment and the spaces at the end.
	const char *pRawEnd;	//Before the line break, for block text.
	uint uIndent;			//pStart - pBegin, or the column of what follows "- ".
	uint uLine;
	bool bBlank;			//Nothing but spaces and a comment.
	bool bTab;				//A tab in the spaces that indent it.
};

struct Yaml {
	DataParser *p;
	YamlLine *pLines;
	uint uCount;			//The lines of the document.
	uint uAt;				//The line it reads now.

	bool Fail(uint uCode) { return this->p->Fail(uCode, (this->uAt < this->uCount) ? this->pLines[this->uAt].uLine : this->p->uLine); }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsSpace(char c)
{
	return c == ' ' || c == '\t';
}

//Where a comment starts on the line, or pEnd: a # after a space or at the start, outside of quotes.
static const char *FindComment(const char *pStart, const char *pEnd)
{
	char cQuote = 0;
	for(const char *p = pStart; p < pEnd; p++)
	{
		const bool bTokenStart = (p == pStart) || IsSpace(p[-1]) || p[-1] == '[' || p[-1] == '{' || p[-1] == ',' || p[-1] == ':';
		if(cQuote == '"')
		{
			if(*p == '\\' && p + 1 < pEnd) p++;
			else if(*p == '"') cQuote = 0;
		}
		else if(cQuote == '\'')
		{
			if(*p == '\'' && p + 1 < pEnd && p[1] == '\'') p++;
			else if(*p == '\'') cQuote = 0;
		}
		else if((*p == '"' || *p == '\'') && bTokenStart)
		{
			cQuote = *p;
		}
		else if(*p == '#' && ((p == pStart) || IsSpace(p[-1])))
		{
			return p;
		}
	}
	return pEnd;
}

//Splits the text into lines. False if there is no memory.
static bool SplitLines(Yaml *y)
{
	DataParser *p = y->p;
	uint uLines = 1;
	for(const char *pAt = p->pText; pAt < p->pEnd; pAt++)
	{
		if(*pAt == '\n') uLines++;
	}
	y->pLines = (YamlLine *)calloc(uLines, sizeof(YamlLine));
	if(!y->pLines)
	{
		return p->Fail(DATA_ERROR_MEMORY, 0);
	}

	const char *pAt = p->pText;
	for(uint i = 0; i < uLines; i++)
	{
		YamlLine *pLine = &y->pLines[i];
		pLine->uLine = i + 1;
		pLine->pBegin = pAt;
		while(pAt < p->pEnd && *pAt != '\n')
		{
			pAt++;
		}
		pLine->pRawEnd = (pAt > pLine->pBegin && pAt[-1] == '\r') ? pAt - 1 : pAt;
		if(pAt < p->pEnd)
		{
			pAt++;
		}

		const char *pStart = pLine->pBegin;
		while(pStart < pLine->pRawEnd && IsSpace(*pStart))
		{
			if(*pStart == '\t') pLine->bTab = true;
			pStart++;
		}
		pLine->pStart = pStart;
		pLine->uIndent = pStart - pLine->pBegin;
		const char *pEnd = FindComment(pStart, pLine->pRawEnd);
		while(pEnd > pStart && IsSpace(pEnd[-1]))
		{
			pEnd--;
		}
		pLine->pEnd = pEnd;
		pLine->bBlank = (pEnd == pStart);
	}
	y->uCount = uLines;
	return true;
}

//--- or ... at the start of the line, alone or before a comment.
static bool IsMarker(const YamlLine *pLine, const char *sMarker)
{
	return pLine->uIndent == 0 && pLine->pRawEnd - pLine->pStart >= 3 && strncmp(pLine->pStart, sMarker, 3) == 0
		&& (pLine->pRawEnd - pLine->pStart == 3 || IsSpace(pLine->pStart[3]));
}

//The next line that is not blank, from uAt, or uCount.
static uint NextLine(Yaml *y)
{
	while(y->uAt < y->uCount && y->pLines[y->uAt].bBlank)
	{
		y->uAt++;
	}
	return y->uAt;
}

static bool IsDash(const YamlLine *pLine)
{
	return pLine->pStart < pLine->pEnd && *pLine->pStart == '-' && (pLine->pStart + 1 == pLine->pEnd || IsSpace(pLine->pStart[1]));
}

//The : of "key: value", or NULL when the line is not one.
static const char *FindColon(const char *pStart, const char *pEnd)
{
	const char *p = pStart;
	if(p < pEnd && (*p == '[' || *p == '{'))
	{
		return NULL;
	}
	if(p < pEnd && (*p == '"' || *p == '\''))
	{
		const char cQuote = *p++;
		while(p < pEnd)
		{
			if(cQuote == '"' && *p == '\\' && p + 1 < pEnd) p++;
			else if(cQuote == '\'' && *p == '\'' && p + 1 < pEnd && p[1] == '\'') p++;
			else if(*p == cQuote) break;
			p++;
		}
	}
	for(; p < pEnd; p++)
	{
		if(*p == ':' && (p + 1 == pEnd || IsSpace(p[1])))
		{
			return p;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Values on one line
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A quoted text at *ppAt, into pText; moves past the closing quote.
static bool ReadQuoted(Yaml *y, const char **ppAt, const char *pEnd, DataText *pText)
{
	const char *p = *ppAt;
	const char cQuote = *p++;
	while(true)
	{
		if(p >= pEnd)
		{
			return y->Fail(DATA_ERROR_UNSUPPORTED);	//Quotes over more lines.
		}
		char c = *p++;
		if(c == cQuote)
		{
			if(cQuote == '\'' && p < pEnd && *p == '\'')
			{
				p++;
			}
			else
			{
				*ppAt = p;
				return true;
			}
		}
		else if(c == '\\' && cQuote == '"')
		{
			if(p >= pEnd)
			{
				return y->Fail(DATA_ERROR_SYNTAX);
			}
			uint uDigits = 0;
			switch(c = *p++)
			{
				case '0': c = '\0'; break;
				case 'a': c = '\a'; break;
				case 'b': c = '\b'; break;
				case 't': c = '\t'; break;
				case 'n': c = '\n'; break;
				case 'v': c = '\v'; break;
				case 'f': c = '\f'; break;
				case 'r': c = '\r'; break;
				case 'e': c = 0x1B; break;
				case ' ': case '"': case '/': case '\\': break;
				case 'x': uDigits = 2; break;
				case 'u': uDigits = 4; break;
				case 'U': uDigits = 8; break;
				default: return y->Fail(DATA_ERROR_SYNTAX);
			}
			if(uDigits)
			{
				uint uCode = 0;
				for(uint i = 0; i < uDigits; i++)
				{
					if(p >= pEnd || DataHexDigit(*p) > 15)
					{
						return y->Fail(DATA_ERROR_SYNTAX);
					}
					uCode = (uCode << 4) | DataHexDigit(*p++);
				}
				if(uCode > 0x10FFFF)
				{
					return y->Fail(DATA_ERROR_SYNTAX);
				}
				if(!pText->AddUTF8(uCode)) return y->Fail(DATA_ERROR_MEMORY);
				continue;
			}
		}
		if(!pText->Add(c)) return y->Fail(DATA_ERROR_MEMORY);
	}
}

//A plain value, pStart to pEnd with the spaces at the ends removed. ~ and null have no text.
static bool SetPlain(Yaml *y, DataNode *pNode, const char *pStart, const char *pEnd)
{
	while(pStart < pEnd && IsSpace(*pStart)) pStart++;
	while(pEnd > pStart && IsSpace(pEnd[-1])) pEnd--;
	const uint uLength = pEnd - pStart;
	if(uLength == 0 || (uLength == 1 && *pStart == '~') || (uLength == 4 &&
		(!strncmp(pStart, "null", 4) || !strncmp(pStart, "Null", 4) || !strncmp(pStart, "NULL", 4))))
	{
		return true;
	}
	if(*pStart == '&' || *pStart == '*' || *pStart == '!')
	{
		return y->Fail(DATA_ERROR_UNSUPPORTED);
	}
	return y->p->SetText(pNode, pStart, uLength);
}

static bool SetQuoted(Yaml *y, DataNode *pNode, const char **ppAt, const char *pEnd)
{
	DataText Text;
	Text.Init();
	if(!ReadQuoted(y, ppAt, pEnd, &Text))
	{
		Text.Free();
		return false;
	}
	return y->p->SetText(pNode, &Text);
}

//A key, plain or quoted, into pKey.
static bool ReadKey(Yaml *y, const char *pStart, const char *pEnd, DataText *pKey)
{
	while(pStart < pEnd && IsSpace(*pStart)) pStart++;
	while(pEnd > pStart && IsSpace(pEnd[-1])) pEnd--;
	if(pStart < pEnd && (*pStart == '"' || *pStart == '\''))
	{
		const char *pAt = pStart;
		if(!ReadQuoted(y, &pAt, pEnd, pKey))
		{
			return false;
		}
		return (pAt == pEnd) ? true : y->Fail(DATA_ERROR_SYNTAX);
	}
	if(pStart < pEnd && (*pStart == '?' || *pStart == '&' || *pStart == '*' || *pStart == '!'))
	{
		return y->Fail(DATA_ERROR_UNSUPPORTED);
	}
	return pKey->Add(pStart, pEnd - pStart) ? true : y->Fail(DATA_ERROR_MEMORY);
}

//[...] or {...} at *ppAt, as a new child of pParent; moves past it.
static bool ReadFlow(Yaml *y, DataNode *pParent, const char *sName, uint uNameLength, const char **ppAt, const char *pEnd, uint uDepth)
{
	if(uDepth > DATA_MAX_DEPTH)
	{
		return y->Fail(DATA_ERROR_DEPTH);
	}
	const char *p = *ppAt;
	const bool bObject = (*p == '{');
	const char cClose = bObject ? '}' : ']';
	DataNode *pNode = y->p->Add(pParent, bObject ? DATA_OBJECT : DATA_LIST, sName, uNameLength);
	if(!pNode)
	{
		return false;
	}
	p++;

	while(true)
	{
		while(p < pEnd && IsSpace(*p)) p++;
		if(p >= pEnd)
		{
			return y->Fail(DATA_ERROR_UNSUPPORTED);	//Brackets over more lines.
		}
		if(*p == cClose)
		{
			*ppAt = p + 1;
			return true;
		}

		//The key of {key: value}.
		DataText Key;
		Key.Init();
		if(bObject)
		{
			const char *pKeyEnd = p;
			if(*p == '"' || *p == '\'')
			{
				if(!ReadQuoted(y, &pKeyEnd, pEnd, &Key))
				{
					Key.Free();
					return false;
				}
			}
			else
			{
				while(pKeyEnd < pEnd && *pKeyEnd != ':' && *pKeyEnd != ',' && *pKeyEnd != cClose) pKeyEnd++;
				if(!ReadKey(y, p, pKeyEnd, &Key))
				{
					Key.Free();
					return false;
				}
			}
			p = pKeyEnd;
			while(p < pEnd && IsSpace(*p)) p++;
			if(p < pEnd && *p == ':')
			{
				p++;
				while(p < pEnd && IsSpace(*p)) p++;
			}
		}

		//The value, which can be nothing in {key} or {key: }.
		const char *sItemName = Key.sText ? Key.sText : "";
		bool bRead;
		if(p < pEnd && (*p == '[' || *p == '{'))
		{
			bRead = ReadFlow(y, pNode, sItemName, Key.uLength, &p, pEnd, uDepth + 1);
		}
		else
		{
			DataNode *pItem = y->p->Add(pNode, DATA_VALUE, sItemName, Key.uLength);
			bRead = (pItem != NULL);
			if(bRead && p < pEnd && (*p == '"' || *p == '\''))
			{
				bRead = SetQuoted(y, pItem, &p, pEnd);
			}
			else if(bRead)
			{
				const char *pValue = p;
				while(p < pEnd && *p != ',' && *p != cClose) p++;
				bRead = SetPlain(y, pItem, pValue, p);
			}
		}
		Key.Free();
		if(!bRead)
		{
			return false;
		}

		while(p < pEnd && IsSpace(*p)) p++;
		if(p < pEnd && *p == ',')
		{
			p++;
		}
		else if(p >= pEnd || *p != cClose)
		{
			return y->Fail((p >= pEnd) ? DATA_ERROR_UNSUPPORTED : DATA_ERROR_SYNTAX);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Block text: | and >
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//After | or > at the end of the line uAt. The text is the lines after it that are indented more than iParentIndent.
static bool ReadBlockText(Yaml *y, DataNode *pNode, const char *pHeader, const char *pEnd, int iParentIndent)
{
	const bool bFolded = (*pHeader++ == '>');
	char cChomp = 0;
	if(pHeader < pEnd && (*pHeader == '-' || *pHeader == '+'))
	{
		cChomp = *pHeader++;
	}
	if(pHeader != pEnd)
	{
		return y->Fail(DATA_ERROR_UNSUPPORTED);	//Like |2, an indent that is given.
	}
	y->uAt++;

	//The lines, until one with text that is not indented more. The first with text sets the indent.
	const uint uFirst = y->uAt;
	uint uIndent = 0;
	uint uLast = uFirst;		//After the last line with text.
	while(y->uAt < y->uCount)
	{
		const YamlLine *pLine = &y->pLines[y->uAt];
		if(pLine->pStart != pLine->pRawEnd)
		{
			if(!uIndent)
			{
				if((int)pLine->uIndent <= iParentIndent) break;
				uIndent = pLine->uIndent;
			}
			else if(pLine->uIndent < uIndent) break;
			if(pLine->bTab) return y->Fail(DATA_ERROR_SYNTAX);
			uLast = y->uAt + 1;
		}
		y->uAt++;
	}
	y->uAt = (cChomp == '+') ? y->uAt : uLast;

	DataText Text;
	Text.Init();
	bool bOk = true;
	bool bAfterText = false;
	for(uint i = uFirst; i < uLast && bOk; i++)
	{
		const YamlLine *pLine = &y->pLines[i];
		const bool bEmpty = (pLine->pStart == pLine->pRawEnd);
		const char *pText = bEmpty ? pLine->pRawEnd : pLine->pBegin + uIndent;
		if(!bFolded)
		{
			bOk = Text.Add(pText, pLine->pRawEnd - pText) && Text.Add('\n');
		}
		else if(bEmpty)
		{
			bOk = Text.Add('\n');
			bAfterText = false;
		}
		else
		{
			//A line indented more than the others keeps its line breaks.
			const bool bMore = IsSpace(*pText);
			if(bAfterText)
			{
				bOk = Text.Add(bMore ? '\n' : ' ');
			}
			bOk = bOk && Text.Add(pText, pLine->pRawEnd - pText);
			bAfterText = !bMore;
			if(bMore) bOk = bOk && Text.Add('\n');
		}
	}

	//The line breaks at the end: one (the default), none with -, all of them with +.
	while(bOk && Text.uLength && Text.sText[Text.uLength - 1] == '\n')
	{
		Text.uLength--;
	}
	if(bOk && Text.uLength && cChomp != '-')
	{
		bOk = Text.Add('\n');
	}
	if(bOk && cChomp == '+')
	{
		for(uint i = uLast; i < y->uAt && bOk; i++)
		{
			bOk = Text.Add('\n');
		}
	}
	if(!bOk)
	{
		Text.Free();
		return y->Fail(DATA_ERROR_MEMORY);
	}
	return y->p->SetText(pNode, &Text);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Blocks
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The value after "key:" or "- ", pStart to the end of the line uAt, into pNode. Moves past the lines it reads.
static bool ReadInline(Yaml *y, DataNode *pParent, const char *sName, uint uNameLength, const char *pStart, int iParentIndent, uint uDepth)
{
	const YamlLine *pLine = &y->pLines[y->uAt];
	const char *pEnd = pLine->pEnd;
	if(pStart < pEnd && (*pStart == '[' || *pStart == '{'))
	{
		const char *pAt = pStart;
		if(!ReadFlow(y, pParent, sName, uNameLength, &pAt, pEnd, uDepth))
		{
			return false;
		}
		if(pAt != pEnd)
		{
			return y->Fail(DATA_ERROR_SYNTAX);
		}
		y->uAt++;
		return true;
	}

	DataNode *pNode = y->p->Add(pParent, DATA_VALUE, sName, uNameLength);
	if(!pNode)
	{
		return false;
	}
	if(pStart < pEnd && (*pStart == '|' || *pStart == '>'))
	{
		return ReadBlockText(y, pNode, pStart, pEnd, iParentIndent);
	}
	if(pStart < pEnd && (*pStart == '"' || *pStart == '\''))
	{
		const char *pAt = pStart;
		if(!SetQuoted(y, pNode, &pAt, pEnd))
		{
			return false;
		}
		if(pAt != pEnd)
		{
			return y->Fail(DATA_ERROR_SYNTAX);
		}
		y->uAt++;
		return true;
	}
	if(!SetPlain(y, pNode, pStart, pEnd))
	{
		return false;
	}
	y->uAt++;
	return true;
}

static bool ReadBlock(Yaml *y, DataNode *pNode, uint uDepth);

//The value of a key or an item, starting on the line after it: indented more than iIndent, or a sequence at the same
//indent after a key. Nothing there is null.
static bool ReadBelow(Yaml *y, DataNode *pParent, const char *sName, uint uNameLength, int iIndent, bool bKey, uint uDepth)
{
	y->uAt++;
	const uint uNext = NextLine(y);
	const YamlLine *pLine = (uNext < y->uCount) ? &y->pLines[uNext] : NULL;
	if(pLine && ((int)pLine->uIndent > iIndent || (bKey && (int)pLine->uIndent == iIndent && IsDash(pLine))))
	{
		if(pLine->bTab)
		{
			return y->Fail(DATA_ERROR_SYNTAX);
		}
		if(!IsDash(pLine) && !FindColon(pLine->pStart, pLine->pEnd))
		{
			return ReadInline(y, pParent, sName, uNameLength, pLine->pStart, iIndent, uDepth + 1);
		}
		DataNode *pNode = y->p->Add(pParent, DATA_VALUE, sName, uNameLength);
		return pNode && ReadBlock(y, pNode, uDepth + 1);
	}
	return y->p->Add(pParent, DATA_VALUE, sName, uNameLength) != NULL;	//null
}

//A mapping or a sequence, from the line uAt, which is not blank.
static bool ReadBlock(Yaml *y, DataNode *pNode, uint uDepth)
{
	if(uDepth > DATA_MAX_DEPTH)
	{
		return y->Fail(DATA_ERROR_DEPTH);
	}
	YamlLine *pFirst = &y->pLines[y->uAt];
	const uint uIndent = pFirst->uIndent;

	if(IsDash(pFirst))
	{
		DataParser::SetKind(pNode, DATA_LIST);
		while(true)
		{
			const uint uNext = NextLine(y);
			if(uNext >= y->uCount || y->pLines[uNext].uIndent < uIndent || !IsDash(&y->pLines[uNext]))
			{
				break;
			}
			YamlLine *pLine = &y->pLines[uNext];
			if(pLine->bTab || pLine->uIndent != uIndent)
			{
				return y->Fail(DATA_ERROR_SYNTAX);
			}
			const char *pRest = pLine->pStart + 1;
			while(pRest < pLine->pEnd && IsSpace(*pRest)) pRest++;
			if(pRest == pLine->pEnd)
			{
				if(!ReadBelow(y, pNode, "", 0, uIndent, false, uDepth)) return false;
			}
			else if((*pRest == '-' && (pRest + 1 == pLine->pEnd || IsSpace(pRest[1]))) || FindColon(pRest, pLine->pEnd))
			{
				//"- - a" or "- key: value": the rest of the line starts a block at its own column, and the lines
				//after it that line up with it belong to it.
				pLine->pStart = pRest;
				pLine->uIndent = pRest - pLine->pBegin;
				DataNode *pItem = y->p->Add(pNode, DATA_VALUE, "", 0);
				if(!pItem || !ReadBlock(y, pItem, uDepth + 1)) return false;
			}
			else if(!ReadInline(y, pNode, "", 0, pRest, uIndent, uDepth + 1))
			{
				return false;
			}
		}
	}
	else if(FindColon(pFirst->pStart, pFirst->pEnd))
	{
		DataParser::SetKind(pNode, DATA_OBJECT);
		while(true)
		{
			const uint uNext = NextLine(y);
			if(uNext >= y->uCount || y->pLines[uNext].uIndent < uIndent)
			{
				break;
			}
			const YamlLine *pLine = &y->pLines[uNext];
			const char *pColon = FindColon(pLine->pStart, pLine->pEnd);
			if(pLine->bTab || pLine->uIndent != uIndent || !pColon)
			{
				return y->Fail(DATA_ERROR_SYNTAX);
			}

			DataText Key;
			Key.Init();
			if(!ReadKey(y, pLine->pStart, pColon, &Key))
			{
				Key.Free();
				return false;
			}
			const char *pRest = pColon + 1;
			while(pRest < pLine->pEnd && IsSpace(*pRest)) pRest++;
			const char *sKey = Key.sText ? Key.sText : "";
			const bool bRead = (pRest == pLine->pEnd) ? ReadBelow(y, pNode, sKey, Key.uLength, uIndent, true, uDepth)
				: ReadInline(y, pNode, sKey, Key.uLength, pRest, uIndent, uDepth + 1);
			Key.Free();
			if(!bRead)
			{
				return false;
			}
		}
	}
	else
	{
		return y->Fail(DATA_ERROR_SYNTAX);	//The callers only start a block at "- " or "key:".
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ParseYAML(DataParser *p, DataNode *pDocument)
{
	Yaml y;
	y.p = p;
	y.pLines = NULL;
	y.uCount = 0;
	y.uAt = 0;
	if(!SplitLines(&y))
	{
		return false;
	}

	//Directives (%YAML) before ---, and where the document ends: the next --- or ...
	uint uStart = 0;
	for(uint i = 0; i < y.uCount; i++)
	{
		const YamlLine *pLine = &y.pLines[i];
		if(IsMarker(pLine, "---"))
		{
			uStart = i + 1;
			break;
		}
		if(!pLine->bBlank && *pLine->pStart != '%')
		{
			break;
		}
	}
	for(uint i = uStart; i < y.uCount; i++)
	{
		if(IsMarker(&y.pLines[i], "---") || IsMarker(&y.pLines[i], "..."))
		{
			y.uCount = i;
			break;
		}
	}
	if(uStart && IsMarker(&y.pLines[uStart - 1], "---") && y.pLines[uStart - 1].pEnd - y.pLines[uStart - 1].pStart > 3)
	{
		free(y.pLines);
		return p->Fail(DATA_ERROR_UNSUPPORTED, uStart);	//"--- value"
	}

	y.uAt = uStart;
	bool bRead = true;
	if(NextLine(&y) < y.uCount)
	{
		const YamlLine *pFirst = &y.pLines[y.uAt];
		if(IsDash(pFirst) || FindColon(pFirst->pStart, pFirst->pEnd))
		{
			bRead = ReadBlock(&y, pDocument, 1);
		}
		else if(*pFirst->pStart == '[' || *pFirst->pStart == '{')
		{
			//[...] or {...} alone: its items or members are those of the document.
			const char *pAt = pFirst->pStart;
			bRead = ReadFlow(&y, pDocument, "", 0, &pAt, pFirst->pEnd, 1);
			if(bRead && pAt != pFirst->pEnd)
			{
				bRead = y.Fail(DATA_ERROR_SYNTAX);
			}
			if(bRead)
			{
				DataParser::Adopt(pDocument);
				y.uAt++;
			}
		}
		else
		{
			bRead = ReadInline(&y, pDocument, "", 0, pFirst->pStart, -1, 1);	//A value alone: [0].
		}
		if(bRead && NextLine(&y) < y.uCount)
		{
			bRead = y.Fail(DATA_ERROR_SYNTAX);	//Indented less than the first line.
		}
	}
	free(y.pLines);
	return bRead;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

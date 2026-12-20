////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DATA_JSON_CPP_
#define _DATA_JSON_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    JSON (RFC 8259), all of it. Numbers stay text, as they were written; true and false too. null has no text.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "TextParser.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SkipSpace(DataParser *p)
{
	while(p->pText < p->pEnd)
	{
		const char c = *p->pText;
		if(c == '\n')
		{
			p->uLine++;
		}
		else if(c != ' ' && c != '\t' && c != '\r')
		{
			break;
		}
		p->pText++;
	}
}

//Four hex digits after \u.
static bool ReadHex4(DataParser *p, uint *pValue)
{
	if(p->pEnd - p->pText < 4)
	{
		return false;
	}
	*pValue = 0;
	for(int i = 0; i < 4; i++)
	{
		const uint uDigit = DataHexDigit(*p->pText++);
		if(uDigit > 15)
		{
			return false;
		}
		*pValue = (*pValue << 4) | uDigit;
	}
	return true;
}

//A string, at its opening quote, into pText.
static bool ReadString(DataParser *p, DataText *pText)
{
	p->pText++;
	while(true)
	{
		if(p->pText >= p->pEnd)
		{
			return p->Fail(DATA_ERROR_SYNTAX);
		}
		const char c = *p->pText++;
		if(c == '"')
		{
			return true;
		}
		if((byte)c < 0x20)
		{
			return p->Fail(DATA_ERROR_SYNTAX);	//Also a line break: strings are on one line.
		}
		if(c != '\\')
		{
			if(!pText->Add(c)) return p->Fail(DATA_ERROR_MEMORY);
			continue;
		}

		if(p->pText >= p->pEnd)
		{
			return p->Fail(DATA_ERROR_SYNTAX);
		}
		char cOut;
		switch(*p->pText++)
		{
			case '"': cOut = '"'; break;
			case '\\': cOut = '\\'; break;
			case '/': cOut = '/'; break;
			case 'b': cOut = '\b'; break;
			case 'f': cOut = '\f'; break;
			case 'n': cOut = '\n'; break;
			case 'r': cOut = '\r'; break;
			case 't': cOut = '\t'; break;
			case 'u':
			{
				uint uCode;
				if(!ReadHex4(p, &uCode))
				{
					return p->Fail(DATA_ERROR_SYNTAX);
				}
				//A pair of surrogates is one character above 0xFFFF.
				if(uCode >= 0xD800 && uCode <= 0xDBFF && p->pEnd - p->pText >= 6 && p->pText[0] == '\\' && p->pText[1] == 'u')
				{
					const char *pBack = p->pText;
					uint uLow;
					p->pText += 2;
					if(ReadHex4(p, &uLow) && uLow >= 0xDC00 && uLow <= 0xDFFF)
					{
						uCode = 0x10000 + ((uCode - 0xD800) << 10) + (uLow - 0xDC00);
					}
					else
					{
						p->pText = pBack;
					}
				}
				if(!pText->AddUTF8(uCode)) return p->Fail(DATA_ERROR_MEMORY);
				continue;
			}
			default:
				return p->Fail(DATA_ERROR_SYNTAX);
		}
		if(!pText->Add(cOut)) return p->Fail(DATA_ERROR_MEMORY);
	}
}

static bool IsDigit(DataParser *p)
{
	return p->pText < p->pEnd && *p->pText >= '0' && *p->pText <= '9';
}

//-12.5e3: checked, and kept as it is.
static bool ReadNumber(DataParser *p, DataNode *pNode)
{
	const char *pStart = p->pText;
	if(*p->pText == '-')
	{
		p->pText++;
	}
	if(!IsDigit(p))
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}
	if(*p->pText == '0')
	{
		p->pText++;
	}
	else
	{
		while(IsDigit(p)) p->pText++;
	}
	if(p->pText < p->pEnd && *p->pText == '.')
	{
		p->pText++;
		if(!IsDigit(p)) return p->Fail(DATA_ERROR_SYNTAX);
		while(IsDigit(p)) p->pText++;
	}
	if(p->pText < p->pEnd && (*p->pText == 'e' || *p->pText == 'E'))
	{
		p->pText++;
		if(p->pText < p->pEnd && (*p->pText == '+' || *p->pText == '-')) p->pText++;
		if(!IsDigit(p)) return p->Fail(DATA_ERROR_SYNTAX);
		while(IsDigit(p)) p->pText++;
	}
	return p->SetText(pNode, pStart, p->pText - pStart);
}

//true, false or null.
static bool ReadWord(DataParser *p, DataNode *pNode)
{
	static const char *sWords[] = {"true", "false", "null"};
	for(int i = 0; i < 3; i++)
	{
		const uint uLength = strlen(sWords[i]);
		if((uint)(p->pEnd - p->pText) >= uLength && strncmp(p->pText, sWords[i], uLength) == 0)
		{
			p->pText += uLength;
			return (i == 2) ? true : p->SetText(pNode, sWords[i], uLength);
		}
	}
	return p->Fail(DATA_ERROR_SYNTAX);
}

static bool ReadValue(DataParser *p, DataNode *pParent, const char *sName, uint uNameLength, uint uDepth);

//An object or an array, at its { or [, into pNode.
static bool ReadContainer(DataParser *p, DataNode *pNode, uint uDepth)
{
	const bool bObject = (*p->pText == '{');
	const char cClose = bObject ? '}' : ']';
	p->pText++;
	SkipSpace(p);
	if(p->pText < p->pEnd && *p->pText == cClose)
	{
		p->pText++;
		return true;
	}

	while(true)
	{
		SkipSpace(p);
		if(bObject)
		{
			if(p->pText >= p->pEnd || *p->pText != '"')
			{
				return p->Fail(DATA_ERROR_SYNTAX);
			}
			DataText Name;
			Name.Init();
			bool bRead = ReadString(p, &Name);
			if(bRead)
			{
				SkipSpace(p);
				bRead = (p->pText < p->pEnd && *p->pText == ':') ? true : p->Fail(DATA_ERROR_SYNTAX);
			}
			if(bRead)
			{
				p->pText++;
				bRead = ReadValue(p, pNode, Name.sText ? Name.sText : "", Name.uLength, uDepth + 1);
			}
			Name.Free();
			if(!bRead)
			{
				return false;
			}
		}
		else if(!ReadValue(p, pNode, "", 0, uDepth + 1))
		{
			return false;
		}

		SkipSpace(p);
		if(p->pText >= p->pEnd)
		{
			return p->Fail(DATA_ERROR_SYNTAX);
		}
		const char c = *p->pText++;
		if(c == cClose)
		{
			return true;
		}
		if(c != ',')
		{
			return p->Fail(DATA_ERROR_SYNTAX);
		}
	}
}

//Any value, as a new child of pParent.
static bool ReadValue(DataParser *p, DataNode *pParent, const char *sName, uint uNameLength, uint uDepth)
{
	if(uDepth > DATA_MAX_DEPTH)
	{
		return p->Fail(DATA_ERROR_DEPTH);
	}
	SkipSpace(p);
	if(p->pText >= p->pEnd)
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}

	const char c = *p->pText;
	const uint uKind = (c == '{') ? DATA_OBJECT : (c == '[') ? DATA_LIST : DATA_VALUE;
	DataNode *pNode = p->Add(pParent, uKind, sName, uNameLength);
	if(!pNode)
	{
		return false;
	}
	if(uKind != DATA_VALUE)
	{
		return ReadContainer(p, pNode, uDepth);
	}
	if(c == '"')
	{
		DataText Text;
		Text.Init();
		if(!ReadString(p, &Text))
		{
			Text.Free();
			return false;
		}
		return p->SetText(pNode, &Text);
	}
	if(c == '-' || (c >= '0' && c <= '9'))
	{
		return ReadNumber(p, pNode);
	}
	return ReadWord(p, pNode);
}

//The document gets what is at the top: the members of an object, or the items of an array. A single value at the
//top is its only child.
bool ParseJSON(DataParser *p, DataNode *pDocument)
{
	SkipSpace(p);
	if(p->pText < p->pEnd && (*p->pText == '{' || *p->pText == '['))
	{
		DataParser::SetKind(pDocument, (*p->pText == '{') ? DATA_OBJECT : DATA_LIST);
		if(!ReadContainer(p, pDocument, 1))
		{
			return false;
		}
	}
	else if(!ReadValue(p, pDocument, "", 0, 1))
	{
		return false;
	}
	SkipSpace(p);
	return (p->pText == p->pEnd) ? true : p->Fail(DATA_ERROR_SYNTAX);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

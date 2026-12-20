////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DATA_XML_CPP_
#define _DATA_XML_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    XML, only what is needed to read values: elements, attributes, text, CDATA, and the entities &lt; &gt; &amp; &quot;
        &apos; and &#...;. It skips the declaration <?xml ...?>, other <?...?>, comments and <!DOCTYPE ...>, and does
        nothing with what a DOCTYPE defines. Names with a prefix, like "x:name", are kept as they are. An entity that
        it does not know stays as it was written.

    An element is a child of its parent, with its attributes as children named "@name" before its own elements. Its
        text is everything between its tags that is not an element, with the spaces and line breaks at both ends
        removed, "" when there is none.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "DataParser.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool AtText(DataParser *p, const char *sText)
{
	const uint uLength = strlen(sText);
	return (uint)(p->pEnd - p->pText) >= uLength && strncmp(p->pText, sText, uLength) == 0;
}

static void Step(DataParser *p)
{
	if(*p->pText++ == '\n')
	{
		p->uLine++;
	}
}

static void SkipSpace(DataParser *p)
{
	while(p->pText < p->pEnd && (*p->pText == ' ' || *p->pText == '\t' || *p->pText == '\r' || *p->pText == '\n'))
	{
		Step(p);
	}
}

//Past sEnd. False when the text ends before it.
static bool SkipPast(DataParser *p, const char *sEnd)
{
	while(p->pText < p->pEnd)
	{
		if(AtText(p, sEnd))
		{
			p->pText += strlen(sEnd);
			return true;
		}
		Step(p);
	}
	return p->Fail(DATA_ERROR_SYNTAX);
}

//<!DOCTYPE ...>, which can have [...] with more <...> in it.
static bool SkipDoctype(DataParser *p)
{
	uint uBrackets = 0;
	while(p->pText < p->pEnd)
	{
		const char c = *p->pText;
		Step(p);
		if(c == '[') uBrackets++;
		else if(c == ']' && uBrackets) uBrackets--;
		else if(c == '>' && !uBrackets) return true;
	}
	return p->Fail(DATA_ERROR_SYNTAX);
}

//Comments, <?...?> and <!DOCTYPE>, outside of the root element.
static bool SkipMisc(DataParser *p)
{
	while(true)
	{
		SkipSpace(p);
		if(AtText(p, "<?"))
		{
			if(!SkipPast(p, "?>")) return false;
		}
		else if(AtText(p, "<!--"))
		{
			if(!SkipPast(p, "-->")) return false;
		}
		else if(AtText(p, "<!DOCTYPE"))
		{
			if(!SkipDoctype(p)) return false;
		}
		else
		{
			return true;
		}
	}
}

static bool IsNameEnd(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '/' || c == '>' || c == '=' || c == '<';
}

static uint NameLength(DataParser *p)
{
	const char *pName = p->pText;
	while(pName < p->pEnd && !IsNameEnd(*pName) && *pName != '"' && *pName != '\'')
	{
		pName++;
	}
	return pName - p->pText;
}

//At &: adds what the entity stands for.
static bool AddEntity(DataParser *p, DataText *pText)
{
	static const char *sNames[] = {"&lt;", "&gt;", "&amp;", "&quot;", "&apos;"};
	static const char sChars[] = {'<', '>', '&', '"', '\''};
	for(int i = 0; i < 5; i++)
	{
		if(AtText(p, sNames[i]))
		{
			p->pText += strlen(sNames[i]);
			return pText->Add(sChars[i]) ? true : p->Fail(DATA_ERROR_MEMORY);
		}
	}

	if(AtText(p, "&#"))
	{
		const char *pAt = p->pText + 2;
		const uint uBase = (pAt < p->pEnd && (*pAt == 'x' || *pAt == 'X')) ? 16 : 10;
		if(uBase == 16)
		{
			pAt++;
		}
		uint uCode = 0;
		const char *pDigits = pAt;
		while(pAt < p->pEnd && DataHexDigit(*pAt) < uBase && uCode <= 0x10FFFF)
		{
			uCode = uCode * uBase + DataHexDigit(*pAt++);
		}
		if(pAt > pDigits && pAt < p->pEnd && *pAt == ';' && uCode && uCode <= 0x10FFFF)
		{
			p->pText = pAt + 1;
			return pText->AddUTF8(uCode) ? true : p->Fail(DATA_ERROR_MEMORY);
		}
	}

	p->pText++;
	return pText->Add('&') ? true : p->Fail(DATA_ERROR_MEMORY);
}

//name="value" or name='value', after the name of the element.
static bool ReadAttribute(DataParser *p, DataNode *pElement)
{
	const uint uNameLength = NameLength(p);
	if(!uNameLength)
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}
	DataText Text;
	Text.Init();
	bool bRead = Text.Add('@') && Text.Add(p->pText, uNameLength);
	DataNode *pAttribute = bRead ? p->Add(pElement, DATA_VALUE, Text.sText, Text.uLength) : NULL;
	Text.Free();
	if(!pAttribute)
	{
		return p->Fail(DATA_ERROR_MEMORY);
	}
	p->pText += uNameLength;

	SkipSpace(p);
	if(p->pText >= p->pEnd || *p->pText != '=')
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}
	p->pText++;
	SkipSpace(p);
	if(p->pText >= p->pEnd || (*p->pText != '"' && *p->pText != '\''))
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}
	const char cQuote = *p->pText++;
	while(true)
	{
		if(p->pText >= p->pEnd || *p->pText == '<')
		{
			Text.Free();
			return p->Fail(DATA_ERROR_SYNTAX);
		}
		if(*p->pText == cQuote)
		{
			p->pText++;
			return p->SetText(pAttribute, &Text);
		}
		if(*p->pText == '&')
		{
			if(!AddEntity(p, &Text))
			{
				Text.Free();
				return false;
			}
		}
		else
		{
			if(!Text.Add(*p->pText))
			{
				Text.Free();
				return p->Fail(DATA_ERROR_MEMORY);
			}
			Step(p);
		}
	}
}

static bool ReadElement(DataParser *p, DataNode *pParent, uint uDepth);

//What is between the tags, up to and past the end tag.
static bool ReadContent(DataParser *p, DataNode *pElement, const char *pName, uint uNameLength, DataText *pText, uint uDepth)
{
	while(true)
	{
		if(p->pText >= p->pEnd)
		{
			return p->Fail(DATA_ERROR_SYNTAX);
		}
		if(*p->pText == '&')
		{
			if(!AddEntity(p, pText)) return false;
		}
		else if(*p->pText != '<')
		{
			if(!pText->Add(*p->pText)) return p->Fail(DATA_ERROR_MEMORY);
			Step(p);
		}
		else if(AtText(p, "</"))
		{
			p->pText += 2;
			if(NameLength(p) != uNameLength || strncmp(p->pText, pName, uNameLength) != 0)
			{
				return p->Fail(DATA_ERROR_SYNTAX);	//Not the end of this element.
			}
			p->pText += uNameLength;
			SkipSpace(p);
			if(p->pText >= p->pEnd || *p->pText != '>')
			{
				return p->Fail(DATA_ERROR_SYNTAX);
			}
			p->pText++;
			return true;
		}
		else if(AtText(p, "<!--"))
		{
			if(!SkipPast(p, "-->")) return false;
		}
		else if(AtText(p, "<![CDATA["))
		{
			p->pText += 9;
			const char *pStart = p->pText;
			const uint uLine = p->uLine;
			if(!SkipPast(p, "]]>"))
			{
				return p->Fail(DATA_ERROR_SYNTAX, uLine);
			}
			if(!pText->Add(pStart, p->pText - 3 - pStart)) return p->Fail(DATA_ERROR_MEMORY);
		}
		else if(AtText(p, "<?"))
		{
			if(!SkipPast(p, "?>")) return false;
		}
		else if(AtText(p, "<!"))
		{
			return p->Fail(DATA_ERROR_UNSUPPORTED);
		}
		else
		{
			if(!ReadElement(p, pElement, uDepth + 1)) return false;
			DataParser::SetKind(pElement, DATA_OBJECT);
		}
	}
}

//An element, at its <, as a new child of pParent.
static bool ReadElement(DataParser *p, DataNode *pParent, uint uDepth)
{
	if(uDepth > DATA_MAX_DEPTH)
	{
		return p->Fail(DATA_ERROR_DEPTH);
	}
	p->pText++;
	const char *pName = p->pText;
	const uint uNameLength = NameLength(p);
	if(!uNameLength)
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}
	DataNode *pElement = p->Add(pParent, DATA_VALUE, pName, uNameLength);
	if(!pElement)
	{
		return false;
	}
	p->pText += uNameLength;

	while(true)
	{
		SkipSpace(p);
		if(p->pText >= p->pEnd)
		{
			return p->Fail(DATA_ERROR_SYNTAX);
		}
		if(AtText(p, "/>"))
		{
			p->pText += 2;
			return p->SetText(pElement, "", 0);
		}
		if(*p->pText == '>')
		{
			p->pText++;
			break;
		}
		if(!ReadAttribute(p, pElement))
		{
			return false;
		}
		DataParser::SetKind(pElement, DATA_OBJECT);
	}

	DataText Text;
	Text.Init();
	if(!ReadContent(p, pElement, pName, uNameLength, &Text, uDepth))
	{
		Text.Free();
		return false;
	}
	Text.Trim();
	return p->SetText(pElement, &Text);
}

bool ParseXML(DataParser *p, DataNode *pDocument)
{
	if(!SkipMisc(p))
	{
		return false;
	}
	if(p->pText >= p->pEnd || *p->pText != '<')
	{
		return p->Fail(DATA_ERROR_SYNTAX);
	}
	if(!ReadElement(p, pDocument, 1) || !SkipMisc(p))
	{
		return false;
	}
	return (p->pText == p->pEnd) ? true : p->Fail(DATA_ERROR_SYNTAX);	//Only one root element.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

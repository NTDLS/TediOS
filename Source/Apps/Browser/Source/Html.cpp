////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_HTML_CPP_
#define _BROWSER_HTML_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Html.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Html.h"
#include "HtmlTables.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLOCK_SIZE			65536
#define MAX_DEPTH			96		//Deeper elements become children of this one: the layout calls itself for each level.
#define MAX_NAME			24

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HtmlDocument::HtmlDocument(void)
{
	this->pBlocks = NULL;
	this->pRoot = NULL;
	this->pBody = NULL;
	this->sTitle = "";
	this->sBase = "";
}

HtmlDocument::~HtmlDocument(void)
{
	while(this->pBlocks)
	{
		BLOCK *pNext = this->pBlocks->pNext;
		free(this->pBlocks);
		this->pBlocks = pNext;
	}
}

void *HtmlDocument::Allocate(uint uBytes)
{
	uBytes = (uBytes + 7) & ~7;
	if(!this->pBlocks || this->pBlocks->uSize - this->pBlocks->uUsed < uBytes)
	{
		const uint uSize = (uBytes > BLOCK_SIZE) ? uBytes : BLOCK_SIZE;
		BLOCK *pBlock = (BLOCK *)calloc(1, sizeof(BLOCK) + uSize);
		if(!pBlock)
		{
			return NULL;
		}
		pBlock->uSize = uSize;
		pBlock->pNext = this->pBlocks;
		this->pBlocks = pBlock;
	}
	void *pResult = (byte *)(this->pBlocks + 1) + this->pBlocks->uUsed;
	this->pBlocks->uUsed += uBytes;
	return pResult;
}

HTMLNODE *HtmlDocument::NextSkip(HTMLNODE *pNode, HTMLNODE *pTop)
{
	while(pNode && pNode != pTop)
	{
		if(pNode->pNext)
		{
			return pNode->pNext;
		}
		pNode = pNode->pParent;
	}
	return NULL;
}

HTMLNODE *HtmlDocument::Next(HTMLNODE *pNode, HTMLNODE *pTop)
{
	return pNode->pFirst ? pNode->pFirst : NextSkip(pNode, pTop);
}

const char *HtmlDocument::Attribute(const HTMLNODE *pNode, const char *sName)
{
	for(const HTMLATTRIBUTE *pAttribute = pNode->pAttributes; pAttribute; pAttribute = pAttribute->pNext)
	{
		if(strcmp(pAttribute->sName, sName) == 0)
		{
			return pAttribute->sValue;
		}
	}
	return NULL;
}

int HtmlDocument::Number(const HTMLNODE *pNode, const char *sName, int iDefault)
{
	const char *sValue = Attribute(pNode, sName);
	return (sValue && (isdigit(sValue[0]) || (sValue[0] == '-' && isdigit(sValue[1])))) ? atoi(sValue) : iDefault;
}

void HtmlDocument::AddText(HTMLNODE *pNode, TextBuffer *pOut)
{
	for(HTMLNODE *pAt = pNode; pAt; pAt = Next(pAt, pNode))
	{
		if(pAt->uTag == TAG_NONE)
		{
			pOut->Add(pAt->sText);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class HtmlParser {

public:
	HtmlParser(HtmlDocument *pDocument, const char *pHtml, uint uLength, bool bUTF8);

	void Run(void);

private:
	HTMLNODE *NewNode(uint uTag, const char *sName);
	char *Store(const char *pText, uint uLength);
	void Append(HTMLNODE *pNode);
	void AddText(const char *pStart, const char *pTextEnd);
	uint Entity(const char **ppText, const char *pTextEnd);
	void StartTag(void);
	void EndTag(void);
	void RawText(HTMLNODE *pNode);
	void ReadName(char *sName);
	void ReadAttributes(HTMLNODE *pNode, bool *pClosed);
	void DecodeAttribute(const char *pStart, const char *pValueEnd, TextBuffer *pOut);
	uint Character(const char **ppText, const char *pTextEnd);
	bool IsOpen(uint uTag, uint uLimit1, uint uLimit2);
	void CloseTo(uint uTag);
	bool CloseIfOpen(uint uTag, uint uLimit1, uint uLimit2);
	void ImplicitEnds(uint uTag);
	void SkipPast(const char *sEnd);
	static uint FindTag(const char *sName);

	HtmlDocument *pDocument;
	const char *pAt;
	const char *pEnd;
	bool bUTF8;
	HTMLNODE *pOpen;			//The element that is open now.
	HTMLNODE *pForm;			//The <form> that fields belong to now.
	uint uDepth;
	uint uPre;					//How many <pre> are open.
	bool bLastSpace;			//The text before ended with a space, and nothing came between.
};

HtmlParser::HtmlParser(HtmlDocument *pDocument, const char *pHtml, uint uLength, bool bUTF8)
{
	this->pDocument = pDocument;
	this->pAt = pHtml;
	this->pEnd = pHtml + uLength;
	this->bUTF8 = bUTF8;
	this->pOpen = pDocument->pRoot;
	this->pForm = NULL;
	this->uDepth = 0;
	this->uPre = 0;
	this->bLastSpace = false;
}

HTMLNODE *HtmlParser::NewNode(uint uTag, const char *sName)
{
	HTMLNODE *pNode = (HTMLNODE *)this->pDocument->Allocate(sizeof(HTMLNODE));
	if(pNode)
	{
		pNode->uTag = uTag;
		pNode->sName = sName;
		pNode->sText = "";
		pNode->iImage = -1;
	}
	return pNode;
}

char *HtmlParser::Store(const char *pText, uint uLength)
{
	char *sCopy = (char *)this->pDocument->Allocate(uLength + 1);
	if(sCopy)
	{
		memcpy(sCopy, pText, uLength);
	}
	return sCopy;
}

//At the end of the element that is open.
void HtmlParser::Append(HTMLNODE *pNode)
{
	pNode->pParent = this->pOpen;
	if(this->pOpen->pLast)
	{
		this->pOpen->pLast->pNext = pNode;
	}
	else{
		this->pOpen->pFirst = pNode;
	}
	this->pOpen->pLast = pNode;
}

uint HtmlParser::FindTag(const char *sName)
{
	for(uint uTag = 1; uTag < TAG_COUNT; uTag++)
	{
		if(gTags[uTag].sName[0] == sName[0] && strcmp(gTags[uTag].sName, sName) == 0)
		{
			return uTag;
		}
	}
	return TAG_UNKNOWN;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The character of "&...;", and moves past it. 0 if it is not one: then the "&" is only a "&".
uint HtmlParser::Entity(const char **ppText, const char *pTextEnd)
{
	const char *pText = *ppText + 1;
	if(pText < pTextEnd && *pText == '#')
	{
		pText++;
		const bool bHex = pText < pTextEnd && ToLower(*pText) == 'x';
		pText += bHex ? 1 : 0;
		uint uCode = 0;
		uint uDigits = 0;
		for(; pText < pTextEnd && (bHex ? isxdigit(*pText) : isdigit(*pText)) && uDigits < 8; pText++, uDigits++)
		{
			const char cDigit = ToLower(*pText);
			uCode = uCode * (bHex ? 16 : 10) + (isdigit(cDigit) ? cDigit - '0' : cDigit - 'a' + 10);
		}
		if(!uDigits)
		{
			return 0;
		}
		*ppText = pText + ((pText < pTextEnd && *pText == ';') ? 1 : 0);
		return (uCode >= 0x80 && uCode < 0xA0) ? Charset::FromWindows((byte)uCode) : uCode ? uCode : '?';
	}

	char sName[12];
	uint uLength = 0;
	while(pText < pTextEnd && IsLetterOrDigit(*pText) && uLength < sizeof(sName) - 1)
	{
		sName[uLength++] = *pText++;
	}
	sName[uLength] = '\0';
	const bool bEnded = pText < pTextEnd && *pText == ';';
	for(uint uEntity = 0; uLength && uEntity < sizeof(gEntities) / sizeof(gEntities[0]); uEntity++)
	{
		//Without the ";" only the old ones count, so that most addresses with a "&" stay as they are.
		if(strcmp(gEntities[uEntity].sName, sName) == 0 && (bEnded || gEntities[uEntity].uCode < 0x100))
		{
			*ppText = pText + (bEnded ? 1 : 0);
			return gEntities[uEntity].uCode;
		}
	}
	return 0;
}

uint HtmlParser::Character(const char **ppText, const char *pTextEnd)
{
	if((byte)**ppText < 0x80)
	{
		return *(*ppText)++;
	}
	return this->bUTF8 ? Charset::NextUTF8(ppText, pTextEnd) : Charset::FromWindows((byte)*(*ppText)++);
}

//A text between two tags. White space becomes one space, also when it goes on from the text before.
void HtmlParser::AddText(const char *pStart, const char *pTextEnd)
{
	TextBuffer Out;
	if(pStart >= pTextEnd || !Out.Reserve(pTextEnd - pStart))
	{
		return;
	}
	if(this->uPre && this->pOpen->uTag == TAG_PRE && !this->pOpen->pFirst)
	{
		pStart += (*pStart == '\r' && pStart + 1 < pTextEnd) ? 1 : 0; //The line break after <pre> does not count.
		pStart += (*pStart == '\n') ? 1 : 0;
	}
	while(pStart < pTextEnd)
	{
		if(IsSpace(*pStart))
		{
			if(this->uPre)
			{
				if(*pStart != '\r')
				{
					Out.Add(*pStart);
				}
			}
			else if(!this->bLastSpace)
			{
				Out.Add(' ');
				this->bLastSpace = true;
			}
			pStart++;
			continue;
		}
		uint uCode = (*pStart == '&') ? this->Entity(&pStart, pTextEnd) : 0;
		if(!uCode)
		{
			uCode = this->Character(&pStart, pTextEnd);
		}
		Charset::AddForFont(&Out, uCode);
		this->bLastSpace = false;
	}
	if(!Out.Length())
	{
		return;
	}
	HTMLNODE *pNode = this->NewNode(TAG_NONE, "");
	const char *sStored = pNode ? this->Store(Out.Text(), Out.Length()) : NULL;
	if(sStored)
	{
		pNode->sText = sStored;
		this->Append(pNode);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void HtmlParser::SkipPast(const char *sEnd)
{
	const uint uLength = strlen(sEnd);
	for(; this->pAt + uLength <= this->pEnd; this->pAt++)
	{
		if(*this->pAt == *sEnd && strncmp(this->pAt, sEnd, uLength) == 0)
		{
			this->pAt += uLength;
			return;
		}
	}
	this->pAt = this->pEnd;
}

void HtmlParser::ReadName(char *sName)
{
	uint uLength = 0;
	while(this->pAt < this->pEnd && !IsSpace(*this->pAt) && *this->pAt != '>' && *this->pAt != '/')
	{
		if(uLength < MAX_NAME - 1)
		{
			sName[uLength++] = ToLower(*this->pAt);
		}
		this->pAt++;
	}
	sName[uLength] = '\0';
}

void HtmlParser::DecodeAttribute(const char *pStart, const char *pValueEnd, TextBuffer *pOut)
{
	while(pStart < pValueEnd)
	{
		const uint uCode = (*pStart == '&') ? this->Entity(&pStart, pValueEnd) : 0;
		Charset::AddUTF8(pOut, uCode ? uCode : this->Character(&pStart, pValueEnd));
	}
}

//Until after the ">". pNode can be NULL, to skip them.
void HtmlParser::ReadAttributes(HTMLNODE *pNode, bool *pClosed)
{
	HTMLATTRIBUTE **ppLast = pNode ? &pNode->pAttributes : NULL;
	*pClosed = false;
	while(this->pAt < this->pEnd)
	{
		if(*this->pAt == '>')
		{
			this->pAt++;
			return;
		}
		if(IsSpace(*this->pAt) || *this->pAt == '/')
		{
			*pClosed = (*this->pAt == '/');
			this->pAt++;
			continue;
		}
		*pClosed = false;

		const char *pName = this->pAt++; //At least one character, also if it is a "=".
		while(this->pAt < this->pEnd && !IsSpace(*this->pAt) && *this->pAt != '=' && *this->pAt != '>' && *this->pAt != '/')
		{
			this->pAt++;
		}
		const uint uNameLength = this->pAt - pName;
		while(this->pAt < this->pEnd && IsSpace(*this->pAt))
		{
			this->pAt++;
		}
		TextBuffer Value;
		if(this->pAt < this->pEnd && *this->pAt == '=')
		{
			this->pAt++;
			while(this->pAt < this->pEnd && IsSpace(*this->pAt))
			{
				this->pAt++;
			}
			const char cQuote = (this->pAt < this->pEnd && (*this->pAt == '"' || *this->pAt == '\'')) ? *this->pAt++ : 0;
			const char *pValue = this->pAt;
			while(this->pAt < this->pEnd && (cQuote ? *this->pAt != cQuote : (!IsSpace(*this->pAt) && *this->pAt != '>')))
			{
				this->pAt++;
			}
			this->DecodeAttribute(pValue, this->pAt, &Value);
			this->pAt += (cQuote && this->pAt < this->pEnd) ? 1 : 0;
		}

		HTMLATTRIBUTE *pAttribute = ppLast ? (HTMLATTRIBUTE *)this->pDocument->Allocate(sizeof(HTMLATTRIBUTE)) : NULL;
		char *sName = pAttribute ? this->Store(pName, uNameLength) : NULL;
		char *sValue = sName ? this->Store(Value.Text(), Value.Length()) : NULL;
		if(sValue)
		{
			pAttribute->sName = LCase(sName);
			pAttribute->sValue = sValue;
			*ppLast = pAttribute;
			ppLast = &pAttribute->pNext;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An element uTag is open, and no uLimit between.
bool HtmlParser::IsOpen(uint uTag, uint uLimit1, uint uLimit2)
{
	for(HTMLNODE *pNode = this->pOpen; pNode; pNode = pNode->pParent)
	{
		if(pNode->uTag == uTag)
		{
			return true;
		}
		if(pNode->uTag == uLimit1 || pNode->uTag == uLimit2)
		{
			return false;
		}
	}
	return false;
}

//Closes everything until the uTag that is open, and that too.
void HtmlParser::CloseTo(uint uTag)
{
	while(this->pOpen->pParent)
	{
		const uint uClosed = this->pOpen->uTag;
		this->uPre -= ((uClosed == TAG_PRE || uClosed == TAG_LISTING) && this->uPre) ? 1 : 0;
		this->pOpen = this->pOpen->pParent;
		this->uDepth--;
		if(uClosed == uTag)
		{
			return;
		}
	}
}

bool HtmlParser::CloseIfOpen(uint uTag, uint uLimit1, uint uLimit2)
{
	if(!this->IsOpen(uTag, uLimit1, uLimit2))
	{
		return false;
	}
	this->CloseTo(uTag);
	return true;
}

//The end tags that may be left out before a start tag.
void HtmlParser::ImplicitEnds(uint uTag)
{
	const uint uFlags = (uTag < TAG_COUNT) ? gTags[uTag].uFlags : 0;
	if(uFlags & FLAG_BLOCK)
	{
		this->CloseIfOpen(TAG_P, TAG_TD, TAG_BUTTON);
	}
	if(!(uFlags & FLAG_HEAD) && uTag != TAG_HTML)
	{
		this->CloseIfOpen(TAG_HEAD, TAG_BODY, TAG_BODY);
		if(!this->pDocument->pBody && uTag != TAG_BODY && uTag != TAG_HEAD)
		{
			HTMLNODE *pBody = this->NewNode(TAG_BODY, gTags[TAG_BODY].sName); //The page left out its tag.
			if(pBody)
			{
				this->Append(pBody);
				this->pDocument->pBody = pBody;
				this->pOpen = pBody;
				this->uDepth++;
			}
		}
	}
	switch(uTag)
	{
		case TAG_LI:
			this->CloseIfOpen(TAG_LI, TAG_UL, TAG_OL);
			break;
		case TAG_DT:
		case TAG_DD:
			this->CloseIfOpen(TAG_DT, TAG_DL, TAG_TD);
			this->CloseIfOpen(TAG_DD, TAG_DL, TAG_TD);
			break;
		case TAG_OPTGROUP:
		case TAG_OPTION:
			this->CloseIfOpen(TAG_OPTION, TAG_SELECT, TAG_SELECT);
			if(uTag == TAG_OPTGROUP)
			{
				this->CloseIfOpen(TAG_OPTGROUP, TAG_SELECT, TAG_SELECT);
			}
			break;
		case TAG_TBODY:
		case TAG_THEAD:
		case TAG_TFOOT:
			this->CloseIfOpen(TAG_TBODY, TAG_TABLE, TAG_TABLE);
			this->CloseIfOpen(TAG_THEAD, TAG_TABLE, TAG_TABLE);
			this->CloseIfOpen(TAG_TFOOT, TAG_TABLE, TAG_TABLE);
			break;
		case TAG_TR:
		case TAG_TD:
		case TAG_TH:
			this->CloseIfOpen(TAG_TD, TAG_TABLE, TAG_TABLE);
			this->CloseIfOpen(TAG_TH, TAG_TABLE, TAG_TABLE);
			this->CloseIfOpen(TAG_CAPTION, TAG_TABLE, TAG_TABLE);
			this->CloseIfOpen(TAG_COLGROUP, TAG_TABLE, TAG_TABLE);
			if(uTag == TAG_TR)
			{
				this->CloseIfOpen(TAG_TR, TAG_TABLE, TAG_TABLE);
			}
			break;
	}
}

//Everything until "</name" belongs to the element, without tags in it.
void HtmlParser::RawText(HTMLNODE *pNode)
{
	const char *pStart = this->pAt;
	const uint uName = strlen(pNode->sName);
	while(this->pAt < this->pEnd)
	{
		if(*this->pAt == '<' && this->pAt + 2 + uName <= this->pEnd && this->pAt[1] == '/' && strnicmp(this->pAt + 2, pNode->sName, uName) == 0)
		{
			break;
		}
		this->pAt++;
	}
	const char *pTextEnd = this->pAt;
	this->SkipPast(">");
	if(pNode->uTag == TAG_SCRIPT || pNode->uTag == TAG_NOFRAMES || pNode->uTag == TAG_IFRAME)
	{
		return;
	}

	TextBuffer Out;
	const bool bEntities = pNode->uTag != TAG_STYLE && pNode->uTag != TAG_XMP;
	while(pStart < pTextEnd)
	{
		uint uCode = (bEntities && *pStart == '&') ? this->Entity(&pStart, pTextEnd) : 0;
		uCode = uCode ? uCode : this->Character(&pStart, pTextEnd);
		if(uCode == '\n' || uCode == '\t')
		{
			Out.Add((char)uCode);
		}
		else if(uCode != '\r')
		{
			Charset::AddForFont(&Out, uCode);
		}
	}
	char *sText = this->Store(Out.Text(), Out.Length());
	if(!sText)
	{
		return;
	}
	pNode->sText = sText;
	if(pNode->uTag == TAG_XMP)
	{
		HTMLNODE *pText = this->NewNode(TAG_NONE, "");
		if(pText)
		{
			pText->sText = sText;
			pText->pParent = pNode;
			pNode->pFirst = pNode->pLast = pText;
		}
	}
	if(pNode->uTag == TAG_TITLE && !*this->pDocument->sTitle)
	{
		//On one line, with single spaces.
		uint uOut = 0;
		for(uint uChar = 0; sText[uChar]; uChar++)
		{
			if(!IsSpace(sText[uChar]))
			{
				sText[uOut++] = sText[uChar];
			}
			else if(uOut && sText[uOut - 1] != ' ')
			{
				sText[uOut++] = ' ';
			}
		}
		sText[uOut] = '\0';
		this->pDocument->sTitle = sText;
	}
}

static bool IsTablePart(uint uTag)
{
	return uTag == TAG_TABLE || uTag == TAG_TR || uTag == TAG_TD || uTag == TAG_TH || uTag == TAG_TBODY || uTag == TAG_THEAD || uTag == TAG_TFOOT;
}

void HtmlParser::StartTag(void)
{
	char sName[MAX_NAME];
	this->pAt++;
	this->ReadName(sName);
	const uint uTag = this->FindTag(sName);
	const uint uFlags = (uTag < TAG_COUNT) ? gTags[uTag].uFlags : 0;
	const char *sStored = (uTag < TAG_COUNT) ? gTags[uTag].sName : this->Store(sName, strlen(sName));
	HTMLNODE *pNode = sStored ? this->NewNode(uTag, sStored) : NULL;
	if(!pNode)
	{
		this->pAt = this->pEnd; //Without memory it displays what there is.
		return;
	}
	bool bClosed;
	this->ReadAttributes(pNode, &bClosed);
	this->ImplicitEnds(uTag);
	if((uTag == TAG_BODY && this->pDocument->pBody) || (uTag == TAG_HTML && this->pDocument->pRoot->pFirst))
	{
		if(uTag == TAG_BODY && !this->pDocument->pBody->pAttributes)
		{
			this->pDocument->pBody->pAttributes = pNode->pAttributes; //It came after the first text.
		}
		return; //Only one.
	}
	this->Append(pNode);

	//A form between the parts of a table would take its rows out of it. Its fields know it by pForm.
	const bool bFormInTable = uTag == TAG_FORM && IsTablePart(this->pOpen->uTag) && this->pOpen->uTag != TAG_TD && this->pOpen->uTag != TAG_TH;
	this->pForm = (uTag == TAG_FORM) ? pNode : this->pForm;
	if(uTag == TAG_INPUT || uTag == TAG_SELECT || uTag == TAG_TEXTAREA || uTag == TAG_BUTTON)
	{
		pNode->pForm = this->pForm;
	}
	if(uTag == TAG_BODY)
	{
		this->pDocument->pBody = pNode;
	}
	if(uTag == TAG_BASE && !*this->pDocument->sBase)
	{
		const char *sHref = HtmlDocument::Attribute(pNode, "href");
		this->pDocument->sBase = sHref ? sHref : "";
	}

	//A space after a block or a line break does not display, the layout takes care of that.
	this->bLastSpace = this->bLastSpace && !(uFlags & (FLAG_BLOCK | FLAG_VOID));
	if(uFlags & FLAG_RAW)
	{
		this->RawText(pNode);
	}
	else if(!(uFlags & FLAG_VOID) && !bFormInTable && !(bClosed && uTag == TAG_UNKNOWN) && this->uDepth < MAX_DEPTH)
	{
		this->pOpen = pNode;
		this->uDepth++;
		this->uPre += (uTag == TAG_PRE || uTag == TAG_LISTING) ? 1 : 0;
	}
}

void HtmlParser::EndTag(void)
{
	char sName[MAX_NAME];
	bool bClosed;
	this->pAt += 2;
	this->ReadName(sName);
	this->ReadAttributes(NULL, &bClosed);
	const uint uTag = this->FindTag(sName);
	if(uTag == TAG_BODY || uTag == TAG_HTML)
	{
		return; //What comes after it still belongs to the page.
	}
	this->pForm = (uTag == TAG_FORM) ? NULL : this->pForm;
	if(uTag == TAG_BR || (uTag == TAG_P && !this->IsOpen(TAG_P, TAG_TD, TAG_TD)))
	{
		HTMLNODE *pNode = this->NewNode(uTag, gTags[uTag].sName); //Both count as the element itself.
		if(pNode)
		{
			this->Append(pNode);
		}
		return;
	}
	for(HTMLNODE *pNode = this->pOpen; pNode && pNode->pParent; pNode = pNode->pParent)
	{
		if(pNode->uTag == uTag && (uTag != TAG_UNKNOWN || strcmp(pNode->sName, sName) == 0))
		{
			while(this->pOpen != pNode)
			{
				this->CloseTo(this->pOpen->uTag);
			}
			this->CloseTo(uTag);
			return;
		}
		//A wrong end tag in a table must not end something around it.
		if((pNode->uTag == TAG_TABLE) || (IsTablePart(pNode->uTag) && !IsTablePart(uTag)))
		{
			return;
		}
	}
}

void HtmlParser::Run(void)
{
	while(this->pAt < this->pEnd)
	{
		const char *pStart = this->pAt;
		bool bBlank = true;
		while(this->pAt < this->pEnd)
		{
			if(*this->pAt == '<' && this->pAt + 1 < this->pEnd
				&& (IsLetter(this->pAt[1]) || this->pAt[1] == '/' || this->pAt[1] == '!' || this->pAt[1] == '?'))
			{
				break;
			}
			bBlank = bBlank && IsSpace(*this->pAt);
			this->pAt++;
		}
		if(!bBlank)
		{
			this->ImplicitEnds(TAG_NONE); //Text ends the head.
		}
		this->AddText(pStart, this->pAt);
		if(this->pAt >= this->pEnd)
		{
			break;
		}

		const char cNext = this->pAt[1];
		if(cNext == '!' && this->pEnd - this->pAt >= 4 && this->pAt[2] == '-' && this->pAt[3] == '-')
		{
			this->pAt += 2; //"<!-->" is a whole comment.
			this->SkipPast((this->pAt + 2 < this->pEnd && this->pAt[2] == '>') ? ">" : "-->");
		}
		else if(cNext == '!' || cNext == '?')
		{
			this->SkipPast(">");
		}
		else if(cNext == '/')
		{
			this->EndTag();
		}
		else{
			this->StartTag();
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The character set that the server or the page names, or else whether it looks like UTF-8.
static bool IsUTF8(const char *pHtml, uint uLength, const char *sCharset)
{
	char sFound[32];
	CopyText(sFound, sizeof(sFound), sCharset);
	const uint uSearch = (uLength < 2048) ? uLength : 2048;
	for(uint uAt = 0; !sFound[0] && uAt + 8 < uSearch; uAt++)
	{
		if(strnicmp(pHtml + uAt, "charset=", 8) == 0)
		{
			uint uName = uAt + 8;
			uint uCount = 0;
			while(uName < uSearch && (pHtml[uName] == '"' || pHtml[uName] == '\''))
			{
				uName++;
			}
			while(uName < uSearch && uCount < sizeof(sFound) - 1 && (IsLetterOrDigit(pHtml[uName]) || pHtml[uName] == '-'))
			{
				sFound[uCount++] = pHtml[uName++];
			}
			sFound[uCount] = '\0';
		}
	}
	if(sFound[0])
	{
		return strcmpi(sFound, "utf-8") == 0 || strcmpi(sFound, "utf8") == 0;
	}

	uint uBad = 0;
	uint uGood = 0;
	const char *pEnd = pHtml + uLength;
	while(pHtml < pEnd)
	{
		const char *pBefore = pHtml;
		Charset::NextUTF8(&pHtml, pEnd);
		uGood += (pHtml - pBefore > 1) ? 1 : 0;
		uBad += (pHtml - pBefore == 1 && (byte)*pBefore >= 0x80) ? 1 : 0;
	}
	return uGood > uBad;
}

bool HtmlDocument::Parse(const char *pHtml, uint uLength, const char *sCharset)
{
	this->pRoot = (HTMLNODE *)this->Allocate(sizeof(HTMLNODE));
	if(!this->pRoot)
	{
		return false;
	}
	this->pRoot->uTag = TAG_HTML;
	this->pRoot->sName = "html";
	this->pRoot->sText = "";
	this->pRoot->iImage = -1;
	if(uLength >= 3 && (byte)pHtml[0] == 0xEF && (byte)pHtml[1] == 0xBB && (byte)pHtml[2] == 0xBF)
	{
		pHtml += 3; //The mark of UTF-8 at the start.
		uLength -= 3;
		sCharset = "utf-8";
	}
	HtmlParser Parser(this, pHtml, uLength, IsUTF8(pHtml, uLength, sCharset));
	Parser.Run();
	if(!this->pBody)
	{
		this->pBody = this->pRoot;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_CSS_CPP_
#define _BROWSER_CSS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Css.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Forms/Painter.h"

#include "Css.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_RULES		4000	//More only makes a page slow.
#define MAX_VALUE		256
#define ROOT_SIZE		16		//Pixels of the font of the page.

static const struct {
	const char *sName;
	uint uColor;
} gColors[] = {
	{ "black", 0x000000 }, { "white", 0xFFFFFF }, { "red", 0xFF0000 }, { "green", 0x008000 }, { "blue", 0x0000FF }, { "yellow", 0xFFFF00 },
	{ "gray", 0x808080 }, { "grey", 0x808080 }, { "silver", 0xC0C0C0 }, { "maroon", 0x800000 }, { "olive", 0x808000 }, { "lime", 0x00FF00 },
	{ "aqua", 0x00FFFF }, { "cyan", 0x00FFFF }, { "teal", 0x008080 }, { "navy", 0x000080 }, { "fuchsia", 0xFF00FF }, { "magenta", 0xFF00FF },
	{ "purple", 0x800080 }, { "orange", 0xFFA500 }, { "pink", 0xFFC0CB }, { "brown", 0xA52A2A }, { "gold", 0xFFD700 }, { "tan", 0xD2B48C },
	{ "beige", 0xF5F5DC }, { "ivory", 0xFFFFF0 }, { "khaki", 0xF0E68C }, { "coral", 0xFF7F50 }, { "crimson", 0xDC143C }, { "indigo", 0x4B0082 },
	{ "violet", 0xEE82EE }, { "salmon", 0xFA8072 }, { "tomato", 0xFF6347 }, { "wheat", 0xF5DEB3 }, { "snow", 0xFFFAFA }, { "linen", 0xFAF0E6 },
	{ "lavender", 0xE6E6FA }, { "turquoise", 0x40E0D0 }, { "chocolate", 0xD2691E }, { "firebrick", 0xB22222 }, { "darkred", 0x8B0000 },
	{ "darkgreen", 0x006400 }, { "darkblue", 0x00008B }, { "darkgray", 0xA9A9A9 }, { "darkgrey", 0xA9A9A9 }, { "darkorange", 0xFF8C00 },
	{ "dimgray", 0x696969 }, { "lightgray", 0xD3D3D3 }, { "lightgrey", 0xD3D3D3 }, { "lightblue", 0xADD8E6 }, { "lightgreen", 0x90EE90 },
	{ "lightyellow", 0xFFFFE0 }, { "whitesmoke", 0xF5F5F5 }, { "aliceblue", 0xF0F8FF }, { "antiquewhite", 0xFAEBD7 }, { "steelblue", 0x4682B4 },
	{ "royalblue", 0x4169E1 }, { "skyblue", 0x87CEEB }, { "dodgerblue", 0x1E90FF }, { "slategray", 0x708090 }, { "midnightblue", 0x191970 },
	{ "forestgreen", 0x228B22 }, { "seagreen", 0x2E8B57 }, { "gainsboro", 0xDCDCDC }, { "cornsilk", 0xFFF8DC }, { "orangered", 0xFF4500 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Same(const char *sText, const char *sOther)
{
	return strcmpi(sText, sOther) == 0;
}

static uint HexValue(char cDigit)
{
	cDigit = ToLower(cDigit);
	return isdigit(cDigit) ? cDigit - '0' : cDigit - 'a' + 10;
}

uint StyleSheet::ParseColor(const char *sText, uint uDefault)
{
	while(*sText == ' ')
	{
		sText++;
	}
	if(strnicmp(sText, "rgb", 3) == 0)
	{
		uint uParts[3];
		const char *pText = sText;
		for(uint uPart = 0; uPart < 3; uPart++)
		{
			while(*pText && !isdigit(*pText))
			{
				pText++;
			}
			if(!*pText)
			{
				return uDefault;
			}
			uParts[uPart] = atoi(pText);
			while(isdigit(*pText))
			{
				pText++;
			}
			uParts[uPart] = (*pText == '%') ? uParts[uPart] * 255 / 100 : uParts[uPart];
			uParts[uPart] = (uParts[uPart] > 255) ? 255 : uParts[uPart];
		}
		return (uParts[0] << 16) | (uParts[1] << 8) | uParts[2];
	}

	const char *pDigits = sText + ((*sText == '#') ? 1 : 0);
	uint uDigits = 0;
	while(isxdigit(pDigits[uDigits]))
	{
		uDigits++;
	}
	if(*sText == '#' ? uDigits >= 3 : (uDigits == 6 && !pDigits[6])) //Old pages also leave out the #.
	{
		const bool bShort = uDigits < 6;
		uint uColor = 0;
		for(uint uPart = 0; uPart < 3; uPart++)
		{
			uColor = (uColor << 8) | (bShort ? HexValue(pDigits[uPart]) * 17 : HexValue(pDigits[uPart * 2]) * 16 + HexValue(pDigits[uPart * 2 + 1]));
		}
		return uColor;
	}
	for(uint uColor = 0; uColor < sizeof(gColors) / sizeof(gColors[0]); uColor++)
	{
		const uint uLength = strlen(gColors[uColor].sName);
		if(strnicmp(sText, gColors[uColor].sName, uLength) == 0 && !IsLetter(sText[uLength]))
		{
			return gColors[uColor].uColor;
		}
	}
	return uDefault;
}

//A length in pixels: "12px", "1.5em", "2rem", "9pt" or "0". False if it is not one. A percentage is a CSS_PERCENT().
static bool ParseLength(const char *sText, int iFontSize, int *pOut)
{
	const bool bMinus = (*sText == '-');
	sText += (bMinus || *sText == '+') ? 1 : 0;
	if(!isdigit(*sText) && *sText != '.')
	{
		return false;
	}
	int iHundredths = 0;
	for(; isdigit(*sText) && iHundredths < 10000000; sText++)
	{
		iHundredths = iHundredths * 10 + (*sText - '0') * 100;
	}
	if(*sText == '.')
	{
		sText++;
		for(int iPlace = 10; isdigit(*sText); sText++, iPlace /= 10)
		{
			iHundredths += (*sText - '0') * iPlace;
		}
	}
	int iPixels = iHundredths / 100;
	if(strnicmp(sText, "rem", 3) == 0)
	{
		iPixels = iHundredths * ROOT_SIZE / 100;
	}
	else if(strnicmp(sText, "em", 2) == 0)
	{
		iPixels = iHundredths * iFontSize / 100;
	}
	else if(strnicmp(sText, "ex", 2) == 0 || strnicmp(sText, "ch", 2) == 0)
	{
		iPixels = iHundredths * CHAR_WIDTH / 100;
	}
	else if(strnicmp(sText, "pt", 2) == 0)
	{
		iPixels = iHundredths * 4 / 300;
	}
	else if(*sText == '%' || strnicmp(sText, "vw", 2) == 0)
	{
		*pOut = CSS_PERCENT(iPixels > 100 ? 100 : iPixels);
		return !bMinus;
	}
	else if(IsLetter(*sText) && strnicmp(sText, "px", 2) != 0)
	{
		return false;
	}
	*pOut = bMinus ? -iPixels : iPixels;
	return true;
}

//The next word of a value, that ends with a space, but not inside ( ). False at the end.
static bool NextWord(const char **ppText, char *sOut, uint uSize)
{
	const char *pText = *ppText;
	while(*pText == ' ')
	{
		pText++;
	}
	uint uLength = 0;
	int iDepth = 0;
	for(; *pText && (*pText != ' ' || iDepth > 0); pText++)
	{
		iDepth += (*pText == '(') ? 1 : (*pText == ')') ? -1 : 0;
		if(uLength < uSize - 1)
		{
			sOut[uLength++] = *pText;
		}
	}
	sOut[uLength] = '\0';
	*ppText = pText;
	return uLength > 0;
}

//1 to 4 lengths, like those of margin: all sides, or top and bottom with left and right, or each.
static void ParseSides(const char *sValue, int iFontSize, short *pSides, bool *pAuto, int iMinimum)
{
	char sWord[32];
	int iValues[4];
	bool bAuto[4];
	uint uCount = 0;
	while(uCount < 4 && NextWord(&sValue, sWord, sizeof(sWord)))
	{
		bAuto[uCount] = Same(sWord, "auto");
		iValues[uCount] = 0;
		if(!bAuto[uCount] && !ParseLength(sWord, iFontSize, &iValues[uCount]))
		{
			return;
		}
		iValues[uCount] = CSS_IS_PERCENT(iValues[uCount]) ? CSS_TO_PERCENT(iValues[uCount]) * 6 : iValues[uCount]; //Of a window of about 600.
		iValues[uCount] = (iValues[uCount] < iMinimum) ? iMinimum : (iValues[uCount] > 400) ? 400 : iValues[uCount];
		uCount++;
	}
	if(!uCount)
	{
		return;
	}
	const uint uRight = (uCount > 1) ? 1 : 0;
	const uint uBottom = (uCount > 2) ? 2 : 0;
	const uint uLeft = (uCount > 3) ? 3 : uRight;
	pSides[SIDE_TOP] = iValues[0];
	pSides[SIDE_RIGHT] = iValues[uRight];
	pSides[SIDE_BOTTOM] = iValues[uBottom];
	pSides[SIDE_LEFT] = iValues[uLeft];
	if(pAuto)
	{
		*pAuto = bAuto[uRight] && bAuto[uLeft];
	}
}

//"1px solid #ccc", for the sides from uFirst to uLast.
static void ParseBorder(STYLE *pStyle, const char *sValue, uint uFirst, uint uLast)
{
	char sWord[48];
	int iWidth = 0;
	bool bLine = false;
	while(NextWord(&sValue, sWord, sizeof(sWord)))
	{
		int iLength;
		if(ParseLength(sWord, pStyle->iFontSize, &iLength) && iLength >= 0)
		{
			iWidth = (iLength > 20) ? 20 : iLength;
			bLine = bLine && iLength;
			if(!iLength)
			{
				break;
			}
		}
		else if(Same(sWord, "none") || Same(sWord, "hidden"))
		{
			iWidth = 0;
			bLine = false;
			break;
		}
		else if(Same(sWord, "solid") || Same(sWord, "dotted") || Same(sWord, "dashed") || Same(sWord, "double") || Same(sWord, "groove")
			|| Same(sWord, "ridge") || Same(sWord, "inset") || Same(sWord, "outset"))
		{
			bLine = true;
		}
		else{
			pStyle->uBorderColor = StyleSheet::ParseColor(sWord, pStyle->uBorderColor);
		}
	}
	for(uint uSide = uFirst; uSide <= uLast; uSide++)
	{
		pStyle->uBorder[uSide] = bLine ? (iWidth ? iWidth : 1) : 0;
	}
}

static int ParseFontSize(const char *sValue, int iParent, int iDefault)
{
	static const struct {
		const char *sName;
		int iSize;
	} Sizes[] = { { "xx-small", 9 }, { "x-small", 10 }, { "small", 13 }, { "medium", 16 }, { "large", 18 }, { "x-large", 24 }, { "xx-large", 32 } };

	for(uint uSize = 0; uSize < sizeof(Sizes) / sizeof(Sizes[0]); uSize++)
	{
		if(Same(sValue, Sizes[uSize].sName))
		{
			return Sizes[uSize].iSize;
		}
	}
	if(Same(sValue, "smaller") || Same(sValue, "larger"))
	{
		return Same(sValue, "larger") ? iParent * 6 / 5 : iParent * 5 / 6;
	}
	int iLength;
	if(!ParseLength(sValue, iParent, &iLength) || iLength == 0)
	{
		return iDefault;
	}
	return CSS_IS_PERCENT(iLength) ? atoi(sValue) * iParent / 100 : iLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void StyleSheet::Property(STYLE *pStyle, const STYLE *pParent, const char *sName, char *sValue)
{
	int iLength;
	if(Same(sName, "color"))
	{
		pStyle->uColor = ParseColor(sValue, pStyle->uColor);
	}
	else if(Same(sName, "background-color") || Same(sName, "background"))
	{
		const char *pValue = sValue;
		char sWord[64];
		if(Same(sValue, "none") || Same(sValue, "transparent"))
		{
			pStyle->uBack = NO_COLOR;
		}
		while(NextWord(&pValue, sWord, sizeof(sWord)))
		{
			pStyle->uBack = ParseColor(sWord, pStyle->uBack);
		}
	}
	else if(Same(sName, "font-size"))
	{
		pStyle->iFontSize = ParseFontSize(sValue, pParent->iFontSize, pStyle->iFontSize);
	}
	else if(Same(sName, "font-weight"))
	{
		pStyle->bBold = Same(sValue, "bold") || Same(sValue, "bolder") || atoi(sValue) >= 600;
	}
	else if(Same(sName, "font"))
	{
		const char *pValue = sValue;
		char sWord[64];
		pStyle->bBold = false;
		while(NextWord(&pValue, sWord, sizeof(sWord)))
		{
			const int iSlash = IndexOf(sWord, '/'); //The height of a line follows.
			if(iSlash > 0)
			{
				sWord[iSlash] = '\0';
			}
			const int iSize = ParseFontSize(sWord, pParent->iFontSize, 0);
			if(Same(sWord, "bold") || (iSize >= 600 && !IsLetter(sWord[strlen(sWord) - 1])))
			{
				pStyle->bBold = true;
			}
			else if(iSize)
			{
				pStyle->iFontSize = iSize;
				break;
			}
		}
	}
	else if(Same(sName, "text-align"))
	{
		pStyle->uAlign = Same(sValue, "center") ? TEXTALIGN_CENTER : (Same(sValue, "right") || Same(sValue, "end")) ? TEXTALIGN_RIGHT : TEXTALIGN_LEFT;
	}
	else if(Same(sName, "text-decoration") || Same(sName, "text-decoration-line"))
	{
		pStyle->bUnderline = InStrI("underline", sValue) >= 0;
		pStyle->bStrike = InStrI("line-through", sValue) >= 0;
	}
	else if(Same(sName, "text-transform"))
	{
		pStyle->uCase = Same(sValue, "uppercase") ? CASE_UPPER : Same(sValue, "lowercase") ? CASE_LOWER : CASE_AS_IS;
	}
	else if(Same(sName, "white-space"))
	{
		pStyle->bPre = strnicmp(sValue, "pre", 3) == 0;
		pStyle->bNoWrap = Same(sValue, "nowrap");
	}
	else if(Same(sName, "display"))
	{
		if(Same(sValue, "none"))
		{
			pStyle->uDisplay = DISPLAY_NONE;
		}
		else if(strnicmp(sValue, "inline", 6) == 0)
		{
			pStyle->uDisplay = DISPLAY_INLINE;
		}
		else if((pStyle->uDisplay < DISPLAY_TABLE) && (Same(sValue, "block") || Same(sValue, "flex") || Same(sValue, "grid") || Same(sValue, "flow-root")))
		{
			pStyle->uDisplay = DISPLAY_BLOCK;
		}
		else if(Same(sValue, "list-item"))
		{
			pStyle->uDisplay = DISPLAY_LISTITEM;
		}
	}
	else if(Same(sName, "visibility"))
	{
		if(Same(sValue, "hidden"))
		{
			pStyle->uDisplay = DISPLAY_NONE;
		}
	}
	else if(Same(sName, "margin"))
	{
		ParseSides(sValue, pStyle->iFontSize, pStyle->iMargin, &pStyle->bMarginAuto, 0);
	}
	else if(Same(sName, "padding"))
	{
		ParseSides(sValue, pStyle->iFontSize, pStyle->iPadding, NULL, 0);
	}
	else if(strnicmp(sName, "margin-", 7) == 0 || strnicmp(sName, "padding-", 8) == 0)
	{
		const bool bMargin = ToLower(sName[0]) == 'm';
		const char *sSide = sName + (bMargin ? 7 : 8);
		short *pSides = bMargin ? pStyle->iMargin : pStyle->iPadding;
		const int iSide = Same(sSide, "top") ? SIDE_TOP : Same(sSide, "right") ? SIDE_RIGHT : Same(sSide, "bottom") ? SIDE_BOTTOM
			: Same(sSide, "left") ? SIDE_LEFT : -1;
		if(iSide >= 0)
		{
			short iAll[4] = { pSides[iSide], 0, 0, 0 };
			ParseSides(sValue, pStyle->iFontSize, iAll, NULL, 0);
			pSides[iSide] = iAll[0];
			if(bMargin && (iSide == SIDE_LEFT || iSide == SIDE_RIGHT))
			{
				pStyle->bMarginAuto = Same(sValue, "auto");
			}
		}
	}
	else if(Same(sName, "border"))
	{
		ParseBorder(pStyle, sValue, SIDE_TOP, SIDE_LEFT);
	}
	else if(Same(sName, "border-top") || Same(sName, "border-right") || Same(sName, "border-bottom") || Same(sName, "border-left"))
	{
		const uint uSide = Same(sName, "border-top") ? SIDE_TOP : Same(sName, "border-right") ? SIDE_RIGHT : Same(sName, "border-bottom") ? SIDE_BOTTOM : SIDE_LEFT;
		ParseBorder(pStyle, sValue, uSide, uSide);
	}
	else if(Same(sName, "border-color"))
	{
		pStyle->uBorderColor = ParseColor(sValue, pStyle->uBorderColor);
	}
	else if(Same(sName, "width") || Same(sName, "max-width") || Same(sName, "height"))
	{
		int *pLength = Same(sName, "width") ? &pStyle->iWidth : Same(sName, "height") ? &pStyle->iHeight : &pStyle->iMaxWidth;
		if(ParseLength(sValue, pStyle->iFontSize, &iLength) && (iLength >= 0 || CSS_IS_PERCENT(iLength)))
		{
			*pLength = (pLength == &pStyle->iHeight && CSS_IS_PERCENT(iLength)) ? CSS_AUTO : iLength;
		}
		else if(Same(sValue, "auto") || Same(sValue, "none"))
		{
			*pLength = CSS_AUTO;
		}
	}
	else if(Same(sName, "list-style") || Same(sName, "list-style-type"))
	{
		pStyle->uList = (InStrI("none", sValue) >= 0) ? LIST_NONE : (InStrI("decimal", sValue) >= 0) ? LIST_NUMBER
			: (InStrI("lower-alpha", sValue) >= 0) ? LIST_LOWER : (InStrI("upper-alpha", sValue) >= 0) ? LIST_UPPER : LIST_BULLET;
	}
}

//"name: value; name: value".
void StyleSheet::Declare(STYLE *pStyle, const STYLE *pParent, const char *sDeclarations)
{
	const char *pText = sDeclarations;
	while(*pText)
	{
		char sName[32];
		char sValue[MAX_VALUE];
		uint uName = 0;
		uint uValue = 0;
		while(IsSpace(*pText) || *pText == ';')
		{
			pText++;
		}
		while(*pText && *pText != ':' && *pText != ';')
		{
			if(uName < sizeof(sName) - 1 && !IsSpace(*pText))
			{
				sName[uName++] = *pText;
			}
			pText++;
		}
		sName[uName] = '\0';
		if(*pText != ':')
		{
			continue;
		}
		pText++;
		int iDepth = 0;
		char cQuote = 0;
		for(; *pText && (*pText != ';' || iDepth > 0 || cQuote); pText++)
		{
			const char cChar = IsSpace(*pText) ? ' ' : *pText;
			cQuote = cQuote ? (cChar == cQuote ? 0 : cQuote) : (cChar == '"' || cChar == '\'') ? cChar : 0;
			iDepth += (cChar == '(') ? 1 : (cChar == ')') ? -1 : 0;
			if(uValue < sizeof(sValue) - 1 && (cChar != ' ' || (uValue && sValue[uValue - 1] != ' ')))
			{
				sValue[uValue++] = cChar;
			}
		}
		sValue[uValue] = '\0';
		const int iImportant = InStr("!", sValue);
		if(iImportant >= 0)
		{
			sValue[iImportant] = '\0';
			uValue = iImportant;
		}
		while(uValue && sValue[uValue - 1] == ' ')
		{
			sValue[--uValue] = '\0';
		}
		if(uValue)
		{
			Property(pStyle, pParent, sName, sValue);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

StyleSheet::StyleSheet(void)
{
	this->pRules = NULL;
	this->uRuleCount = 0;
	this->uRuleSize = 0;
	this->pKept = NULL;
	this->uKeptCount = 0;
	this->uKeptSize = 0;
}

StyleSheet::~StyleSheet(void)
{
	this->Clear();
}

void StyleSheet::Clear(void)
{
	for(uint uKept = 0; uKept < this->uKeptCount; uKept++)
	{
		free(this->pKept[uKept]);
	}
	free(this->pKept);
	free(this->pRules);
	this->pRules = NULL;
	this->uRuleCount = 0;
	this->uRuleSize = 0;
	this->pKept = NULL;
	this->uKeptCount = 0;
	this->uKeptSize = 0;
}

void *StyleSheet::Keep(void *pMemory)
{
	if(pMemory && this->uKeptCount == this->uKeptSize)
	{
		const uint uSize = this->uKeptSize ? this->uKeptSize * 2 : 64;
		void **pNew = (void **)realloc(this->pKept, uSize * sizeof(void *));
		if(!pNew)
		{
			free(pMemory);
			return NULL;
		}
		this->pKept = pNew;
		this->uKeptSize = uSize;
	}
	if(pMemory)
	{
		this->pKept[this->uKeptCount++] = pMemory;
	}
	return pMemory;
}

char *StyleSheet::Copy(const char *pText, uint uLength)
{
	char *sCopy = (char *)this->Keep(malloc(uLength + 1));
	if(sCopy)
	{
		memcpy(sCopy, pText, uLength);
		sCopy[uLength] = '\0';
	}
	return sCopy;
}

void StyleSheet::Add(const char *sText)
{
	//Without the comments, and "<!--" that old pages have around it.
	TextBuffer Clean;
	if(!Clean.Reserve(strlen(sText)))
	{
		return;
	}
	for(const char *pText = sText; *pText; )
	{
		if(pText[0] == '/' && pText[1] == '*')
		{
			for(pText += 2; *pText && (pText[0] != '*' || pText[1] != '/'); pText++)
			{
			}
			pText += *pText ? 2 : 0;
		}
		else if(strncmp(pText, "<!--", 4) == 0 || strncmp(pText, "-->", 3) == 0)
		{
			pText += (*pText == '<') ? 4 : 3;
		}
		else{
			Clean.Add(*pText++);
		}
	}
	this->AddRules(Clean.Text(), Clean.Text() + Clean.Length());
}

//@media counts when it is for screens, without a condition like the width.
static bool MediaApplies(const char *pText, const char *pEnd)
{
	TextBuffer Query;
	Query.Add(pText, pEnd - pText);
	return IndexOf(Query.Text(), '(') < 0 && InStrI("not ", Query.Text()) < 0
		&& (InStrI("screen", Query.Text()) >= 0 || InStrI("all", Query.Text()) >= 0);
}

void StyleSheet::AddRules(const char *pText, const char *pEnd)
{
	while(pText < pEnd)
	{
		while(pText < pEnd && (IsSpace(*pText) || *pText == '}' || *pText == ';'))
		{
			pText++;
		}
		const char *pSelector = pText;
		while(pText < pEnd && *pText != '{' && !(*pSelector == '@' && *pText == ';'))
		{
			pText++;
		}
		if(pText >= pEnd || *pText == ';')
		{
			continue; //Like @import, which is not followed.
		}
		const char *pSelectorEnd = pText++;
		const char *pInside = pText;
		for(int iDepth = 1; pText < pEnd; pText++)
		{
			iDepth += (*pText == '{') ? 1 : (*pText == '}') ? -1 : 0;
			if(!iDepth)
			{
				break;
			}
		}
		if(*pSelector == '@')
		{
			if(strnicmp(pSelector, "@media", 6) == 0 && MediaApplies(pSelector + 6, pSelectorEnd))
			{
				this->AddRules(pInside, pText);
			}
			continue;
		}
		const char *sDeclarations = this->Copy(pInside, pText - pInside);
		while(sDeclarations && pSelector < pSelectorEnd)
		{
			const char *pComma = pSelector;
			while(pComma < pSelectorEnd && *pComma != ',')
			{
				pComma++;
			}
			this->AddRule(pSelector, pComma, sDeclarations);
			pSelector = pComma + 1;
		}
	}
}

//NULL if it has something that this browser does not do: then the rule does not count.
StyleSheet::PART *StyleSheet::ParsePart(const char **ppText, const char *pEnd)
{
	PART *pPart = (PART *)this->Keep(calloc(1, sizeof(PART)));
	const char *pText = *ppText;
	TextBuffer Classes;
	while(pPart && pText < pEnd && !IsSpace(*pText) && *pText != '>')
	{
		const char cKind = (*pText == '.' || *pText == '#' || *pText == ':' || *pText == '*') ? *pText++ : 0;
		const char *pName = pText;
		while(pText < pEnd && (IsLetterOrDigit(*pText) || *pText == '-' || *pText == '_' || (byte)*pText >= 0x80))
		{
			pText++;
		}
		const uint uLength = pText - pName;
		if(cKind == '*' && !uLength)
		{
			continue;
		}
		if(!uLength)
		{
			return NULL;
		}
		char *sName = this->Copy(pName, uLength);
		if(!sName)
		{
			return NULL;
		}
		if(cKind == '.')
		{
			Classes.Add(Classes.Length() ? " " : "");
			Classes.Add(sName);
		}
		else if(cKind == '#')
		{
			pPart->sId = sName;
		}
		else if(cKind == ':')
		{
			if(Same(sName, "root"))
			{
				pPart->sTag = this->Copy("html", 4);
			}
			else if(!Same(sName, "link"))
			{
				return NULL;
			}
		}
		else{
			pPart->sTag = LCase(sName);
		}
	}
	if(pPart && Classes.Length())
	{
		pPart->sClasses = this->Copy(Classes.Text(), Classes.Length());
	}
	*ppText = pText;
	return pPart;
}

void StyleSheet::AddRule(const char *pSelector, const char *pSelectorEnd, const char *sDeclarations)
{
	PART *pLast = NULL;
	uint uWeight = 0;
	while(true)
	{
		while(pSelector < pSelectorEnd && (IsSpace(*pSelector) || *pSelector == '>')) //A child is taken as anywhere inside.
		{
			pSelector++;
		}
		if(pSelector >= pSelectorEnd)
		{
			break;
		}
		PART *pPart = this->ParsePart(&pSelector, pSelectorEnd);
		if(!pPart)
		{
			return;
		}
		pPart->pOutside = pLast;
		pLast = pPart;
		uWeight += (pPart->sId ? 10000 : 0) + (pPart->sTag ? 1 : 0);
		for(const char *pClass = pPart->sClasses; pClass && *pClass; pClass++)
		{
			uWeight += (pClass == pPart->sClasses || *pClass == ' ') ? 100 : 0;
		}
	}
	if(!pLast || this->uRuleCount >= MAX_RULES)
	{
		return;
	}
	if(this->uRuleCount == this->uRuleSize)
	{
		const uint uSize = this->uRuleSize ? this->uRuleSize * 2 : 64;
		RULE *pNew = (RULE *)realloc(this->pRules, uSize * sizeof(RULE));
		if(!pNew)
		{
			return;
		}
		this->pRules = pNew;
		this->uRuleSize = uSize;
	}
	//After all rules that do not count more.
	uint uAt = this->uRuleCount++;
	for(; uAt > 0 && this->pRules[uAt - 1].uWeight > uWeight; uAt--)
	{
		this->pRules[uAt] = this->pRules[uAt - 1];
	}
	this->pRules[uAt].pPart = pLast;
	this->pRules[uAt].uWeight = uWeight;
	this->pRules[uAt].sDeclarations = sDeclarations;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The word is one of the words in sList.
static bool HasWord(const char *sList, const char *pWord, uint uLength)
{
	while(*sList)
	{
		while(IsSpace(*sList))
		{
			sList++;
		}
		uint uItem = 0;
		while(sList[uItem] && !IsSpace(sList[uItem]))
		{
			uItem++;
		}
		if(uItem == uLength && strncmp(sList, pWord, uLength) == 0)
		{
			return true;
		}
		sList += uItem;
	}
	return false;
}

bool StyleSheet::MatchesOne(const PART *pPart, const HTMLNODE *pNode)
{
	if(pPart->sTag && strcmp(pPart->sTag, pNode->sName) != 0)
	{
		return false;
	}
	if(pPart->sId)
	{
		const char *sId = HtmlDocument::Attribute(pNode, "id");
		if(!sId || strcmp(sId, pPart->sId) != 0)
		{
			return false;
		}
	}
	if(pPart->sClasses)
	{
		const char *sClasses = HtmlDocument::Attribute(pNode, "class");
		if(!sClasses)
		{
			return false;
		}
		for(const char *pClass = pPart->sClasses; *pClass; )
		{
			uint uLength = 0;
			while(pClass[uLength] && pClass[uLength] != ' ')
			{
				uLength++;
			}
			if(!HasWord(sClasses, pClass, uLength))
			{
				return false;
			}
			pClass += uLength + (pClass[uLength] ? 1 : 0);
		}
	}
	return true;
}

bool StyleSheet::Matches(const PART *pPart, const HTMLNODE *pNode)
{
	if(!MatchesOne(pPart, pNode))
	{
		return false;
	}
	//The closest element around it that fits is always the best one to take.
	for(pPart = pPart->pOutside; pPart; pPart = pPart->pOutside)
	{
		do {
			pNode = pNode->pParent;
		} while(pNode && !MatchesOne(pPart, pNode));
		if(!pNode)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An attribute like width="50%" or width="300".
static int AttributeLength(const HTMLNODE *pNode, const char *sName, int iDefault)
{
	const char *sValue = HtmlDocument::Attribute(pNode, sName);
	int iLength;
	return (sValue && ParseLength(sValue, ROOT_SIZE, &iLength) && iLength != 0 && (iLength > 0 || CSS_IS_PERCENT(iLength))) ? iLength : iDefault;
}

static void SetMargins(STYLE *pStyle, int iTopBottom, int iLeftRight)
{
	pStyle->iMargin[SIDE_TOP] = pStyle->iMargin[SIDE_BOTTOM] = iTopBottom;
	pStyle->iMargin[SIDE_LEFT] = pStyle->iMargin[SIDE_RIGHT] = iLeftRight;
}

static bool IsInside(const HTMLNODE *pNode, uint uTag1, uint uTag2)
{
	for(pNode = pNode->pParent; pNode; pNode = pNode->pParent)
	{
		if(pNode->uTag == uTag1 || pNode->uTag == uTag2)
		{
			return true;
		}
	}
	return false;
}

//How elements look without a style sheet, with the attributes that old pages use.
void StyleSheet::ApplyTag(HTMLNODE *pNode, STYLE *pStyle, uint uLink)
{
	const char *sAlign = HtmlDocument::Attribute(pNode, "align");
	const char *sColor;
	switch(pNode->uTag)
	{
		case TAG_HEAD: case TAG_STYLE: case TAG_SCRIPT: case TAG_TITLE: case TAG_META: case TAG_LINK: case TAG_BASE: case TAG_TEMPLATE:
		case TAG_PARAM: case TAG_SOURCE: case TAG_COL: case TAG_COLGROUP: case TAG_SVG: case TAG_NOFRAMES: case TAG_OPTION: case TAG_OPTGROUP:
			pStyle->uDisplay = DISPLAY_NONE;
			break;
		case TAG_HTML: case TAG_DIV: case TAG_ADDRESS: case TAG_ARTICLE: case TAG_ASIDE: case TAG_FOOTER: case TAG_HEADER: case TAG_MAIN:
		case TAG_NAV: case TAG_SECTION: case TAG_FORM: case TAG_DT: case TAG_DETAILS: case TAG_SUMMARY: case TAG_FIGCAPTION: case TAG_LEGEND:
		case TAG_FRAMESET: case TAG_FRAME: case TAG_IFRAME: case TAG_CAPTION:
			pStyle->uDisplay = DISPLAY_BLOCK;
			pStyle->uAlign = (pNode->uTag == TAG_CAPTION) ? TEXTALIGN_CENTER : pStyle->uAlign;
			break;
		case TAG_BODY:
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, 8, 8);
			sColor = HtmlDocument::Attribute(pNode, "text");
			pStyle->uColor = sColor ? ParseColor(sColor, pStyle->uColor) : pStyle->uColor;
			break;
		case TAG_CENTER:
			pStyle->uDisplay = DISPLAY_BLOCK;
			pStyle->uAlign = TEXTALIGN_CENTER;
			break;
		case TAG_P:
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, 16, 0);
			break;
		case TAG_BLOCKQUOTE: case TAG_FIGURE:
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, 16, 40);
			break;
		case TAG_FIELDSET:
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, 8, 0);
			for(uint uSide = 0; uSide < 4; uSide++)
			{
				pStyle->uBorder[uSide] = 1;
				pStyle->iPadding[uSide] = 10;
			}
			break;
		case TAG_H1: case TAG_H2: case TAG_H3: case TAG_H4: case TAG_H5: case TAG_H6:
		{
			static const int iSizes[6] = { 32, 24, 19, 16, 13, 11 };
			static const int iMargins[6] = { 21, 20, 18, 21, 22, 25 };
			const uint uLevel = pNode->uTag - TAG_H1;
			pStyle->uDisplay = DISPLAY_BLOCK;
			pStyle->bBold = true;
			pStyle->iFontSize = iSizes[uLevel];
			SetMargins(pStyle, iMargins[uLevel], 0);
			break;
		}
		case TAG_UL: case TAG_OL: case TAG_MENU: case TAG_DIR:
		{
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, IsInside(pNode, TAG_UL, TAG_OL) ? 0 : 16, 0);
			pStyle->iPadding[SIDE_LEFT] = 40;
			const char *sType = HtmlDocument::Attribute(pNode, "type");
			pStyle->uList = (pNode->uTag != TAG_OL) ? LIST_BULLET : !sType ? LIST_NUMBER : (*sType == 'a') ? LIST_LOWER : (*sType == 'A') ? LIST_UPPER : LIST_NUMBER;
			break;
		}
		case TAG_LI:
			pStyle->uDisplay = DISPLAY_LISTITEM;
			break;
		case TAG_DL:
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, 16, 0);
			break;
		case TAG_DD:
			pStyle->uDisplay = DISPLAY_BLOCK;
			pStyle->iMargin[SIDE_LEFT] = 40;
			break;
		case TAG_PRE: case TAG_LISTING: case TAG_XMP:
			pStyle->uDisplay = DISPLAY_BLOCK;
			pStyle->bPre = true;
			SetMargins(pStyle, 16, 0);
			break;
		case TAG_HR:
			pStyle->uDisplay = DISPLAY_BLOCK;
			SetMargins(pStyle, 8, 0);
			break;
		case TAG_TABLE:
			pStyle->uDisplay = DISPLAY_TABLE;
			pStyle->iWidth = AttributeLength(pNode, "width", CSS_AUTO);
			pStyle->bMarginAuto = pStyle->uAlign == TEXTALIGN_CENTER || (sAlign && Same(sAlign, "center"));
			pStyle->uAlign = TEXTALIGN_LEFT;
			pStyle->bNoWrap = false;
			sAlign = NULL;
			break;
		case TAG_TBODY: case TAG_THEAD: case TAG_TFOOT:
			pStyle->uDisplay = DISPLAY_ROWS;
			break;
		case TAG_TR:
			pStyle->uDisplay = DISPLAY_ROW;
			break;
		case TAG_TD: case TAG_TH:
			pStyle->uDisplay = DISPLAY_CELL;
			pStyle->iWidth = AttributeLength(pNode, "width", CSS_AUTO);
			pStyle->iHeight = HtmlDocument::Number(pNode, "height", CSS_AUTO);
			pStyle->bNoWrap = pStyle->bNoWrap || HtmlDocument::Attribute(pNode, "nowrap") != NULL;
			if(pNode->uTag == TAG_TH)
			{
				pStyle->bBold = true;
				pStyle->uAlign = TEXTALIGN_CENTER;
			}
			break;
		case TAG_B: case TAG_STRONG:
			pStyle->bBold = true;
			break;
		case TAG_I: case TAG_EM: case TAG_CITE: case TAG_DFN: case TAG_VAR: //There is no italic font: they are only a bit lighter.
			pStyle->uColor = (pStyle->uColor == 0x000000) ? 0x404060 : pStyle->uColor;
			break;
		case TAG_U: case TAG_INS:
			pStyle->bUnderline = true;
			break;
		case TAG_S: case TAG_STRIKE: case TAG_DEL:
			pStyle->bStrike = true;
			break;
		case TAG_MARK:
			pStyle->uBack = 0xFFFF00;
			break;
		case TAG_NOBR:
			pStyle->bNoWrap = true;
			break;
		case TAG_BIG:
			pStyle->iFontSize = pStyle->iFontSize * 6 / 5;
			break;
		case TAG_SMALL: case TAG_SUB: case TAG_SUP:
			pStyle->iFontSize = pStyle->iFontSize * 5 / 6;
			break;
		case TAG_FONT:
		{
			static const int iFontSizes[8] = { 10, 10, 13, 16, 18, 24, 32, 48 };
			const char *sSize = HtmlDocument::Attribute(pNode, "size");
			sColor = HtmlDocument::Attribute(pNode, "color");
			pStyle->uColor = sColor ? ParseColor(sColor, pStyle->uColor) : pStyle->uColor;
			if(sSize && *sSize)
			{
				int iSize = (*sSize == '+' || *sSize == '-') ? 3 + atoi(sSize) : atoi(sSize);
				iSize = (iSize < 1) ? 1 : (iSize > 7) ? 7 : iSize;
				pStyle->iFontSize = iFontSizes[iSize];
			}
			break;
		}
		case TAG_A:
			if(HtmlDocument::Attribute(pNode, "href"))
			{
				pStyle->uColor = uLink;
				pStyle->bUnderline = true;
			}
			break;
	}

	if(sAlign)
	{
		pStyle->uAlign = Same(sAlign, "center") || Same(sAlign, "middle") ? TEXTALIGN_CENTER : Same(sAlign, "right") ? TEXTALIGN_RIGHT : Same(sAlign, "left") ? TEXTALIGN_LEFT : pStyle->uAlign;
	}
	if(pStyle->uDisplay != DISPLAY_INLINE)
	{
		sColor = HtmlDocument::Attribute(pNode, "bgcolor");
		pStyle->uBack = sColor ? ParseColor(sColor, pStyle->uBack) : pStyle->uBack;
	}
	if(HtmlDocument::Attribute(pNode, "hidden"))
	{
		pStyle->uDisplay = DISPLAY_NONE;
	}
}

bool StyleSheet::Apply(HtmlDocument *pDocument, uint uLink)
{
	STYLE Page;
	memset(&Page, 0, sizeof(Page));
	Page.iFontSize = ROOT_SIZE;
	Page.uBehind = NO_COLOR;

	for(HTMLNODE *pNode = pDocument->Root(); pNode; pNode = HtmlDocument::Next(pNode, pDocument->Root()))
	{
		if(pNode->uTag == TAG_NONE)
		{
			continue;
		}
		if(!pNode->pStyle)
		{
			pNode->pStyle = (STYLE *)pDocument->Allocate(sizeof(STYLE));
			if(!pNode->pStyle)
			{
				return false;
			}
		}
		const STYLE *pParent = pNode->pParent ? pNode->pParent->pStyle : &Page;
		STYLE *pStyle = pNode->pStyle;
		*pStyle = *pParent;
		pStyle->uBack = NO_COLOR;
		pStyle->uDisplay = DISPLAY_INLINE;
		pStyle->bMarginAuto = false;
		memset(pStyle->iMargin, 0, sizeof(pStyle->iMargin));
		memset(pStyle->iPadding, 0, sizeof(pStyle->iPadding));
		memset(pStyle->uBorder, 0, sizeof(pStyle->uBorder));
		pStyle->uBorderColor = 0x808080;
		pStyle->iWidth = CSS_AUTO;
		pStyle->iMaxWidth = CSS_AUTO;
		pStyle->iHeight = CSS_AUTO;

		ApplyTag(pNode, pStyle, uLink);
		for(uint uRule = 0; uRule < this->uRuleCount; uRule++)
		{
			if(Matches(this->pRules[uRule].pPart, pNode))
			{
				Declare(pStyle, pParent, this->pRules[uRule].sDeclarations);
			}
		}
		const char *sInline = HtmlDocument::Attribute(pNode, "style");
		if(sInline)
		{
			Declare(pStyle, pParent, sInline);
		}
		if(pStyle->uDisplay != DISPLAY_INLINE)
		{
			pStyle->uBehind = NO_COLOR;
		}
		else if(pStyle->uBack != NO_COLOR)
		{
			pStyle->uBehind = pStyle->uBack;
		}
		if(pNode->uTag == TAG_HEAD)
		{
			pStyle->uDisplay = DISPLAY_NONE;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

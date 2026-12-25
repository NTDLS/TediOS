////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_TEXTBUFFER_CPP_
#define _TEXT_TEXTBUFFER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextBuffer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextBuffer::TextBuffer(void)
{
	this->pText = NULL;
	this->uLength = 0;
	this->uSize = 0;
}

TextBuffer::~TextBuffer(void)
{
	free(this->pText);
}

//It doubles, so that adding many small pieces stays fast. There is always room for the null.
bool TextBuffer::Reserve(uint uMore)
{
	const uint uNeeded = this->uLength + uMore + 1;
	if(uNeeded <= this->uSize)
	{
		return true;
	}
	uint uNew = this->uSize ? this->uSize * 2 : 64;
	if(uNew < uNeeded)
	{
		uNew = uNeeded;
	}
	char *pNew = (char *)realloc(this->pText, uNew);
	if(!pNew)
	{
		return false;
	}
	this->pText = pNew;
	this->uSize = uNew;
	return true;
}

void TextBuffer::Add(const char *pText, uint uLength)
{
	if(this->Reserve(uLength))
	{
		memcpy(this->pText + this->uLength, pText, uLength);
		this->uLength += uLength;
		this->pText[this->uLength] = '\0';
	}
}

void TextBuffer::Add(const char *sText)
{
	this->Add(sText, strlen(sText));
}

void TextBuffer::Add(char cChar)
{
	this->Add(&cChar, 1);
}

void TextBuffer::AddNumber(uint uValue)
{
	char sNumber[16];
	snprintf(sNumber, sizeof(sNumber), "%u", uValue);
	this->Add(sNumber);
}

void TextBuffer::AddHtml(const char *sText)
{
	for(; *sText; sText++)
	{
		const byte uChar = (byte)*sText;
		if(uChar >= 128 || uChar == '&' || uChar == '<' || uChar == '>' || uChar == '"')
		{
			this->Add("&#");
			this->AddNumber(Charset::FromFont(uChar));
			this->Add(';');
		}
		else{
			this->Add(*sText);
		}
	}
}

void TextBuffer::Clear(void)
{
	this->Cut(0);
}

void TextBuffer::Cut(uint uLength)
{
	if(this->pText && uLength <= this->uLength)
	{
		this->uLength = uLength;
		this->pText[uLength] = '\0';
	}
}

char *TextBuffer::Take(void)
{
	char *pTaken = this->pText;
	this->pText = NULL;
	this->uLength = 0;
	this->uSize = 0;
	return pTaken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *CopyString(const char *sText)
{
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
	}
	return sCopy;
}

void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText, uSize - 1);
	sOut[uSize - 1] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Code page 437 in Unicode: the characters before the space, but not those that text uses for something else, and the upper half.
static const ushort gFirst437[32] = {
	0x0000, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x0009, 0x000A, 0x2642, 0x2640, 0x000D, 0x266B, 0x263C,
	0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC
};
static const ushort gFont437[128] = {
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
	0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
	0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
	0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0
};

//0x80 to 0x9F of Windows-1252, the rest is the same as Unicode.
static const ushort gWindows[32] = {
	0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
	0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178
};

//What the font does not have: the closest that it does.
static const struct {
	ushort uFirst;
	ushort uLast;
	const char *sText;
} gReplacements[] = {
	{ 0x00A6, 0x00A6, "|" }, { 0x00A7, 0x00A7, "\x15" }, { 0x00A8, 0x00A8, "\"" }, { 0x00A9, 0x00A9, "(c)" }, { 0x00AD, 0x00AD, "" },
	{ 0x00AE, 0x00AE, "(R)" }, { 0x00AF, 0x00AF, "-" }, { 0x00B3, 0x00B3, "3" }, { 0x00B4, 0x00B4, "'" }, { 0x00B6, 0x00B6, "\x14" },
	{ 0x00B8, 0x00B8, "," }, { 0x00B9, 0x00B9, "1" }, { 0x00BE, 0x00BE, "3/4" }, { 0x00C0, 0x00C3, "A" }, { 0x00C8, 0x00CB, "E" },
	{ 0x00CC, 0x00CF, "I" }, { 0x00D0, 0x00D0, "D" }, { 0x00D2, 0x00D5, "O" }, { 0x00D7, 0x00D7, "x" }, { 0x00D8, 0x00D8, "O" },
	{ 0x00D9, 0x00DB, "U" }, { 0x00DD, 0x00DD, "Y" }, { 0x00E3, 0x00E3, "a" }, { 0x00F0, 0x00F0, "d" }, { 0x00F5, 0x00F5, "o" },
	{ 0x00F8, 0x00F8, "o" }, { 0x00FD, 0x00FD, "y" }, { 0x0100, 0x0105, "a" }, { 0x0106, 0x010D, "c" }, { 0x010E, 0x0111, "d" },
	{ 0x0112, 0x011B, "e" }, { 0x011C, 0x0123, "g" }, { 0x0128, 0x0131, "i" }, { 0x0139, 0x0142, "l" }, { 0x0143, 0x0148, "n" },
	{ 0x014C, 0x0151, "o" }, { 0x0152, 0x0152, "OE" }, { 0x0153, 0x0153, "oe" }, { 0x0154, 0x0159, "r" }, { 0x015A, 0x0161, "s" },
	{ 0x0162, 0x0167, "t" }, { 0x0168, 0x0173, "u" }, { 0x0178, 0x0178, "Y" }, { 0x0179, 0x017E, "z" }, { 0x02C6, 0x02C6, "^" },
	{ 0x02DC, 0x02DC, "~" }, { 0x03A9, 0x03A9, "\xEA" }, { 0x03B2, 0x03B2, "\xE1" }, { 0x03BC, 0x03BC, "\xE6" },
	{ 0x2002, 0x200A, " " }, { 0x200B, 0x200F, "" }, { 0x2010, 0x2013, "-" }, { 0x2014, 0x2015, "\xC4" }, { 0x2018, 0x201B, "'" },
	{ 0x201C, 0x201F, "\"" }, { 0x2020, 0x2021, "+" }, { 0x2022, 0x2022, "\xF9" }, { 0x2026, 0x2026, "..." }, { 0x202F, 0x202F, "\xFF" },
	{ 0x2030, 0x2030, "%%" }, { 0x2032, 0x2032, "'" }, { 0x2033, 0x2033, "\"" }, { 0x2039, 0x2039, "<" }, { 0x203A, 0x203A, ">" },
	{ 0x2060, 0x2064, "" }, { 0x20AC, 0x20AC, "EUR" }, { 0x2122, 0x2122, "(TM)" }, { 0x2190, 0x2190, "\x1B" }, { 0x2191, 0x2191, "\x18" },
	{ 0x2192, 0x2192, "\x1A" }, { 0x2193, 0x2193, "\x19" }, { 0x2194, 0x2194, "\x1D" }, { 0x2212, 0x2212, "-" }, { 0x2215, 0x2215, "/" },
	{ 0x2260, 0x2260, "!=" }, { 0x25AA, 0x25AB, "\xF9" }, { 0x25B2, 0x25B2, "\x1E" }, { 0x25B6, 0x25BA, "\x10" }, { 0x25BC, 0x25BC, "\x1F" },
	{ 0x25C0, 0x25C4, "\x11" }, { 0x25CB, 0x25CF, "\xF9" }, { 0x263A, 0x263A, "\x01" }, { 0x263B, 0x263B, "\x02" }, { 0x2660, 0x2660, "\x06" }, { 0x2663, 0x2663, "\x05" },
	{ 0x2665, 0x2665, "\x03" }, { 0x2666, 0x2666, "\x04" }, { 0x2713, 0x2714, "\xFB" }, { 0xFE00, 0xFE0F, "" }, { 0xFEFF, 0xFEFF, "" }
};

//The names of characters in HTML, like &eacute;.
static const struct {
	const char *sName;
	ushort uCode;
} gEntities[] = {
	{ "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 }, { "AMP", '&' }, { "LT", '<' },
	{ "GT", '>' }, { "QUOT", '"' }, { "iexcl", 0xA1 }, { "cent", 0xA2 }, { "pound", 0xA3 }, { "curren", 0xA4 }, { "yen", 0xA5 },
	{ "brvbar", 0xA6 }, { "sect", 0xA7 }, { "uml", 0xA8 }, { "copy", 0xA9 }, { "ordf", 0xAA }, { "laquo", 0xAB }, { "not", 0xAC },
	{ "shy", 0xAD }, { "reg", 0xAE }, { "macr", 0xAF }, { "deg", 0xB0 }, { "plusmn", 0xB1 }, { "sup2", 0xB2 }, { "sup3", 0xB3 },
	{ "acute", 0xB4 }, { "micro", 0xB5 }, { "para", 0xB6 }, { "middot", 0xB7 }, { "cedil", 0xB8 }, { "sup1", 0xB9 }, { "ordm", 0xBA },
	{ "raquo", 0xBB }, { "frac14", 0xBC }, { "frac12", 0xBD }, { "frac34", 0xBE }, { "iquest", 0xBF }, { "Agrave", 0xC0 },
	{ "Aacute", 0xC1 }, { "Acirc", 0xC2 }, { "Atilde", 0xC3 }, { "Auml", 0xC4 }, { "Aring", 0xC5 }, { "AElig", 0xC6 }, { "Ccedil", 0xC7 },
	{ "Egrave", 0xC8 }, { "Eacute", 0xC9 }, { "Ecirc", 0xCA }, { "Euml", 0xCB }, { "Igrave", 0xCC }, { "Iacute", 0xCD }, { "Icirc", 0xCE },
	{ "Iuml", 0xCF }, { "ETH", 0xD0 }, { "Ntilde", 0xD1 }, { "Ograve", 0xD2 }, { "Oacute", 0xD3 }, { "Ocirc", 0xD4 }, { "Otilde", 0xD5 },
	{ "Ouml", 0xD6 }, { "times", 0xD7 }, { "Oslash", 0xD8 }, { "Ugrave", 0xD9 }, { "Uacute", 0xDA }, { "Ucirc", 0xDB }, { "Uuml", 0xDC },
	{ "Yacute", 0xDD }, { "szlig", 0xDF }, { "agrave", 0xE0 }, { "aacute", 0xE1 }, { "acirc", 0xE2 }, { "atilde", 0xE3 }, { "auml", 0xE4 },
	{ "aring", 0xE5 }, { "aelig", 0xE6 }, { "ccedil", 0xE7 }, { "egrave", 0xE8 }, { "eacute", 0xE9 }, { "ecirc", 0xEA }, { "euml", 0xEB },
	{ "igrave", 0xEC }, { "iacute", 0xED }, { "icirc", 0xEE }, { "iuml", 0xEF }, { "eth", 0xF0 }, { "ntilde", 0xF1 }, { "ograve", 0xF2 },
	{ "oacute", 0xF3 }, { "ocirc", 0xF4 }, { "otilde", 0xF5 }, { "ouml", 0xF6 }, { "divide", 0xF7 }, { "oslash", 0xF8 }, { "ugrave", 0xF9 },
	{ "uacute", 0xFA }, { "ucirc", 0xFB }, { "uuml", 0xFC }, { "yacute", 0xFD }, { "yuml", 0xFF }, { "OElig", 0x152 }, { "oelig", 0x153 },
	{ "Scaron", 0x160 }, { "scaron", 0x161 }, { "ensp", 0x2002 }, { "emsp", 0x2003 }, { "thinsp", 0x2009 }, { "zwnj", 0x200C },
	{ "zwj", 0x200D }, { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "sbquo", 0x201A },
	{ "ldquo", 0x201C }, { "rdquo", 0x201D }, { "bdquo", 0x201E }, { "dagger", 0x2020 }, { "Dagger", 0x2021 }, { "bull", 0x2022 },
	{ "hellip", 0x2026 }, { "permil", 0x2030 }, { "prime", 0x2032 }, { "lsaquo", 0x2039 }, { "rsaquo", 0x203A }, { "euro", 0x20AC },
	{ "trade", 0x2122 }, { "larr", 0x2190 }, { "uarr", 0x2191 }, { "rarr", 0x2192 }, { "darr", 0x2193 }, { "harr", 0x2194 },
	{ "minus", 0x2212 }, { "infin", 0x221E }, { "asymp", 0x2248 }, { "ne", 0x2260 }, { "equiv", 0x2261 }, { "le", 0x2264 }, { "ge", 0x2265 },
	{ "spades", 0x2660 }, { "clubs", 0x2663 }, { "hearts", 0x2665 }, { "diams", 0x2666 }, { "alpha", 0x3B1 }, { "beta", 0x3B2 },
	{ "gamma", 0x3B3 }, { "delta", 0x3B4 }, { "epsilon", 0x3B5 }, { "lambda", 0x3BB }, { "mu", 0x3BC }, { "pi", 0x3C0 }, { "sigma", 0x3C3 },
	{ "tau", 0x3C4 }, { "phi", 0x3C6 }, { "omega", 0x3C9 }, { "Omega", 0x3A9 }, { "Sigma", 0x3A3 }, { "radic", 0x221A }
};

uint Charset::FromWindows(byte uByte)
{
	return (uByte >= 0x80 && uByte < 0xA0) ? gWindows[uByte - 0x80] : uByte;
}

uint Charset::FromFont(byte uByte)
{
	return (uByte >= 0x80) ? gFont437[uByte - 0x80] : (uByte < ' ') ? gFirst437[uByte] : uByte;
}

uint Charset::NextUTF8(const char **ppText, const char *pEnd)
{
	const byte *pText = (const byte *)*ppText;
	const uint uFirst = pText[0];
	const uint uMore = (uFirst >= 0xC2 && uFirst < 0xE0) ? 1 : (uFirst >= 0xE0 && uFirst < 0xF0) ? 2 : (uFirst >= 0xF0 && uFirst < 0xF5) ? 3 : 0;
	uint uCode = uFirst & (0x3F >> uMore);
	for(uint uByte = 1; uByte <= uMore; uByte++)
	{
		if(*ppText + uByte >= pEnd || (pText[uByte] & 0xC0) != 0x80)
		{
			(*ppText)++;
			return FromWindows((byte)uFirst); //Cut off, or not UTF-8 at all.
		}
		uCode = (uCode << 6) | (pText[uByte] & 0x3F);
	}
	*ppText += uMore + 1;
	return uMore ? uCode : FromWindows((byte)uFirst);
}

uint Charset::Entity(const char **ppText, const char *pTextEnd)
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

void Charset::AddForFont(TextBuffer *pOut, uint uCode)
{
	if(uCode < 0x80)
	{
		pOut->Add((uCode < ' ' || uCode == 0x7F) ? ' ' : (char)uCode);
		return;
	}
	for(uint uChar = 0; uChar < 128; uChar++)
	{
		if(gFont437[uChar] == uCode)
		{
			pOut->Add((char)(0x80 + uChar));
			return;
		}
	}
	for(uint uEntry = 0; uEntry < sizeof(gReplacements) / sizeof(gReplacements[0]); uEntry++)
	{
		if(uCode >= gReplacements[uEntry].uFirst && uCode <= gReplacements[uEntry].uLast)
		{
			pOut->Add(gReplacements[uEntry].sText);
			return;
		}
	}
	pOut->Add((uCode >= 0xFF01 && uCode <= 0xFF5E) ? (char)(uCode - 0xFEE0) : '?'); //Wide ASCII, or unknown.
}

void Charset::AddUTF8(TextBuffer *pOut, uint uCode)
{
	if(uCode < 0x80)
	{
		pOut->Add((char)uCode);
	}
	else if(uCode < 0x800)
	{
		pOut->Add((char)(0xC0 | (uCode >> 6)));
		pOut->Add((char)(0x80 | (uCode & 0x3F)));
	}
	else if(uCode < 0x10000)
	{
		pOut->Add((char)(0xE0 | (uCode >> 12)));
		pOut->Add((char)(0x80 | ((uCode >> 6) & 0x3F)));
		pOut->Add((char)(0x80 | (uCode & 0x3F)));
	}
	else if(uCode < 0x110000)
	{
		pOut->Add((char)(0xF0 | (uCode >> 18)));
		pOut->Add((char)(0x80 | ((uCode >> 12) & 0x3F)));
		pOut->Add((char)(0x80 | ((uCode >> 6) & 0x3F)));
		pOut->Add((char)(0x80 | (uCode & 0x3F)));
	}
}

void Charset::UTF8ToFont(TextBuffer *pOut, const char *sText)
{
	const char *pEnd = sText + strlen(sText);
	while(sText < pEnd)
	{
		AddForFont(pOut, NextUTF8(&sText, pEnd));
	}
}

void Charset::FontToUTF8(TextBuffer *pOut, const char *sText)
{
	for(; *sText; sText++)
	{
		AddUTF8(pOut, FromFont((byte)*sText));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

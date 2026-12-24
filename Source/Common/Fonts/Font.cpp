////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FONTS_FONT_CPP_
#define _FONTS_FONT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Font.h. stb_truetype.h does the real work: see README.txt.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")

#include "../STDLib.H"
#include "../sprintf.H"
#include "../Float.H"
#include "../Application/API.h"
#include "Font.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//SSE2 has an instruction for it.
static double SquareRoot(double dValue)
{
	double dRoot;
	__asm__("sqrtsd %1, %0" : "=x"(dRoot) : "x"(dValue));
	return dRoot;
}

//Only the functions that are used here are compiled in, and those do not need the last three.
#define STBTT_ifloor(x)		((int)floor(x))
#define STBTT_iceil(x)		((int)ceil(x))
#define STBTT_sqrt(x)		SquareRoot(x)
#define STBTT_fabs(x)		fabs(x)
#define STBTT_malloc(x, u)	((void)(u), malloc(x))
#define STBTT_free(x, u)	((void)(u), free(x))
#define STBTT_assert(x)		((void)0)
#define STBTT_strlen(x)		strlen(x)
#define STBTT_memcpy		memcpy
#define STBTT_memset		memset
#define STBTT_pow(x, y)		(0.0)
#define STBTT_fmod(x, y)	(0.0)
#define STBTT_cos(x)		(0.0)
#define STBTT_acos(x)		(0.0)

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#pragma GCC diagnostic pop

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FONTS_DIRECTORY		"System\\Fonts"
#define FONT_EXTENSION		".ttf"
#define BOLD_ENDING			"_Bold"
#define FALLBACK_FONT		"DejaVuSansMono"	//For the characters that a font does not have. It has all of code page 437.
#define MAX_FONT_FILE		(16 * 1024 * 1024)
#define MAX_GLYPH			1024	//Pixels. No character comes close to it.
#define PIXELS_PER_INCH		96
#define POINTS_PER_INCH		72
#define TABLE_ENTRY_SIZE	16		//In the list of tables at the start of a font, after FIRST_TABLE bytes.
#define FIRST_TABLE			12
#define TABLE_HEAD			0x68656164	//"head"

//The file of a font, which all its sizes use.
typedef struct _tag_Font_Face {
	char sFile[FONT_MAX_NAME + 8];	//Without the directory and the extension.
	byte *pData;
	stbtt_fontinfo Info;
	struct _tag_Font_Face *pNext;
} FONTFACE;

//Where a character comes from: the font, or the one with the characters that it does not have.
typedef struct _tag_Glyph_Source {
	const stbtt_fontinfo *pInfo;
	float fScaleX;
	float fScaleY;
} GLYPHSOURCE;

//All zero at the start: no constructors.
static Mutex FontsLock;
static FONTFACE *pFaceList;
static Font *pFontList;

//Code page 437 in Unicode: the characters before the space, and those from 128. The others are the same.
static const ushort gFirstCharacters[32] = {
	0x0000, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,
	0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC
};

static const ushort gLastCharacters[128] = {
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
	0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
	0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
	0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int CodePoint(int iCharacter)
{
	if(iCharacter < 32)
	{
		return gFirstCharacters[iCharacter];
	}
	return (iCharacter == 127) ? 0x2302 : (iCharacter > 127) ? gLastCharacters[iCharacter - 128] : iCharacter;
}

//For what is not negative.
static int Round(float fValue)
{
	return STBTT_ifloor(fValue + 0.5f);
}

//"Cascadia Mono" is "CascadiaMono". Only letters, digits and _, so that a name can not leave the directory of the fonts.
static bool FileOfName(const char *sName, char *sOut)
{
	int iLength = 0;
	for(; sName && *sName; sName++)
	{
		const char c = *sName;
		if(c == ' ')
		{
			continue;
		}
		if(iLength >= FONT_MAX_NAME - 1 || !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return false;
		}
		sOut[iLength++] = c;
	}
	sOut[iLength] = '\0';
	return iLength > 0;
}

//The complete path of the file of a font. False when there is no directory with fonts.
static bool PathOf(const char *sFile, char *sOut)
{
	char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile(FONTS_DIRECTORY, sDirectory))
	{
		return false;
	}
	return snprintf(sOut, APPLICATION_MAX_PATH, "%s\\%s" FONT_EXTENSION, sDirectory, sFile) < APPLICATION_MAX_PATH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The sum of a table, as the font has it in its list of tables.
static uint ChecksumOf(byte *pTable, uint uLength)
{
	uint uSum = 0;
	uint uByte = 0;
	for(; uByte + 4 <= uLength; uByte += 4)
	{
		uSum += ttULONG(pTable + uByte);
	}
	for(uint uShift = 24; uByte < uLength; uByte++, uShift -= 8)
	{
		uSum += (uint)pTable[uByte] << uShift;
	}
	return uSum;
}

//Whether every table is in the file, without a change. stb_truetype trusts the file, so a damaged one would read past its end, and no
//	window could be opened when it is the font of the user.
static bool IsUndamaged(const byte *pData, uint uSize)
{
	if(uSize < FIRST_TABLE)
	{
		return false;
	}
	const uint uTables = ttUSHORT((byte *)pData + 4);
	if(FIRST_TABLE + uTables * TABLE_ENTRY_SIZE > uSize)
	{
		return false;
	}
	for(uint uTable = 0; uTable < uTables; uTable++)
	{
		byte *pEntry = (byte *)pData + FIRST_TABLE + uTable * TABLE_ENTRY_SIZE;
		const uint uOffset = ttULONG(pEntry + 8);
		const uint uLength = ttULONG(pEntry + 12);
		if(uOffset > uSize || uLength > uSize - uOffset)
		{
			return false;
		}
		//Not of "head", which has a sum of the whole file: fonts, like Roboto, do not agree on how that one counts.
		const bool bHead = (ttULONG(pEntry) == TABLE_HEAD);
		if(!bHead && ChecksumOf((byte *)pData + uOffset, uLength) != ttULONG(pEntry + 4))
		{
			return false;
		}
	}
	return true;
}

static void FreeFace(FONTFACE *pFace)
{
	free(pFace->pData);
	free(pFace);
}

//Reads the file of a font. NULL if it is not there, or not a font. FreeFace() it.
static FONTFACE *ReadFace(const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	File Input;
	if(strlen(sFile) >= sizeof(((FONTFACE *)0)->sFile) || !PathOf(sFile, sPath) || !Input.Open(sPath, FILE_READ) || Input.Size() > MAX_FONT_FILE)
	{
		return NULL;
	}
	const uint uSize = (uint)Input.Size();
	FONTFACE *pFace = (FONTFACE *)malloc(sizeof(FONTFACE));
	if(!pFace)
	{
		return NULL;
	}
	memset(pFace, 0, sizeof(FONTFACE));
	strcpy(pFace->sFile, sFile);
	pFace->pData = (byte *)malloc(uSize + 1);
	if(!pFace->pData || Input.Read(pFace->pData, uSize) != uSize || !IsUndamaged(pFace->pData, uSize)
		|| !stbtt_InitFont(&pFace->Info, pFace->pData, 0))
	{
		FreeFace(pFace);
		return NULL;
	}
	return pFace;
}

//The font with this file, if it was read before. The lock must be held.
static FONTFACE *FindFace(const char *sFile)
{
	FONTFACE *pFace = pFaceList;
	while(pFace && strcmpi(pFace->sFile, sFile) != 0)
	{
		pFace = pFace->pNext;
	}
	return pFace;
}

//The same, but reads it when it was not. The lock must be held.
static FONTFACE *GetFace(const char *sFile)
{
	FONTFACE *pFace = FindFace(sFile);
	if(!pFace)
	{
		pFace = ReadFace(sFile);
		if(pFace)
		{
			pFace->pNext = pFaceList;
			pFaceList = pFace;
		}
	}
	return pFace;
}

//In the units of the font.
static int AdvanceOf(const stbtt_fontinfo *pInfo, int iCodePoint)
{
	int iAdvance;
	int iBearing;
	stbtt_GetCodepointHMetrics(pInfo, iCodePoint, &iAdvance, &iBearing);
	return iAdvance;
}

static bool IsFixed(const stbtt_fontinfo *pInfo)
{
	const int iAdvance = AdvanceOf(pInfo, 'W');
	return iAdvance > 0 && AdvanceOf(pInfo, 'i') == iAdvance && AdvanceOf(pInfo, '.') == iAdvance;
}

//In the font, 0 if it does not have the character. Character 0 is none.
static int GlyphOf(const stbtt_fontinfo *pInfo, int iCharacter)
{
	const int iCodePoint = CodePoint(iCharacter);
	return iCodePoint ? stbtt_FindGlyphIndex(pInfo, iCodePoint) : 0;
}

static bool HasAllCharacters(const stbtt_fontinfo *pInfo)
{
	for(int iCharacter = 1; iCharacter < FONT_CHARACTERS; iCharacter++)
	{
		if(GlyphOf(pInfo, iCharacter) == 0)
		{
			return false;
		}
	}
	return true;
}

static float ScaleOf(const stbtt_fontinfo *pInfo, int iSize)
{
	return stbtt_ScaleForMappingEmToPixels(pInfo, (float)(iSize * PIXELS_PER_INCH) / POINTS_PER_INCH);
}

//The name that the font has in its file. The name of the file when Get() would not find the font by it.
static void NameOf(const FONTFACE *pFace, char *sOut)
{
	int iBytes = 0;
	const char *pName = stbtt_GetFontNameString(&pFace->Info, &iBytes, STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
		STBTT_MS_LANG_ENGLISH, 1);
	int iLength = 0;
	for(int iByte = 0; pName && iByte + 1 < iBytes && iLength < FONT_MAX_NAME - 1; iByte += 2)
	{
		sOut[iLength++] = pName[iByte] ? '?' : pName[iByte + 1]; //UTF-16, the high byte is first.
	}
	sOut[iLength] = '\0';

	char sFile[FONT_MAX_NAME];
	if(!FileOfName(sOut, sFile) || strcmpi(sFile, pFace->sFile) != 0)
	{
		strncpy(sOut, pFace->sFile, FONT_MAX_NAME - 1);
		sOut[FONT_MAX_NAME - 1] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Font *Font::Get(const char *sName, int iSize, bool bBold)
{
	char sFile[FONT_MAX_NAME];
	if(!FileOfName(sName, sFile) || iSize < FONT_MIN_SIZE || iSize > FONT_MAX_SIZE)
	{
		return NULL;
	}
	MutexGuard Guard(&FontsLock);

	FONTFACE *pFace = NULL;
	if(bBold)
	{
		char sBold[FONT_MAX_NAME + 8];
		snprintf(sBold, sizeof(sBold), "%s" BOLD_ENDING, sFile);
		pFace = GetFace(sBold);
		bBold = pFace != NULL;
	}
	pFace = pFace ? pFace : GetFace(sFile);
	if(!pFace)
	{
		return NULL;
	}
	for(Font *pFont = pFontList; pFont; pFont = pFont->pNext)
	{
		char sOther[FONT_MAX_NAME];
		if(pFont->iSize == iSize && pFont->bBold == bBold && FileOfName(pFont->sName, sOther) && strcmpi(sOther, sFile) == 0)
		{
			return pFont;
		}
	}

	Font *pFont = new Font();
	if(!pFont)
	{
		return NULL;
	}
	strncpy(pFont->sName, sName, FONT_MAX_NAME - 1);
	pFont->sName[FONT_MAX_NAME - 1] = '\0';
	pFont->iSize = iSize;
	pFont->bBold = bBold;
	//Only for as long as it is needed, when it is not used itself.
	FONTFACE *pKept = FindFace(FALLBACK_FONT);
	FONTFACE *pFallback = HasAllCharacters(&pFace->Info) ? NULL : pKept ? pKept : ReadFace(FALLBACK_FONT);
	const bool bRendered = pFont->Render(&pFace->Info, pFallback ? &pFallback->Info : NULL);
	if(pFallback && pFallback != pKept)
	{
		FreeFace(pFallback);
	}
	if(!bRendered)
	{
		delete pFont;
		return NULL;
	}
	pFont->pNext = pFontList;
	pFontList = pFont;
	return pFont;
}

//Makes the pictures of all characters at once: after that nothing changes, so threads need no lock to draw.
//	pFallbackInfo is a font for the characters that it does not have, or NULL.
bool Font::Render(const void *pFontInfo, const void *pFallbackInfo)
{
	const stbtt_fontinfo *pInfo = (const stbtt_fontinfo *)pFontInfo;
	const stbtt_fontinfo *pOther = (const stbtt_fontinfo *)pFallbackInfo;
	const float fScale = ScaleOf(pInfo, this->iSize);
	int iAscent;
	int iDescent;	//Below the line, so it is negative.
	int iGap;
	stbtt_GetFontVMetrics(pInfo, &iAscent, &iDescent, &iGap);
	const int iBaseLine = STBTT_iceil(iAscent * fScale);
	this->iHeight = iBaseLine + STBTT_iceil(-iDescent * fScale) + ((iGap > 0) ? Round(iGap * fScale) : 0);

	//Characters start at a whole pixel. With a fixed width they are made a little wider or narrower for it, so that lines of characters
	//	for drawing have no gaps.
	this->bFixedWidth = IsFixed(pInfo);
	float fScaleX = fScale;
	int iFixedAdvance = 0;
	if(this->bFixedWidth)
	{
		const int iAdvance = AdvanceOf(pInfo, 'W');
		iFixedAdvance = Round(iAdvance * fScale);
		iFixedAdvance = (iFixedAdvance < 1) ? 1 : iFixedAdvance;
		fScaleX = (float)iFixedAdvance / iAdvance;
	}

	const float fOther = pOther ? ScaleOf(pOther, this->iSize) : 0.0f;
	const int iOtherAdvance = pOther ? AdvanceOf(pOther, 'W') : 0;
	const GLYPHSOURCE Own = { pInfo, fScaleX, fScale };
	const GLYPHSOURCE Other = { pOther, (this->bFixedWidth && iOtherAdvance > 0) ? (float)iFixedAdvance / iOtherAdvance : fOther, fOther };

	const GLYPHSOURCE *pSources[FONT_CHARACTERS];
	int iGlyphs[FONT_CHARACTERS];
	uint uTotal = 0;
	for(int iCharacter = 0; iCharacter < FONT_CHARACTERS; iCharacter++)
	{
		int iGlyph = GlyphOf(pInfo, iCharacter);
		const int iOtherGlyph = (iGlyph == 0 && pOther) ? GlyphOf(pOther, iCharacter) : 0;
		const GLYPHSOURCE *pSource = iOtherGlyph ? &Other : &Own;
		iGlyph = iOtherGlyph ? iOtherGlyph : iGlyph;
		pSources[iCharacter] = pSource;
		iGlyphs[iCharacter] = iGlyph;
		int iAdvance;
		int iBearing;
		stbtt_GetGlyphHMetrics(pSource->pInfo, iGlyph, &iAdvance, &iBearing);

		FONTGLYPH *pGlyph = &this->Glyphs[iCharacter];
		memset(pGlyph, 0, sizeof(FONTGLYPH));
		pGlyph->iAdvance = (short)(this->bFixedWidth ? iFixedAdvance : Round(iAdvance * pSource->fScaleX));
		if(iGlyph == 0 && iCharacter < 32)
		{
			continue; //Not the box of a missing character: these are rarely meant to be seen.
		}
		int iLeft;
		int iTop;
		int iRight;
		int iBottom;
		stbtt_GetGlyphBitmapBox(pSource->pInfo, iGlyph, pSource->fScaleX, pSource->fScaleY, &iLeft, &iTop, &iRight, &iBottom);
		if(iRight - iLeft > MAX_GLYPH || iBottom - iTop > MAX_GLYPH || iLeft < -MAX_GLYPH || iTop < -MAX_GLYPH || iRight > MAX_GLYPH || iBottom > MAX_GLYPH)
		{
			continue; //The file is damaged.
		}
		pGlyph->iLeft = (short)iLeft;
		pGlyph->iTop = (short)(iBaseLine + iTop);
		pGlyph->iWidth = (short)(iRight - iLeft);
		pGlyph->iHeight = (short)(iBottom - iTop);
		uTotal += (uint)((iRight - iLeft) * (iBottom - iTop));
	}

	this->pPictures = (byte *)malloc(uTotal + 1);
	if(!this->pPictures)
	{
		return false;
	}
	memset(this->pPictures, 0, uTotal + 1);
	byte *pNextPicture = this->pPictures;
	for(int iCharacter = 0; iCharacter < FONT_CHARACTERS; iCharacter++)
	{
		FONTGLYPH *pGlyph = &this->Glyphs[iCharacter];
		if(pGlyph->iWidth > 0 && pGlyph->iHeight > 0)
		{
			const GLYPHSOURCE *pSource = pSources[iCharacter];
			stbtt_MakeGlyphBitmap(pSource->pInfo, pNextPicture, pGlyph->iWidth, pGlyph->iHeight, pGlyph->iWidth, pSource->fScaleX, pSource->fScaleY,
				iGlyphs[iCharacter]);
			pGlyph->pAlpha = pNextPicture;
			pNextPicture += pGlyph->iWidth * pGlyph->iHeight;
		}
	}
	return true;
}

int Font::TextWidth(const char *sText, int iLength) const
{
	int iWidth = 0;
	for(int iChar = 0; sText && sText[iChar] && sText[iChar] != '\n' && iChar != iLength; iChar++)
	{
		iWidth += this->CharWidth(sText[iChar]);
	}
	return iWidth;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool EndsWith(const char *sName, const char *sEnding)
{
	const uint uName = strlen(sName);
	const uint uEnding = strlen(sEnding);
	return uName > uEnding && strcmpi(sName + uName - uEnding, sEnding) == 0;
}

uint Font::List(FONTINFO *pOut, uint uMaxCount)
{
	char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile(FONTS_DIRECTORY, sDirectory))
	{
		return 0;
	}
	MutexGuard Guard(&FontsLock);
	uint uCount = 0;
	uint uPosition = 0;
	SYSFILEINFO Entry;
	uint uRead;
	while(uCount < uMaxCount && (uRead = FileSystem::ReadDirectory(sDirectory, &uPosition, &Entry, 1)) != 0 && uRead != FILE_ERROR)
	{
		if((Entry.uAttributes & FILEATTRIB_DIRECTORY) || !EndsWith(Entry.sName, FONT_EXTENSION))
		{
			continue;
		}
		Entry.sName[strlen(Entry.sName) - strlen(FONT_EXTENSION)] = '\0';
		if(EndsWith(Entry.sName, BOLD_ENDING) || strlen(Entry.sName) >= FONT_MAX_NAME)
		{
			continue;
		}
		//One that is not used yet is not kept.
		FONTFACE *pKept = FindFace(Entry.sName);
		FONTFACE *pFace = pKept ? pKept : ReadFace(Entry.sName);
		if(!pFace)
		{
			continue;
		}
		FONTINFO Info;
		NameOf(pFace, Info.sName);
		Info.bFixedWidth = IsFixed(&pFace->Info);
		if(!pKept)
		{
			FreeFace(pFace);
		}
		char sBold[FONT_MAX_NAME + 8];
		char sPath[APPLICATION_MAX_PATH];
		SYSFILEINFO Bold;
		snprintf(sBold, sizeof(sBold), "%s" BOLD_ENDING, Entry.sName);
		Info.bHasBold = PathOf(sBold, sPath) && FileSystem::GetFileInfo(sPath, &Bold);

		uint uAt = uCount++;
		while(uAt > 0 && strcmpi(pOut[uAt - 1].sName, Info.sName) > 0)
		{
			pOut[uAt] = pOut[uAt - 1];
			uAt--;
		}
		pOut[uAt] = Info;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FONTS_FONT_H_
#define _FONTS_FONT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Font: a TrueType font of System\Fonts at one size, with a picture of each character that is ready to be drawn.

            const Font *pFont = Font::Get("Cascadia Mono", 12);
            pPainter->DrawText(pFont, 8, 8, "Hello", COLOR_TEXT);

    The file of a font has its name without the spaces: "Cascadia Mono" is CascadiaMono.ttf, and its bold one CascadiaMono_Bold.ttf.
    Fonts are never deleted: the same name, size and style give the same one again, so an application does not have to keep them. Any
        thread can use them.
    A character is a byte, with the characters of code page 437, like in the font of the BIOS.
        Those that a font does not have come from DejaVu Sans Mono.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FONT_MAX_NAME		64		//With the zero at the end.
#define FONT_MIN_SIZE		6
#define FONT_MAX_SIZE		72
#define FONT_CHARACTERS		256

typedef struct _tag_Font_Info {
	char sName[FONT_MAX_NAME];
	bool bFixedWidth;
	bool bHasBold;
} FONTINFO;

typedef struct _tag_Font_Glyph {
	const byte *pAlpha;		//iWidth x iHeight bytes: how much of each pixel the character covers, 255 being all of it.
	short iLeft;			//Where the picture is, from the start of the character and the top of the line. It can be outside of both.
	short iTop;
	short iWidth;			//0 when there is nothing to draw, like for a space.
	short iHeight;
	short iAdvance;			//To the start of the next character.
} FONTGLYPH;

class Font {
public:
	//iSize is in points, 12 of them are 16 pixels. NULL if there is no such font, or no memory. Without a bold one, bBold gives the normal
	//	one, see IsBold().
	static const Font *Get(const char *sName, int iSize, bool bBold = false);
	//The fonts of System\Fonts, by their name. Returns how many there are, not more than uMaxCount.
	static uint List(FONTINFO *pOut, uint uMaxCount);

	const char *Name(void) const { return this->sName; }
	int Size(void) const { return this->iSize; }
	bool IsBold(void) const { return this->bBold; }
	bool IsFixedWidth(void) const { return this->bFixedWidth; }

	int Height(void) const { return this->iHeight; }					//Of a line, in pixels.
	int CharWidth(char cChar) const { return this->Glyph(cChar)->iAdvance; }	//The same for every character with a fixed width.
	int TextWidth(const char *sText, int iLength = -1) const;			//Until the end of the line, or iLength characters.
	const FONTGLYPH *Glyph(char cChar) const { return &this->Glyphs[(byte)cChar]; }

private:
	Font(void) { }
	~Font(void) { }
	bool Render(const void *pFontInfo, const void *pFallbackInfo);

	char sName[FONT_MAX_NAME];
	int iSize;
	bool bBold;
	bool bFixedWidth;
	int iHeight;
	byte *pPictures;			//Of all characters.
	FONTGLYPH Glyphs[FONT_CHARACTERS];
	Font *pNext;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

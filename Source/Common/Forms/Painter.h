////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PAINTER_H_
#define _FORMS_PAINTER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Rect: a rectangle in pixels.
    Painter: what Control::OnPaint() draws with. Positions are relative to the control, and nothing outside of the
        part that is being drawn again changes. Colors are 0x00RRGGBB, see RGB(), or a COLOR_* of "../UI/Theme.h".
        Pictures are Images, see "../Imaging/Image.h": their pixels have an alpha, and are blended with what is
        there. Scaled ones take the nearest pixel of the picture, which keeps icons sharp.
    Text has the font that the user chose in System\Preferences.yaml: measure it with TextWidth() and LineHeight(), characters can all have
        another width. DrawText() can also use another Font of System\Fonts, see "../Fonts/Font.h", or NULL for the font of the BIOS: every
        character of that one is CHAR_WIDTH x LINE_HEIGHT pixels.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "../UI/Theme.h"
#include "../Imaging/Image.h"
#include "../Fonts/Font.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Of the font of the BIOS, not of the one that text has: see Painter::LineHeight().
#define CHAR_WIDTH		GRAPHICS_FONT_WIDTH
#define LINE_HEIGHT		GRAPHICS_FONT_HEIGHT

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Rect {
public:
	Rect(void) { this->iX = this->iY = this->iWidth = this->iHeight = 0; }
	Rect(int iX, int iY, int iWidth, int iHeight)
	{
		this->iX = iX;
		this->iY = iY;
		this->iWidth = iWidth;
		this->iHeight = iHeight;
	}

	int Right(void) const { return this->iX + this->iWidth; }	//The first pixel after it.
	int Bottom(void) const { return this->iY + this->iHeight; }
	bool IsEmpty(void) const { return this->iWidth <= 0 || this->iHeight <= 0; }
	bool Contains(int iX, int iY) const;
	Rect Intersect(const Rect &rOther) const;
	Rect Union(const Rect &rOther) const;		//The smallest that holds both, an empty one does not count.
	Rect Offset(int iX, int iY) const { return Rect(this->iX + iX, this->iY + iY, this->iWidth, this->iHeight); }

	int iX;
	int iY;
	int iWidth;
	int iHeight;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Painter {
public:
	Painter(uint *pPixels, int iWidth, int iHeight);

	static bool LoadFont(void);		//The one of the BIOS.

	//The font that the user chose for all windows, NULL for the one of the BIOS. FixedFont() is for text in columns: NULL too when the
	//	characters of the font do not all have the same width.
	static const Font *TextFont(void);
	static const Font *FixedFont(void);
	static bool UpdateTextFont(void);	//For the library: reads what the user chose, true if it is another one.

	//In pixels, with that font. iScale is the one of DrawTextScaled().
	static int TextWidth(const char *sText, int iScale = 1);	//Of the first line.
	static int CharWidth(char cChar);
	static int LineHeight(int iScale = 1);
	static int RowHeight(void);			//Of a line in a list.

	//For the library: where the control is, and the part of the window that may change. Both in the window.
	void SetOrigin(int iX, int iY);
	void SetClip(const Rect &rClip);
	Rect Clip(void);	//Relative to the origin.

	void SetPixel(int iX, int iY, uint uColor);
	void FillRect(int iX, int iY, int iWidth, int iHeight, uint uColor);
	void FillRect(const Rect &rArea, uint uColor);
	void DrawRect(int iX, int iY, int iWidth, int iHeight, uint uColor);	//A line of one pixel around it.
	void DrawRect(const Rect &rArea, uint uColor);
	void DrawFocusRect(int iX, int iY, int iWidth, int iHeight, uint uColor);	//Dotted.
	void DrawLine(int iX1, int iY1, int iX2, int iY2, uint uColor);

	//Text until the end of the line or iLength characters. Returns the width.
	int DrawText(int iX, int iY, const char *sText, uint uColor, int iLength = -1);
	//The same with another font. NULL is the font of the BIOS.
	int DrawText(const Font *pFont, int iX, int iY, const char *sText, uint uColor, int iLength = -1);
	//Ends with "..." when it is wider than iMaxWidth.
	void DrawTextFit(int iX, int iY, const char *sText, uint uColor, int iMaxWidth);
	//Centered in the rectangle, or at the left or right of it: TEXTALIGN_*.
	void DrawTextAligned(const Rect &rArea, const char *sText, uint uColor, uint uAlign);

	//Text with a mnemonic, like "&File": the "&" is not drawn and the letter after it is underlined ("&&" is a "&").
	int DrawMnemonic(int iX, int iY, const char *sText, uint uColor);
	static int MnemonicWidth(const char *sText);
	static char MnemonicOf(const char *sText);	//The letter after the "&", in upper case. 0 if there is none.

	void FillCircle(int iCenterX, int iCenterY, int iRadius, uint uColor);
	void FillTriangle(int iX1, int iY1, int iX2, int iY2, int iX3, int iY3, uint uColor);
	void FillRoundRect(const Rect &rArea, int iRadius, uint uColor);
	void DrawRoundRect(const Rect &rArea, int iRadius, uint uColor);	//A line of one pixel.
	void BlendPixel(int iX, int iY, uint uColor, uint uAlpha);			//uAlpha 255 is all uColor.
	void BlendRect(const Rect &rArea, uint uColor, uint uAlpha);		//Like a shadow, or a dimmed picture.

	//Larger: iScale times the size, but not above FONT_MAX_SIZE. Returns the width.
	int DrawTextScaled(int iX, int iY, const char *sText, uint uColor, int iScale);
	//The same with the font of the BIOS: every pixel of it becomes iScale x iScale pixels.
	int DrawBiosTextScaled(int iX, int iY, const char *sText, uint uColor, int iScale);
	//ICON_*, ICON_SIZE pixels, or ICON_LARGE_SIZE for the large ones. They are icons of System\Icons (see
	//	Imaging/Icons.h), or drawn here when that directory is not there. Icons::Get() has all the others.
	void DrawIcon(int iX, int iY, uint uIcon);

	//A picture at its size, stretched to rTarget, or a part of it (like one icon of many in a row) stretched to
	//rTarget. uOpacity 255 draws it as it is, less makes all of it more transparent, like 128 for a disabled look.
	void DrawImage(int iX, int iY, const Image *pImage, uint uOpacity = 255);
	void DrawImage(const Rect &rTarget, const Image *pImage, uint uOpacity = 255);
	void DrawImage(const Rect &rTarget, const Image *pImage, const Rect &rSource, uint uOpacity = 255);
	//iWidth x iHeight pixels of 0x00RRGGBB without an alpha, stretched to rTarget. Much faster than a picture, for games that draw
	//	every frame in memory of their own.
	void DrawPixels(const Rect &rTarget, const uint *pPixels, int iWidth, int iHeight);

private:
	int DrawBiosText(int iX, int iY, const char *sText, uint uColor, int iLength);

	uint *pPixels;
	int iWidth;
	int iHeight;
	int iOriginX;
	int iOriginY;
	Rect rClip;			//In the window.
};

#define TEXTALIGN_LEFT		0
#define TEXTALIGN_CENTER	1
#define TEXTALIGN_RIGHT		2

//Small icons, for lists and trees.
#define ICON_NONE			0
#define ICON_DIRECTORY		1
#define ICON_FILE			2
#define ICON_APPLICATION	3
#define ICON_DISK			4
#define ICON_CD				5
#define ICON_SIZE			16
//Large ones, 32 pixels, for message boxes.
#define ICON_INFORMATION	16
#define ICON_WARNING		17
#define ICON_ERROR			18
#define ICON_QUESTION		19
#define ICON_LARGE_SIZE		32

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

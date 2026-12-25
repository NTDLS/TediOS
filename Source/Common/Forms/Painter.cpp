////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PAINTER_CPP_
#define _FORMS_PAINTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Painter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //Every pixel of a window is drawn here.

#include "../STDLib.H"
#include "../sprintf.H"
#include "Painter.h"
#include "Application.h"
#include "../Imaging/Icons.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte gFont[GRAPHICS_FONT_BYTES];
static bool gFontLoaded;

//The font of the user, see LoadTextFont().
#define MAX_SCALE	12		//Larger ones are as large as this one.
static bool gTextFontLoaded;
static char gTextFontName[PREFERENCES_VALUE_SIZE];
static int giTextFontSize;
static const Font *gTextFont;						//NULL for the font of the BIOS.
static const Font *gScaledFonts[MAX_SCALE + 1];		//By the scale, NULL when it was not used yet.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Rect::Contains(int iX, int iY) const
{
	return iX >= this->iX && iY >= this->iY && iX < this->Right() && iY < this->Bottom();
}

Rect Rect::Intersect(const Rect &rOther) const
{
	const int iLeft = (this->iX > rOther.iX) ? this->iX : rOther.iX;
	const int iTop = (this->iY > rOther.iY) ? this->iY : rOther.iY;
	const int iRight = (this->Right() < rOther.Right()) ? this->Right() : rOther.Right();
	const int iBottom = (this->Bottom() < rOther.Bottom()) ? this->Bottom() : rOther.Bottom();
	if(iRight <= iLeft || iBottom <= iTop)
	{
		return Rect();
	}
	return Rect(iLeft, iTop, iRight - iLeft, iBottom - iTop);
}

Rect Rect::Union(const Rect &rOther) const
{
	if(rOther.IsEmpty())
	{
		return *this;
	}
	if(this->IsEmpty())
	{
		return rOther;
	}
	const int iLeft = (this->iX < rOther.iX) ? this->iX : rOther.iX;
	const int iTop = (this->iY < rOther.iY) ? this->iY : rOther.iY;
	const int iRight = (this->Right() > rOther.Right()) ? this->Right() : rOther.Right();
	const int iBottom = (this->Bottom() > rOther.Bottom()) ? this->Bottom() : rOther.Bottom();
	return Rect(iLeft, iTop, iRight - iLeft, iBottom - iTop);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Painter::Painter(uint *pPixels, int iWidth, int iHeight)
{
	this->pPixels = pPixels;
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->iOriginX = 0;
	this->iOriginY = 0;
	this->rClip = Rect(0, 0, iWidth, iHeight);
}

bool Painter::LoadFont(void)
{
	if(!gFontLoaded)
	{
		gFontLoaded = Graphics::GetFont(gFont);
	}
	return gFontLoaded;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads which font the user chose. Another thread can draw at the same time: a font that was used stays in memory.
static void LoadTextFont(void)
{
	const Preferences *pPrefs = Application::Prefs();
	snprintf(gTextFontName, sizeof(gTextFontName), "%s", pPrefs->FontName());
	giTextFontSize = pPrefs->FontSize();
	gTextFont = Font::Get(gTextFontName, giTextFontSize);
	for(int iScale = 0; iScale <= MAX_SCALE; iScale++)
	{
		gScaledFonts[iScale] = NULL;
	}
	gTextFontLoaded = true;
}

//The text font at a larger size, NULL when that is the one of the BIOS.
static const Font *ScaledFont(int iScale)
{
	const Font *pFont = Painter::TextFont();
	if(!pFont || iScale <= 1)
	{
		return pFont;
	}
	iScale = (iScale > MAX_SCALE) ? MAX_SCALE : iScale;
	if(!gScaledFonts[iScale])
	{
		const int iSize = pFont->Size() * iScale;
		const Font *pScaled = Font::Get(pFont->Name(), (iSize > FONT_MAX_SIZE) ? FONT_MAX_SIZE : iSize);
		gScaledFonts[iScale] = pScaled ? pScaled : pFont;
	}
	return gScaledFonts[iScale];
}

//Loaded when it is first needed: the constructor of a form measures text before there is a window.
const Font *Painter::TextFont(void)
{
	if(!gTextFontLoaded)
	{
		LoadTextFont();
	}
	return gTextFont;
}

const Font *Painter::FixedFont(void)
{
	const Font *pFont = TextFont();
	return (pFont && pFont->IsFixedWidth()) ? pFont : NULL;
}

bool Painter::UpdateTextFont(void)
{
	const Preferences *pPrefs = Application::Prefs();
	const Font *pOld = TextFont();
	if(pPrefs->FontSize() == giTextFontSize && strncmp(pPrefs->FontName(), gTextFontName, sizeof(gTextFontName) - 1) == 0)
	{
		return false;
	}
	LoadTextFont();
	return gTextFont != pOld;
}

int Painter::TextWidth(const char *sText, int iScale)
{
	const Font *pFont = ScaledFont(iScale);
	if(pFont)
	{
		return pFont->TextWidth(sText);
	}
	int iLength = 0;
	while(sText && sText[iLength] && sText[iLength] != '\n')
	{
		iLength++;
	}
	return iLength * CHAR_WIDTH * iScale;
}

int Painter::CharWidth(char cChar)
{
	const Font *pFont = TextFont();
	return pFont ? pFont->CharWidth(cChar) : CHAR_WIDTH;
}

int Painter::LineHeight(int iScale)
{
	const Font *pFont = ScaledFont(iScale);
	return pFont ? pFont->Height() : LINE_HEIGHT * iScale;
}

int Painter::RowHeight(void)
{
	const int iNeeded = LineHeight() + 1;
	return (iNeeded > UI_ROW_HEIGHT) ? iNeeded : UI_ROW_HEIGHT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Painter::SetOrigin(int iX, int iY)
{
	this->iOriginX = iX;
	this->iOriginY = iY;
}

void Painter::SetClip(const Rect &rClip)
{
	this->rClip = rClip.Intersect(Rect(0, 0, this->iWidth, this->iHeight));
}

Rect Painter::Clip(void)
{
	return this->rClip.Offset(-this->iOriginX, -this->iOriginY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Painter::SetPixel(int iX, int iY, uint uColor)
{
	iX += this->iOriginX;
	iY += this->iOriginY;
	if(this->rClip.Contains(iX, iY))
	{
		this->pPixels[iY * this->iWidth + iX] = Theme::Color(uColor);
	}
}

void Painter::FillRect(int iX, int iY, int iWidth, int iHeight, uint uColor)
{
	const Rect rArea = Rect(iX + this->iOriginX, iY + this->iOriginY, iWidth, iHeight).Intersect(this->rClip);
	uColor = Theme::Color(uColor);
	for(int iLine = rArea.iY; iLine < rArea.Bottom(); iLine++)
	{
		uint *pPixel = &this->pPixels[iLine * this->iWidth + rArea.iX];
		for(int iColumn = 0; iColumn < rArea.iWidth; iColumn++)
		{
			*pPixel++ = uColor;
		}
	}
}

void Painter::FillRect(const Rect &rArea, uint uColor)
{
	this->FillRect(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight, uColor);
}

void Painter::DrawRect(int iX, int iY, int iWidth, int iHeight, uint uColor)
{
	if(iWidth <= 0 || iHeight <= 0)
	{
		return;
	}
	this->FillRect(iX, iY, iWidth, 1, uColor);
	this->FillRect(iX, iY + iHeight - 1, iWidth, 1, uColor);
	this->FillRect(iX, iY, 1, iHeight, uColor);
	this->FillRect(iX + iWidth - 1, iY, 1, iHeight, uColor);
}

void Painter::DrawRect(const Rect &rArea, uint uColor)
{
	this->DrawRect(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight, uColor);
}

void Painter::DrawFocusRect(int iX, int iY, int iWidth, int iHeight, uint uColor)
{
	for(int iColumn = 0; iColumn < iWidth; iColumn += 2)
	{
		this->SetPixel(iX + iColumn, iY, uColor);
		this->SetPixel(iX + iColumn, iY + iHeight - 1, uColor);
	}
	for(int iLine = 0; iLine < iHeight; iLine += 2)
	{
		this->SetPixel(iX, iY + iLine, uColor);
		this->SetPixel(iX + iWidth - 1, iY + iLine, uColor);
	}
}

void Painter::DrawLine(int iX1, int iY1, int iX2, int iY2, uint uColor)
{
	//Bresenham.
	const int iDeltaX = (iX2 > iX1) ? iX2 - iX1 : iX1 - iX2;
	const int iDeltaY = (iY2 > iY1) ? iY1 - iY2 : iY2 - iY1;
	const int iStepX = (iX1 < iX2) ? 1 : -1;
	const int iStepY = (iY1 < iY2) ? 1 : -1;
	int iError = iDeltaX + iDeltaY;
	for(;;)
	{
		this->SetPixel(iX1, iY1, uColor);
		if(iX1 == iX2 && iY1 == iY2)
		{
			break;
		}
		const int iDouble = iError * 2;
		if(iDouble >= iDeltaY)
		{
			iError += iDeltaY;
			iX1 += iStepX;
		}
		if(iDouble <= iDeltaX)
		{
			iError += iDeltaX;
			iY1 += iStepY;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Painter::DrawText(int iX, int iY, const char *sText, uint uColor, int iLength)
{
	return this->DrawText(TextFont(), iX, iY, sText, uColor, iLength);
}

//With the font of the BIOS.
int Painter::DrawBiosText(int iX, int iY, const char *sText, uint uColor, int iLength)
{
	uColor = Theme::Color(uColor);
	int iDrawn = 0;
	for(; sText && sText[iDrawn] && sText[iDrawn] != '\n' && iDrawn != iLength; iDrawn++)
	{
		const int iLeft = iX + iDrawn * CHAR_WIDTH + this->iOriginX;
		const int iTop = iY + this->iOriginY;
		const Rect rChar = Rect(iLeft, iTop, CHAR_WIDTH, LINE_HEIGHT).Intersect(this->rClip);
		if(rChar.IsEmpty())
		{
			continue;
		}
		const byte *pGlyph = &gFont[(byte)sText[iDrawn] * GRAPHICS_FONT_HEIGHT];
		for(int iLine = rChar.iY; iLine < rChar.Bottom(); iLine++)
		{
			const byte uBits = pGlyph[iLine - iTop];
			uint *pRow = &this->pPixels[iLine * this->iWidth];
			for(int iColumn = rChar.iX; iColumn < rChar.Right(); iColumn++)
			{
				if(uBits & (0x80 >> (iColumn - iLeft)))
				{
					pRow[iColumn] = uColor;
				}
			}
		}
	}
	return iDrawn * CHAR_WIDTH;
}

void Painter::DrawTextFit(int iX, int iY, const char *sText, uint uColor, int iMaxWidth)
{
	if(TextWidth(sText) <= iMaxWidth)
	{
		this->DrawText(iX, iY, sText, uColor);
		return;
	}
	int iFits = 0;
	int iLeft = iMaxWidth - TextWidth("...");
	while((iLeft -= CharWidth(sText[iFits])) >= 0) //The end of the text is never reached: all of it does not fit.
	{
		iFits++;
	}
	if(iFits > 0)
	{
		const int iWidth = this->DrawText(iX, iY, sText, uColor, iFits);
		this->DrawText(iX + iWidth, iY, "...", uColor);
	}
}

void Painter::DrawTextAligned(const Rect &rArea, const char *sText, uint uColor, uint uAlign)
{
	const int iWidth = TextWidth(sText);
	int iX = rArea.iX;
	if(uAlign == TEXTALIGN_CENTER && iWidth < rArea.iWidth)
	{
		iX += (rArea.iWidth - iWidth) / 2;
	}
	else if(uAlign == TEXTALIGN_RIGHT && iWidth < rArea.iWidth)
	{
		iX += rArea.iWidth - iWidth;
	}
	this->DrawTextFit(iX, rArea.iY + (rArea.iHeight - LineHeight()) / 2, sText, uColor, rArea.iWidth);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int Painter::DrawMnemonic(int iX, int iY, const char *sText, uint uColor)
{
	int iLeft = iX;
	for(const char *pChar = sText; pChar && *pChar && *pChar != '\n'; pChar++)
	{
		bool bUnderline = false;
		if(*pChar == '&' && pChar[1])
		{
			pChar++;
			bUnderline = (*pChar != '&');
		}
		const int iWidth = this->DrawText(iLeft, iY, pChar, uColor, 1);
		if(bUnderline)
		{
			this->FillRect(iLeft, iY + LineHeight() - 2, iWidth, 1, uColor);
		}
		iLeft += iWidth;
	}
	return iLeft - iX;
}

int Painter::MnemonicWidth(const char *sText)
{
	int iWidth = 0;
	for(const char *pChar = sText; pChar && *pChar && *pChar != '\n'; pChar++)
	{
		if(*pChar == '&' && pChar[1])
		{
			pChar++;
		}
		iWidth += CharWidth(*pChar);
	}
	return iWidth;
}

char Painter::MnemonicOf(const char *sText)
{
	for(const char *pChar = sText; pChar && *pChar; pChar++)
	{
		if(*pChar == '&')
		{
			if(pChar[1] == '&')
			{
				pChar++;
				continue;
			}
			const char cLetter = pChar[1];
			return (cLetter >= 'a' && cLetter <= 'z') ? (char)(cLetter - 'a' + 'A') : cLetter;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Painter::FillCircle(int iCenterX, int iCenterY, int iRadius, uint uColor)
{
	for(int iY = -iRadius; iY <= iRadius; iY++)
	{
		int iX = 0;
		while((iX + 1) * (iX + 1) + iY * iY <= iRadius * iRadius)
		{
			iX++;
		}
		this->FillRect(iCenterX - iX, iCenterY + iY, 2 * iX + 1, 1, uColor);
	}
}

//The name in System\Icons of an ICON_*, NULL for none.
static const char *IconName(uint uIcon)
{
	switch(uIcon)
	{
		case ICON_DIRECTORY: return "Folder";
		case ICON_FILE: return "Document";
		case ICON_APPLICATION: return "Window";
		case ICON_DISK: return "HardDisk";
		case ICON_CD: return "CDROM";
		case ICON_INFORMATION: return "Information";
		case ICON_WARNING: return "Warning";
		case ICON_ERROR: return "Abort";
		case ICON_QUESTION: return "QuestionMark";
		default: return NULL;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Painter::DrawIcon(int iX, int iY, uint uIcon)
{
	const char *sName = IconName(uIcon);
	if(sName)
	{
		const Image *pImage = Icons::Get(sName, uIcon >= ICON_INFORMATION ? ICON_LARGE_SIZE : ICON_SIZE);
		if(pImage)
		{
			this->DrawImage(iX, iY, pImage);
			return;
		}
	}

	switch(uIcon)
	{
		case ICON_DIRECTORY:
			this->FillRect(iX + 1, iY + 2, 6, 2, RGB(222, 178, 60));
			this->FillRect(iX + 1, iY + 4, 14, 10, RGB(248, 208, 96));
			this->DrawRect(iX + 1, iY + 4, 14, 10, RGB(200, 150, 40));
			break;
		case ICON_FILE:
		case ICON_APPLICATION:
			this->FillRect(iX + 3, iY + 1, 10, 14, RGB(255, 255, 255));
			this->DrawRect(iX + 3, iY + 1, 10, 14, RGB(110, 110, 110));
			if(uIcon == ICON_APPLICATION)
			{
				this->FillRect(iX + 4, iY + 2, 8, 3, COLOR_TITLE);
				this->FillRect(iX + 5, iY + 7, 6, 1, RGB(110, 110, 110));
				this->FillRect(iX + 5, iY + 10, 6, 1, RGB(110, 110, 110));
			}
			else{
				for(int iLine = 4; iLine < 14; iLine += 3)
				{
					this->FillRect(iX + 5, iY + iLine, 6, 1, RGB(170, 170, 170));
				}
			}
			break;
		case ICON_DISK:
			this->FillRect(iX + 1, iY + 4, 14, 8, RGB(200, 200, 200));
			this->DrawRect(iX + 1, iY + 4, 14, 8, RGB(100, 100, 100));
			this->FillRect(iX + 11, iY + 9, 2, 1, RGB(0, 190, 0));
			break;
		case ICON_CD:
			this->FillCircle(iX + 8, iY + 8, 7, RGB(190, 190, 200));
			this->FillCircle(iX + 8, iY + 8, 2, RGB(255, 255, 255));
			break;
		case ICON_INFORMATION:
		case ICON_QUESTION:
		case ICON_ERROR:
		{
			const uint uColor = (uIcon == ICON_ERROR) ? RGB(200, 30, 30) : COLOR_TITLE;
			this->FillCircle(iX + 16, iY + 16, 15, uColor);
			const char *sMark = (uIcon == ICON_INFORMATION) ? "i" : (uIcon == ICON_QUESTION) ? "?" : "X";
			this->DrawText(NULL, iX + 12, iY + 8, sMark, RGB(255, 255, 255));
			this->DrawText(iX + 13, iY + 8, sMark, RGB(255, 255, 255)); //Bold.
			break;
		}
		case ICON_WARNING:
			for(int iLine = 0; iLine < 28; iLine++)
			{
				this->FillRect(iX + 16 - iLine / 2, iY + 2 + iLine, iLine + 1, 1, RGB(240, 190, 0));
			}
			this->DrawText(iX + 12, iY + 12, "!", RGB(0, 0, 0));
			this->DrawText(iX + 13, iY + 12, "!", RGB(0, 0, 0));
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//uValue / 255, rounded, for 0 to 65535.
static uint Divide255(uint uValue)
{
	uValue += 128;
	return (uValue + (uValue >> 8)) >> 8;
}

//uOver on uUnder, uAlpha of 255 being all uOver. The alpha of the result is 0, like all colors of a window.
static uint Blend(uint uUnder, uint uOver, uint uAlpha)
{
	const uint uKeep = 255 - uAlpha;
	const uint uRed = Divide255(((uOver >> 16) & 0xFF) * uAlpha + ((uUnder >> 16) & 0xFF) * uKeep);
	const uint uGreen = Divide255(((uOver >> 8) & 0xFF) * uAlpha + ((uUnder >> 8) & 0xFF) * uKeep);
	const uint uBlue = Divide255((uOver & 0xFF) * uAlpha + (uUnder & 0xFF) * uKeep);
	return RGB(uRed, uGreen, uBlue);
}

int Painter::DrawText(const Font *pFont, int iX, int iY, const char *sText, uint uColor, int iLength)
{
	if(!pFont)
	{
		return this->DrawBiosText(iX, iY, sText, uColor, iLength);
	}
	uColor = Theme::Color(uColor);
	int iLeft = iX + this->iOriginX;
	const int iTop = iY + this->iOriginY;
	for(int iChar = 0; sText && sText[iChar] && sText[iChar] != '\n' && iChar != iLength; iChar++)
	{
		const FONTGLYPH *pGlyph = pFont->Glyph(sText[iChar]);
		const Rect rGlyph(iLeft + pGlyph->iLeft, iTop + pGlyph->iTop, pGlyph->iWidth, pGlyph->iHeight);
		const Rect rArea = rGlyph.Intersect(this->rClip);
		for(int iLine = rArea.iY; iLine < rArea.Bottom(); iLine++)
		{
			const byte *pAlpha = pGlyph->pAlpha + (iLine - rGlyph.iY) * rGlyph.iWidth + rArea.iX - rGlyph.iX;
			uint *pPixel = &this->pPixels[iLine * this->iWidth + rArea.iX];
			for(int iColumn = 0; iColumn < rArea.iWidth; iColumn++, pPixel++)
			{
				const uint uAlpha = pAlpha[iColumn];
				if(uAlpha == 255)
				{
					*pPixel = uColor;
				}
				else if(uAlpha != 0)
				{
					*pPixel = Blend(*pPixel, uColor, uAlpha);
				}
			}
		}
		iLeft += pGlyph->iAdvance;
	}
	return iLeft - iX - this->iOriginX;
}

void Painter::DrawImage(int iX, int iY, const Image *pImage, uint uOpacity)
{
	if(pImage)
	{
		const Rect rAll(0, 0, pImage->Width(), pImage->Height());
		this->DrawImage(rAll.Offset(iX, iY), pImage, rAll, uOpacity);
	}
}

void Painter::DrawImage(const Rect &rTarget, const Image *pImage, uint uOpacity)
{
	if(pImage)
	{
		this->DrawImage(rTarget, pImage, Rect(0, 0, pImage->Width(), pImage->Height()), uOpacity);
	}
}

void Painter::DrawImage(const Rect &rTarget, const Image *pImage, const Rect &rSource, uint uOpacity)
{
	if(!pImage || pImage->IsEmpty() || rTarget.IsEmpty() || uOpacity == 0)
	{
		return;
	}
	const Rect rFrom = rSource.Intersect(Rect(0, 0, pImage->Width(), pImage->Height()));
	const Rect rTo = rTarget.Offset(this->iOriginX, this->iOriginY);
	const Rect rArea = rTo.Intersect(this->rClip);
	if(rFrom.IsEmpty() || rArea.IsEmpty())
	{
		return;
	}
	if(uOpacity > 255)
	{
		uOpacity = 255;
	}

	//Which pixel of the picture each pixel gets, in 16.16 fixed point, from the middle of the pixel. The step is
	//rounded down, so the last pixel never goes past the picture. The part that the clip cuts off is skipped.
	const uint uStepX = ((uint)rFrom.iWidth << 16) / (uint)rTo.iWidth;
	const uint uStepY = ((uint)rFrom.iHeight << 16) / (uint)rTo.iHeight;
	const uint uFirstX = uStepX / 2 + (uint)((ui64)(uint)(rArea.iX - rTo.iX) * uStepX);
	uint uSourceY = uStepY / 2 + (uint)((ui64)(uint)(rArea.iY - rTo.iY) * uStepY);

	for(int iLine = rArea.iY; iLine < rArea.Bottom(); iLine++, uSourceY += uStepY)
	{
		const uint *pRow = pImage->Pixels() + ((rFrom.iY + (uSourceY >> 16)) * pImage->Width()) + rFrom.iX;
		uint *pOut = &this->pPixels[iLine * this->iWidth + rArea.iX];
		uint uSourceX = uFirstX;
		for(int iColumn = 0; iColumn < rArea.iWidth; iColumn++, uSourceX += uStepX, pOut++)
		{
			const uint uColor = pRow[uSourceX >> 16];
			uint uAlpha = uColor >> 24;
			if(uOpacity != 255)
			{
				uAlpha = Divide255(uAlpha * uOpacity);
			}
			if(uAlpha == 255)
			{
				*pOut = uColor & 0x00FFFFFF;
			}
			else if(uAlpha != 0)
			{
				*pOut = Blend(*pOut, uColor, uAlpha);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Painter::DrawPixels(const Rect &rTarget, const uint *pPixels, int iWidth, int iHeight)
{
	if(!pPixels || iWidth <= 0 || iHeight <= 0 || rTarget.IsEmpty())
	{
		return;
	}
	const Rect rTo = rTarget.Offset(this->iOriginX, this->iOriginY);
	const Rect rArea = rTo.Intersect(this->rClip);
	const uint uStepX = ((uint)iWidth << 16) / (uint)rTo.iWidth;
	const uint uStepY = ((uint)iHeight << 16) / (uint)rTo.iHeight;
	const uint uFirstX = uStepX / 2 + (uint)(rArea.iX - rTo.iX) * uStepX;
	uint uSourceY = uStepY / 2 + (uint)(rArea.iY - rTo.iY) * uStepY;
	int iLastRow = -1;

	for(int iLine = rArea.iY; iLine < rArea.Bottom(); iLine++, uSourceY += uStepY)
	{
		uint *pOut = &this->pPixels[iLine * this->iWidth + rArea.iX];
		const int iRow = (int)(uSourceY >> 16);
		if(iRow == iLastRow)
		{
			memcpy(pOut, pOut - this->iWidth, rArea.iWidth * sizeof(uint)); //The same as the line above.
			continue;
		}
		iLastRow = iRow;
		const uint *pRow = pPixels + iRow * iWidth;
		if(uStepX == 0x10000)
		{
			memcpy(pOut, pRow + (uFirstX >> 16), rArea.iWidth * sizeof(uint));
			continue;
		}
		uint uSourceX = uFirstX;
		for(int iColumn = 0; iColumn < rArea.iWidth; iColumn++, uSourceX += uStepX)
		{
			pOut[iColumn] = pRow[uSourceX >> 16];
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Painter::FillTriangle(int iX1, int iY1, int iX2, int iY2, int iX3, int iY3, uint uColor)
{
	//From the top down: 1, 2, 3.
	#define SWAP_POINTS(XA, YA, XB, YB) { int iSwap = XA; XA = XB; XB = iSwap; iSwap = YA; YA = YB; YB = iSwap; }
	if(iY2 < iY1) SWAP_POINTS(iX1, iY1, iX2, iY2)
	if(iY3 < iY1) SWAP_POINTS(iX1, iY1, iX3, iY3)
	if(iY3 < iY2) SWAP_POINTS(iX2, iY2, iX3, iY3)
	#undef SWAP_POINTS

	const Rect rVisible = this->Clip();
	const int iFirst = (iY1 > rVisible.iY) ? iY1 : rVisible.iY;
	const int iLast = (iY3 < rVisible.Bottom() - 1) ? iY3 : rVisible.Bottom() - 1;
	for(int iY = iFirst; iY <= iLast; iY++)
	{
		const int iLong = (iY3 == iY1) ? iX3 : iX1 + (iX3 - iX1) * (iY - iY1) / (iY3 - iY1);
		int iShort;
		if(iY < iY2)
		{
			iShort = iX1 + (iX2 - iX1) * (iY - iY1) / (iY2 - iY1);
		}
		else{
			iShort = (iY3 == iY2) ? iX2 : iX2 + (iX3 - iX2) * (iY - iY2) / (iY3 - iY2);
		}
		const int iLeft = (iLong < iShort) ? iLong : iShort;
		this->FillRect(iLeft, iY, ((iLong < iShort) ? iShort : iLong) - iLeft + 1, 1, uColor);
	}
}

//How far a round corner is cut off on this line of it, from 0 at its top.
static int CornerInset(int iRadius, int iLine)
{
	const int iY = iRadius - iLine;
	int iX = 0;
	while(iX < iRadius && (iX + 1) * (iX + 1) + iY * iY <= iRadius * iRadius + iRadius)
	{
		iX++;
	}
	return iRadius - iX;
}

void Painter::FillRoundRect(const Rect &rArea, int iRadius, uint uColor)
{
	for(int iLine = 0; iLine < rArea.iHeight; iLine++)
	{
		const int iEdge = (iLine < rArea.iHeight - 1 - iLine) ? iLine : rArea.iHeight - 1 - iLine;
		const int iInset = (iEdge < iRadius) ? CornerInset(iRadius, iEdge) : 0;
		this->FillRect(rArea.iX + iInset, rArea.iY + iLine, rArea.iWidth - 2 * iInset, 1, uColor);
	}
}

void Painter::DrawRoundRect(const Rect &rArea, int iRadius, uint uColor)
{
	int iAbove = rArea.iWidth / 2; //Where the line above starts: what sticks out over it is drawn.
	for(int iLine = 0; iLine < rArea.iHeight; iLine++)
	{
		const int iEdge = (iLine < rArea.iHeight - 1 - iLine) ? iLine : rArea.iHeight - 1 - iLine;
		const int iInset = (iEdge < iRadius) ? CornerInset(iRadius, iEdge) : 0;
		const int iNext = (iEdge > 0 && iEdge <= iRadius) ? CornerInset(iRadius, iEdge - 1) : (iEdge == 0) ? iAbove : iInset;
		const int iWide = (iNext - iInset > 1) ? iNext - iInset : 1;
		this->FillRect(rArea.iX + iInset, rArea.iY + iLine, iWide, 1, uColor);
		this->FillRect(rArea.Right() - iInset - iWide, rArea.iY + iLine, iWide, 1, uColor);
	}
	const int iInset = CornerInset(iRadius, 0);
	this->FillRect(rArea.iX + iInset, rArea.iY, rArea.iWidth - 2 * iInset, 1, uColor);
	this->FillRect(rArea.iX + iInset, rArea.Bottom() - 1, rArea.iWidth - 2 * iInset, 1, uColor);
}

void Painter::BlendPixel(int iX, int iY, uint uColor, uint uAlpha)
{
	iX += this->iOriginX;
	iY += this->iOriginY;
	if(this->rClip.Contains(iX, iY))
	{
		uint *pPixel = &this->pPixels[iY * this->iWidth + iX];
		*pPixel = Blend(*pPixel, Theme::Color(uColor), uAlpha);
	}
}

//Most pixels have the same color as the one before, so the last result is kept.
void Painter::BlendRect(const Rect &rArea, uint uColor, uint uAlpha)
{
	uColor = Theme::Color(uColor);
	uint uUnder = 0;
	uint uResult = Blend(uUnder, uColor, uAlpha);
	const Rect rVisible = rArea.Offset(this->iOriginX, this->iOriginY).Intersect(this->rClip);
	for(int iLine = rVisible.iY; iLine < rVisible.Bottom(); iLine++)
	{
		uint *pPixel = &this->pPixels[iLine * this->iWidth + rVisible.iX];
		for(int iColumn = 0; iColumn < rVisible.iWidth; iColumn++, pPixel++)
		{
			if(*pPixel != uUnder)
			{
				uUnder = *pPixel;
				uResult = Blend(uUnder, uColor, uAlpha);
			}
			*pPixel = uResult;
		}
	}
}

int Painter::DrawTextScaled(int iX, int iY, const char *sText, uint uColor, int iScale)
{
	const Font *pFont = ScaledFont(iScale);
	return pFont ? this->DrawText(pFont, iX, iY, sText, uColor) : this->DrawBiosTextScaled(iX, iY, sText, uColor, iScale);
}

int Painter::DrawBiosTextScaled(int iX, int iY, const char *sText, uint uColor, int iScale)
{
	int iDrawn = 0;
	for(; sText && sText[iDrawn] && sText[iDrawn] != '\n'; iDrawn++)
	{
		const byte *pGlyph = &gFont[(byte)sText[iDrawn] * GRAPHICS_FONT_HEIGHT];
		for(int iLine = 0; iLine < LINE_HEIGHT; iLine++)
		{
			for(int iColumn = 0; iColumn < CHAR_WIDTH; iColumn++)
			{
				if(pGlyph[iLine] & (0x80 >> iColumn))
				{
					this->FillRect(iX + (iDrawn * CHAR_WIDTH + iColumn) * iScale, iY + iLine * iScale, iScale, iScale, uColor);
				}
			}
		}
	}
	return iDrawn * CHAR_WIDTH * iScale;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

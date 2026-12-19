////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PAINTER_CPP_
#define _FORMS_PAINTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Painter.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Painter.h"
#include "../Imaging/Icons.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte gFont[GRAPHICS_FONT_BYTES];
static bool gFontLoaded;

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

int Painter::TextWidth(const char *sText)
{
	int iLength = 0;
	while(sText && sText[iLength] && sText[iLength] != '\n')
	{
		iLength++;
	}
	return iLength * CHAR_WIDTH;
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
		this->pPixels[iY * this->iWidth + iX] = uColor;
	}
}

void Painter::FillRect(int iX, int iY, int iWidth, int iHeight, uint uColor)
{
	const Rect rArea = Rect(iX + this->iOriginX, iY + this->iOriginY, iWidth, iHeight).Intersect(this->rClip);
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
	const int iFits = iMaxWidth / CHAR_WIDTH;
	if(TextWidth(sText) <= iMaxWidth)
	{
		this->DrawText(iX, iY, sText, uColor);
	}
	else if(iFits > 3)
	{
		const int iWidth = this->DrawText(iX, iY, sText, uColor, iFits - 3);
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
	this->DrawTextFit(iX, rArea.iY + (rArea.iHeight - LINE_HEIGHT) / 2, sText, uColor, rArea.iWidth);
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
		this->DrawText(iLeft, iY, pChar, uColor, 1);
		if(bUnderline)
		{
			this->FillRect(iLeft, iY + LINE_HEIGHT - 2, CHAR_WIDTH, 1, uColor);
		}
		iLeft += CHAR_WIDTH;
	}
	return iLeft - iX;
}

int Painter::MnemonicWidth(const char *sText)
{
	int iChars = 0;
	for(const char *pChar = sText; pChar && *pChar && *pChar != '\n'; pChar++)
	{
		if(*pChar == '&' && pChar[1])
		{
			pChar++;
		}
		iChars++;
	}
	return iChars * CHAR_WIDTH;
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
		case ICON_FOLDER: return "Folder";
		case ICON_FILE: return "Document";
		case ICON_PROGRAM: return "Window";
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
		case ICON_FOLDER:
			this->FillRect(iX + 1, iY + 2, 6, 2, RGB(222, 178, 60));
			this->FillRect(iX + 1, iY + 4, 14, 10, RGB(248, 208, 96));
			this->DrawRect(iX + 1, iY + 4, 14, 10, RGB(200, 150, 40));
			break;
		case ICON_FILE:
		case ICON_PROGRAM:
			this->FillRect(iX + 3, iY + 1, 10, 14, COLOR_WINDOW);
			this->DrawRect(iX + 3, iY + 1, 10, 14, RGB(110, 110, 110));
			if(uIcon == ICON_PROGRAM)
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
			this->FillCircle(iX + 8, iY + 8, 2, COLOR_WINDOW);
			break;
		case ICON_INFORMATION:
		case ICON_QUESTION:
		case ICON_ERROR:
		{
			const uint uColor = (uIcon == ICON_ERROR) ? RGB(200, 30, 30) : COLOR_TITLE;
			this->FillCircle(iX + 16, iY + 16, 15, uColor);
			const char *sMark = (uIcon == ICON_INFORMATION) ? "i" : (uIcon == ICON_QUESTION) ? "?" : "X";
			this->DrawText(iX + 12, iY + 8, sMark, COLOR_WINDOW);
			this->DrawText(iX + 13, iY + 8, sMark, COLOR_WINDOW); //Bold.
			break;
		}
		case ICON_WARNING:
			for(int iLine = 0; iLine < 28; iLine++)
			{
				this->FillRect(iX + 16 - iLine / 2, iY + 2 + iLine, iLine + 1, 1, RGB(240, 190, 0));
			}
			this->DrawText(iX + 12, iY + 12, "!", COLOR_TEXT);
			this->DrawText(iX + 13, iY + 12, "!", COLOR_TEXT);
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
#endif

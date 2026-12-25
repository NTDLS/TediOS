////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CANVAS_CPP_
#define _CANVAS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Draws pixels, lines, shapes and text in memory, and displays the result on the screen.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"

#include "Canvas.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Canvas::PickMode(int *pWidth, int *pHeight)
{
	static const ushort uSizes[][2] = { {1024, 768}, {800, 600}, {640, 480} };

	for(uint uSize = 0; uSize < sizeof(uSizes) / sizeof(uSizes[0]); uSize++)
	{
		GRAPHICSMODE Mode;
		for(uint uIndex = 0; Graphics::GetMode(uIndex, &Mode); uIndex++)
		{
			if(Mode.uWidth == uSizes[uSize][0] && Mode.uHeight == uSizes[uSize][1])
			{
				*pWidth = uSizes[uSize][0];
				*pHeight = uSizes[uSize][1];
				return true;
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Canvas::Initialize(int iWidth, int iHeight)
{
	const Preferences Prefs;
	Theme::Refresh(&Prefs);
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->pPixels = (uint *)calloc(iWidth * iHeight, sizeof(uint));
	return this->pPixels && Graphics::GetFont(this->uFont);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::Destroy(void)
{
	free(this->pPixels);
	this->pPixels = NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Canvas::Clip(int *iX, int *iY, int *iRectWidth, int *iRectHeight)
{
	if(*iX < 0)
	{
		*iRectWidth += *iX;
		*iX = 0;
	}
	if(*iY < 0)
	{
		*iRectHeight += *iY;
		*iY = 0;
	}
	if(*iRectWidth > this->iWidth - *iX)
	{
		*iRectWidth = this->iWidth - *iX;
	}
	if(*iRectHeight > this->iHeight - *iY)
	{
		*iRectHeight = this->iHeight - *iY;
	}
	return *iRectWidth > 0 && *iRectHeight > 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::SetPixel(int iX, int iY, uint uColor)
{
	if(iX >= 0 && iY >= 0 && iX < this->iWidth && iY < this->iHeight)
	{
		this->pPixels[iY * this->iWidth + iX] = Theme::Color(uColor);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::FillRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor)
{
	if(!this->Clip(&iX, &iY, &iRectWidth, &iRectHeight))
	{
		return;
	}

	uColor = Theme::Color(uColor);
	for(int iLine = iY; iLine < iY + iRectHeight; iLine++)
	{
		uint *pPixel = &this->pPixels[iLine * this->iWidth + iX];
		for(int iCount = iRectWidth; iCount > 0; iCount--)
		{
			*pPixel++ = uColor;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::DrawRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor)
{
	this->FillRect(iX, iY, iRectWidth, 1, uColor);
	this->FillRect(iX, iY + iRectHeight - 1, iRectWidth, 1, uColor);
	this->FillRect(iX, iY, 1, iRectHeight, uColor);
	this->FillRect(iX + iRectWidth - 1, iY, 1, iRectHeight, uColor);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Bresenham's algorithm, it only needs whole numbers.
void Canvas::DrawLine(int iX1, int iY1, int iX2, int iY2, uint uColor)
{
	const int iDistanceX = (iX2 > iX1) ? iX2 - iX1 : iX1 - iX2;
	const int iDistanceY = (iY2 > iY1) ? iY2 - iY1 : iY1 - iY2;
	const int iStepX = (iX2 > iX1) ? 1 : -1;
	const int iStepY = (iY2 > iY1) ? 1 : -1;
	int iError = iDistanceX - iDistanceY;

	while(true)
	{
		this->SetPixel(iX1, iY1, uColor);
		if(iX1 == iX2 && iY1 == iY2)
		{
			break;
		}

		const int iDoubleError = iError * 2;
		if(iDoubleError > -iDistanceY)
		{
			iError -= iDistanceY;
			iX1 += iStepX;
		}
		if(iDoubleError < iDistanceX)
		{
			iError += iDistanceX;
			iY1 += iStepY;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Calculates one eighth of the circle, the other parts are mirror images.
void Canvas::DrawCircle(int iCenterX, int iCenterY, int iRadius, uint uColor)
{
	int iX = iRadius;
	int iY = 0;
	int iError = 1 - iRadius;

	while(iX >= iY)
	{
		this->SetPixel(iCenterX + iX, iCenterY + iY, uColor);
		this->SetPixel(iCenterX - iX, iCenterY + iY, uColor);
		this->SetPixel(iCenterX + iX, iCenterY - iY, uColor);
		this->SetPixel(iCenterX - iX, iCenterY - iY, uColor);
		this->SetPixel(iCenterX + iY, iCenterY + iX, uColor);
		this->SetPixel(iCenterX - iY, iCenterY + iX, uColor);
		this->SetPixel(iCenterX + iY, iCenterY - iX, uColor);
		this->SetPixel(iCenterX - iY, iCenterY - iX, uColor);

		iY++;
		if(iError < 0)
		{
			iError += 2 * iY + 1;
		}
		else{
			iX--;
			iError += 2 * (iY - iX) + 1;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::DrawChar(int iX, int iY, unsigned char cCharacter, uint uColor, int iScale)
{
	const byte *pLines = &this->uFont[cCharacter * GRAPHICS_FONT_HEIGHT];

	for(int iLine = 0; iLine < GRAPHICS_FONT_HEIGHT; iLine++)
	{
		for(int iColumn = 0; iColumn < GRAPHICS_FONT_WIDTH; iColumn++)
		{
			if(pLines[iLine] & (0x80 >> iColumn))
			{
				this->FillRect(iX + iColumn * iScale, iY + iLine * iScale, iScale, iScale, uColor);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::DrawText(int iX, int iY, const char *sText, uint uColor, int iScale)
{
	for(; *sText; sText++)
	{
		this->DrawChar(iX, iY, (unsigned char)*sText, uColor, iScale);
		iX += GRAPHICS_FONT_WIDTH * iScale;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::DrawCell(int iX, int iY, unsigned char cCharacter, uint uColor, uint uBackground)
{
	if(iX < 0 || iY < 0 || iX + GRAPHICS_FONT_WIDTH > this->iWidth || iY + GRAPHICS_FONT_HEIGHT > this->iHeight)
	{
		this->FillRect(iX, iY, GRAPHICS_FONT_WIDTH, GRAPHICS_FONT_HEIGHT, uBackground);
		this->DrawChar(iX, iY, cCharacter, uColor, 1);
		return;
	}

	uColor = Theme::Color(uColor);
	uBackground = Theme::Color(uBackground);
	const byte *pLines = &this->uFont[cCharacter * GRAPHICS_FONT_HEIGHT];
	for(int iLine = 0; iLine < GRAPHICS_FONT_HEIGHT; iLine++)
	{
		uint *pPixel = &this->pPixels[(iY + iLine) * this->iWidth + iX];
		const byte uBits = pLines[iLine];
		for(int iColumn = 0; iColumn < GRAPHICS_FONT_WIDTH; iColumn++)
		{
			pPixel[iColumn] = (uBits & (0x80 >> iColumn)) ? uColor : uBackground;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::DrawTextFit(int iX, int iY, const char *sText, uint uColor, int iMaxWidth)
{
	const int iMaxChars = iMaxWidth / GRAPHICS_FONT_WIDTH;
	const int iLength = strlen(sText);

	for(int iChar = 0; iChar < iLength && iChar < iMaxChars; iChar++)
	{
		const bool bCut = iLength > iMaxChars && iChar >= iMaxChars - 3;
		this->DrawChar(iX + iChar * GRAPHICS_FONT_WIDTH, iY, bCut ? '.' : (unsigned char)sText[iChar], uColor, 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::SaveRect(int iX, int iY, int iRectWidth, int iRectHeight, uint *pBuffer)
{
	for(int iLine = 0; iLine < iRectHeight; iLine++)
	{
		for(int iColumn = 0; iColumn < iRectWidth; iColumn++)
		{
			const int iPixelX = iX + iColumn;
			const int iPixelY = iY + iLine;
			const bool bInside = iPixelX >= 0 && iPixelY >= 0 && iPixelX < this->iWidth && iPixelY < this->iHeight;
			*pBuffer++ = bInside ? this->pPixels[iPixelY * this->iWidth + iPixelX] : 0;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Canvas::RestoreRect(int iX, int iY, int iRectWidth, int iRectHeight, const uint *pBuffer)
{
	for(int iLine = 0; iLine < iRectHeight; iLine++)
	{
		for(int iColumn = 0; iColumn < iRectWidth; iColumn++, pBuffer++)
		{
			this->SetPixel(iX + iColumn, iY + iLine, *pBuffer);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Canvas::Show(void)
{
	return Graphics::Draw(this->pPixels, 0, 0, this->iWidth, this->iHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Canvas::Show(int iX, int iY, int iRectWidth, int iRectHeight)
{
	if(!this->Clip(&iX, &iY, &iRectWidth, &iRectHeight))
	{
		return true; //There is nothing to display.
	}
	return Graphics::Draw(this->pPixels, iX, iY, iRectWidth, iRectHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_SURFACE_CPP_
#define _RDPSERV_SURFACE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Surface.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "Surface.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Surface::Surface(void)
{
	this->pPixels = NULL;
	this->iWidth = 0;
	this->iHeight = 0;
	this->pChanged = NULL;
	this->uTiles = 0;
	this->uAcross = 0;
	this->uNext = 0;
}

Surface::~Surface(void)
{
	free(this->pPixels);
	free(this->pChanged);
}

bool Surface::Create(uint uWidth, uint uHeight)
{
	free(this->pPixels);
	free(this->pChanged);
	this->uAcross = (uWidth + TILE_WIDTH - 1) / TILE_WIDTH;
	this->uTiles = this->uAcross * ((uHeight + TILE_HEIGHT - 1) / TILE_HEIGHT);
	this->uNext = 0;
	this->pPixels = (uint *)calloc(uWidth * uHeight, sizeof(uint));
	this->pChanged = (byte *)calloc(this->uTiles, 1);
	const bool bCreated = this->pPixels && this->pChanged;
	this->iWidth = bCreated ? uWidth : 0;
	this->iHeight = bCreated ? uHeight : 0;
	this->uTiles = bCreated ? this->uTiles : 0;
	return bCreated;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Leaves out what is outside of the picture. False if nothing is left.
bool Surface::Clip(int *pX, int *pY, int *pWidth, int *pHeight) const
{
	const int iRight = (*pX + *pWidth < this->iWidth) ? *pX + *pWidth : this->iWidth;
	const int iBottom = (*pY + *pHeight < this->iHeight) ? *pY + *pHeight : this->iHeight;
	*pX = (*pX > 0) ? *pX : 0;
	*pY = (*pY > 0) ? *pY : 0;
	*pWidth = iRight - *pX;
	*pHeight = iBottom - *pY;
	return *pWidth > 0 && *pHeight > 0;
}

void Surface::Changed(int iX, int iY, int iRectWidth, int iRectHeight)
{
	if(!this->Clip(&iX, &iY, &iRectWidth, &iRectHeight))
	{
		return;
	}
	for(int iRow = iY / TILE_HEIGHT; iRow <= (iY + iRectHeight - 1) / TILE_HEIGHT; iRow++)
	{
		for(int iColumn = iX / TILE_WIDTH; iColumn <= (iX + iRectWidth - 1) / TILE_WIDTH; iColumn++)
		{
			this->pChanged[iRow * this->uAcross + iColumn] = true;
		}
	}
}

void Surface::TilesChanged(const uint *pTiles)
{
	for(uint uTile = 0; uTile < this->uTiles; uTile++)
	{
		this->pChanged[uTile] |= (pTiles[uTile / 32] >> (uTile % 32)) & 1;
	}
}

bool Surface::NextTile(int *pX, int *pY)
{
	for(uint uTile = 0; uTile < this->uTiles; uTile++)
	{
		const uint uAt = (this->uNext + uTile) % this->uTiles;
		if(this->pChanged[uAt])
		{
			this->pChanged[uAt] = false;
			this->uNext = uAt + 1;
			*pX = (uAt % this->uAcross) * TILE_WIDTH;
			*pY = (uAt / this->uAcross) * TILE_HEIGHT;
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Surface::FillRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor)
{
	if(!this->Clip(&iX, &iY, &iRectWidth, &iRectHeight))
	{
		return;
	}
	uColor = Theme::Color(uColor);
	for(int iRow = 0; iRow < iRectHeight; iRow++)
	{
		uint *pRow = this->pPixels + (iY + iRow) * this->iWidth + iX;
		for(int iColumn = 0; iColumn < iRectWidth; iColumn++)
		{
			pRow[iColumn] = uColor;
		}
	}
	this->Changed(iX, iY, iRectWidth, iRectHeight);
}

void Surface::DrawRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor)
{
	this->FillRect(iX, iY, iRectWidth, 1, uColor);
	this->FillRect(iX, iY + iRectHeight - 1, iRectWidth, 1, uColor);
	this->FillRect(iX, iY, 1, iRectHeight, uColor);
	this->FillRect(iX + iRectWidth - 1, iY, 1, iRectHeight, uColor);
}

//Between two colors, uAlpha of 255 being all uFront.
static uint Blend(uint uBack, uint uFront, uint uAlpha)
{
	uint uColor = 0;
	for(uint uShift = 0; uShift <= 16; uShift += 8)
	{
		const uint uPart = ((uBack >> uShift) & 0xFF) * (255 - uAlpha) + ((uFront >> uShift) & 0xFF) * uAlpha;
		uColor |= ((uPart + 127) / 255) << uShift;
	}
	return uColor;
}

void Surface::DrawText(const Font *pFont, int iX, int iY, const char *sText, uint uColor)
{
	uColor = Theme::Color(uColor);
	this->Changed(iX, iY, pFont->TextWidth(sText), pFont->Height());
	for(; *sText; sText++)
	{
		const FONTGLYPH *pGlyph = pFont->Glyph(*sText);
		for(int iRow = 0; iRow < pGlyph->iHeight; iRow++)
		{
			const int iPixelY = iY + pGlyph->iTop + iRow;
			for(int iColumn = 0; iColumn < pGlyph->iWidth; iColumn++)
			{
				const int iPixelX = iX + pGlyph->iLeft + iColumn;
				const uint uAlpha = pGlyph->pAlpha[iRow * pGlyph->iWidth + iColumn];
				if(uAlpha && iPixelX >= 0 && iPixelY >= 0 && iPixelX < this->iWidth && iPixelY < this->iHeight)
				{
					uint *pPixel = &this->pPixels[iPixelY * this->iWidth + iPixelX];
					*pPixel = Blend(*pPixel, uColor, uAlpha);
				}
			}
		}
		iX += pGlyph->iAdvance;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

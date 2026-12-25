////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_SCREENVIEW_CPP_
#define _RDPSERV_SCREENVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ScreenView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "ScreenView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ScreenView::ScreenView(void)
{
	this->pPixels = NULL;
	this->uWidth = 0;
	this->uHeight = 0;
	this->iLeft = 0;
	this->iTop = 0;
	this->uDrawnWidth = 0;
	this->uDrawnHeight = 0;
	this->bDrawnText = false;
	this->bAll = true;
}

ScreenView::~ScreenView(void)
{
	free(this->pPixels);
}

bool ScreenView::Create(uint uNewWidth, uint uNewHeight)
{
	free(this->pPixels);
	this->pPixels = (uint *)calloc(uNewWidth * uNewHeight, sizeof(uint));
	this->uWidth = this->pPixels ? uNewWidth : 0;
	this->uHeight = this->pPixels ? uNewHeight : 0;
	this->bAll = true;
	return this->pPixels != NULL;
}

void ScreenView::DrawTile(Surface *pSurface, uint uX, uint uY) const
{
	const uint uTileWidth = (this->uWidth - uX < SCREEN_TILE_WIDTH) ? this->uWidth - uX : SCREEN_TILE_WIDTH;
	const uint uTileHeight = (this->uHeight - uY < SCREEN_TILE_HEIGHT) ? this->uHeight - uY : SCREEN_TILE_HEIGHT;
	for(uint uRow = uY; uRow < uY + uTileHeight; uRow++)
	{
		memcpy(pSurface->Pixels() + (this->iTop + uRow) * pSurface->Width() + this->iLeft + uX, this->pPixels + uRow * this->uWidth + uX,
			uTileWidth * sizeof(uint));
	}
	pSurface->Changed(this->iLeft + uX, this->iTop + uY, uTileWidth, uTileHeight);
}

void ScreenView::Draw(Surface *pSurface, const SYSSCREENSTATE *pState, const ushort *pText)
{
	const uint uNowWidth = pState->bText ? pState->uWidth * TEXT_CELL_WIDTH : pState->uWidth;
	const uint uNowHeight = pState->bText ? pState->uHeight * TEXT_CELL_HEIGHT : pState->uHeight;
	if(this->bAll || uNowWidth != this->uDrawnWidth || uNowHeight != this->uDrawnHeight || pState->bText != this->bDrawnText)
	{
		this->bAll = true;
		this->uDrawnWidth = uNowWidth;
		this->uDrawnHeight = uNowHeight;
		this->bDrawnText = pState->bText;
		this->iLeft = (pSurface->Width() - (int)uNowWidth) / 2;
		this->iTop = (pSurface->Height() - (int)uNowHeight) / 2;
		pSurface->FillRect(0, 0, pSurface->Width(), pSurface->Height(), 0);
		this->Text.Reset();
	}
	if(pState->bText)
	{
		this->Text.Draw(pSurface, this->iLeft, this->iTop, pState, pText);
	}
	else{
		uint uTile = 0;
		for(uint uY = 0; uY < this->uHeight; uY += SCREEN_TILE_HEIGHT)
		{
			for(uint uX = 0; uX < this->uWidth; uX += SCREEN_TILE_WIDTH, uTile++)
			{
				if(this->bAll || (pState->uTiles[uTile / 32] & (1u << (uTile % 32))))
				{
					this->DrawTile(pSurface, uX, uY);
				}
			}
		}
	}
	this->bAll = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

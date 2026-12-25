////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_TEXTVIEW_CPP_
#define _RDPSERV_TEXTVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "TextView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CURSOR_LINE		14		//Of a character. It is two lines high.

//The colors of a text mode.
static const uint gColors[16] = {
	0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
	0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextView::TextView(void)
{
	this->bAll = true;
	this->uCursor = SCREEN_NO_CURSOR;
	memset(this->Drawn, 0, sizeof(this->Drawn));
	memset(this->Font, 0, sizeof(this->Font));
	Graphics::GetFont(this->Font);
}

void TextView::DrawCell(Surface *pSurface, uint uColumn, uint uLine, ushort uCell, bool bCursor) const
{
	const byte *pGlyph = this->Font + (uCell & 0xFF) * GRAPHICS_FONT_HEIGHT;
	const uint uFront = gColors[(uCell >> 8) & 15];
	const uint uBack = gColors[uCell >> 12];
	for(uint uRow = 0; uRow < TEXT_CELL_HEIGHT; uRow++)
	{
		uint *pOut = pSurface->Pixels() + (uLine * TEXT_CELL_HEIGHT + uRow) * pSurface->Width() + uColumn * TEXT_CELL_WIDTH;
		const uint uBits = (bCursor && uRow >= CURSOR_LINE) ? 0xFF : pGlyph[uRow];
		for(uint uPixel = 0; uPixel < TEXT_CELL_WIDTH; uPixel++)
		{
			pOut[uPixel] = (uBits & (0x80 >> uPixel)) ? uFront : uBack;
		}
	}
	pSurface->Changed(uColumn * TEXT_CELL_WIDTH, uLine * TEXT_CELL_HEIGHT, TEXT_CELL_WIDTH, TEXT_CELL_HEIGHT);
}

void TextView::Draw(Surface *pSurface, const SYSSCREENSTATE *pState, const ushort *pText)
{
	for(uint uCell = 0; uCell < pState->uWidth * pState->uHeight; uCell++)
	{
		const bool bCursor = uCell == pState->uCursor;
		if(this->bAll || this->Drawn[uCell] != pText[uCell] || bCursor != (uCell == this->uCursor))
		{
			this->DrawCell(pSurface, uCell % pState->uWidth, uCell / pState->uWidth, pText[uCell], bCursor);
			this->Drawn[uCell] = pText[uCell];
		}
	}
	this->uCursor = pState->uCursor;
	this->bAll = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

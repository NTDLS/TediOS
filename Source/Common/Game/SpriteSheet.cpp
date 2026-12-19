////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_SPRITESHEET_CPP_
#define _GAME_SPRITESHEET_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SpriteSheet.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SpriteSheet.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SpriteSheet::SpriteSheet(void)
{
	this->iFrameWidth = 0;
	this->iFrameHeight = 0;
	this->iColumns = 0;
	this->iRows = 0;
}

//Counts how many frames fit in the picture, after bLoaded said that there is one. Returns bLoaded.
bool SpriteSheet::SetFrames(bool bLoaded, int iFrameWidth, int iFrameHeight)
{
	const bool bFrames = bLoaded && iFrameWidth > 0 && iFrameHeight > 0;
	this->iFrameWidth = iFrameWidth;
	this->iFrameHeight = iFrameHeight;
	this->iColumns = bFrames ? this->Sheet.Width() / iFrameWidth : 0;
	this->iRows = bFrames ? this->Sheet.Height() / iFrameHeight : 0;
	return bLoaded;
}

bool SpriteSheet::Load(const char *sPath, int iFrameWidth, int iFrameHeight)
{
	return this->SetFrames(this->Sheet.Load(sPath), iFrameWidth, iFrameHeight);
}

bool SpriteSheet::LoadMemory(const void *pData, uint uSize, int iFrameWidth, int iFrameHeight)
{
	return this->SetFrames(this->Sheet.LoadMemory(pData, uSize), iFrameWidth, iFrameHeight);
}

bool SpriteSheet::Create(int iFrameWidth, int iFrameHeight, int iColumns, int iRows)
{
	return this->SetFrames(this->Sheet.Create(iFrameWidth * iColumns, iFrameHeight * iRows), iFrameWidth, iFrameHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Empty for a frame that does not exist, so that Draw() draws nothing.
Rect SpriteSheet::FrameRect(int iFrame) const
{
	if(iFrame < 0 || iFrame >= this->Count())
	{
		return Rect();
	}
	return Rect((iFrame % this->iColumns) * this->iFrameWidth, (iFrame / this->iColumns) * this->iFrameHeight,
		this->iFrameWidth, this->iFrameHeight);
}

void SpriteSheet::Draw(Painter *pPainter, int iFrame, int iX, int iY, uint uOpacity) const
{
	this->Draw(pPainter, iFrame, Rect(iX, iY, this->iFrameWidth, this->iFrameHeight), uOpacity);
}

void SpriteSheet::Draw(Painter *pPainter, int iFrame, const Rect &rTarget, uint uOpacity) const
{
	const Rect rFrame = this->FrameRect(iFrame);
	if(!rFrame.IsEmpty())
	{
		pPainter->DrawImage(rTarget, &this->Sheet, rFrame, uOpacity);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

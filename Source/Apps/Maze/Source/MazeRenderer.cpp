////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZERENDERER_CPP_
#define _MAZE_MAZERENDERER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    True
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "MazeRenderer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TILE_SIZE			64
#define VIEW_SLOPE			0.66f	//How far one sees to each side, for every step ahead.
#define FOCAL_LENGTH		((float)(MAZE_VIEW_WIDTH / 2) / VIEW_SLOPE)	//Pixels of something with a size and distance of 1.
#define NEAREST				0.05f
#define MAZE_THREADS		2		//A frame takes about a millisecond: waking more CPUs takes longer than they save.
#define TEXTURE_FLOOR		6
#define TEXTURE_CEILING		7

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool MazeRenderer::Load(void)
{
	char sPath[APPLICATION_MAX_PATH];
	Image Walls;
	AppSettings::GetPath("Maze", "Walls.png", sPath);
	if(!Walls.Load(sPath))
	{
		this->sError = Walls.ErrorText();
		return false;
	}
	AppSettings::GetPath("Maze", "Sprites.png", sPath);
	if(!this->SpritePictures.Load(sPath, TILE_SIZE, TILE_SIZE))
	{
		this->sError = this->SpritePictures.ErrorText();
		return false;
	}
	this->sError = "";
	this->Pool.SetThreads(MAZE_THREADS);
	for(int iTexture = 0; iTexture < MAZE_TEXTURES; iTexture++)
	{
		this->Textures[iTexture].Create(&Walls, Rect(iTexture * TILE_SIZE, 0, TILE_SIZE, TILE_SIZE));
	}
	for(int iSprite = 0; iSprite < SPRITE_COUNT; iSprite++)
	{
		this->SpriteTextures[iSprite].Create(this->SpritePictures.Picture(), this->SpritePictures.FrameRect(iSprite));
	}
	return true;
}

//Darker further away. 256 is the color as it is.
uint MazeRenderer::LightAt(float fDepth) const
{
	return (uint)GameMath::Clamp(270 - (int)(fDepth * 20.0f) + (int)this->uBrightness, 40, 256);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//From this column up to the next one, not including it. The walls go over it.
void MazeRenderer::DrawFloors(int iLeft, int iRight)
{
	const float fSide = ((float)iLeft + 0.5f) / FOCAL_LENGTH - VIEW_SLOPE;
	const Vector2 vRay = this->vForward + this->vRight * fSide;
	for(int iY = 0; iY < MAZE_VIEW_HEIGHT; iY++)
	{
		const bool bFloor = iY >= this->iHorizon;
		const float fBelow = GameMath::Abs((float)(iY - this->iHorizon) + 0.5f);
		//The eyes are in the middle between floor and ceiling.
		const float fDepth = 0.5f * FOCAL_LENGTH / fBelow;
		if(fDepth > 40.0f)
		{
			continue; //A wall is always closer.
		}
		const uint *pTexture = this->Textures[bFloor ? TEXTURE_FLOOR : TEXTURE_CEILING].Pixels();
		const uint uLight = this->LightAt(fDepth);
		//In 1/65536 of a cell. One cell is one texture.
		int iPlaceX = (int)((this->vPlayer.fX + vRay.fX * fDepth) * 65536.0f);
		int iPlaceY = (int)((this->vPlayer.fY + vRay.fY * fDepth) * 65536.0f);
		const int iStepX = (int)(this->vRight.fX * fDepth / FOCAL_LENGTH * 65536.0f);
		const int iStepY = (int)(this->vRight.fY * fDepth / FOCAL_LENGTH * 65536.0f);
		uint *pOut = &this->pPixels[iY * MAZE_VIEW_WIDTH + iLeft];
		for(int iX = iLeft; iX < iRight; iX++)
		{
			*pOut++ = GameMath::Shade(pTexture[((iPlaceY >> 10) & 63) * TILE_SIZE + ((iPlaceX >> 10) & 63)], uLight);
			iPlaceX += iStepX;
			iPlaceY += iStepY;
		}
	}
}

void MazeRenderer::DrawWall(int iX)
{
	const float fSide = ((float)iX + 0.5f) / FOCAL_LENGTH - VIEW_SLOPE;
	const Vector2 vRay = this->vForward + this->vRight * fSide;
	RAYHIT Hit;
	this->pWorld->Map()->Cast(this->vPlayer.fX, this->vPlayer.fY, vRay.fX, vRay.fY, &Hit);
	//The ray has a length of 1 straight ahead, so this is the depth and not the distance: else, walls would look round.
	const float fDepth = GameMath::Max(Hit.fDistance, NEAREST);
	this->fDepths[iX] = fDepth;

	//For the map: the wall, and a few places on the way to it.
	const int iSeenSteps = GameMath::Min((int)(fDepth * 2.0f), 40);
	for(int iStep = 0; (iX & 15) == 0 && iStep <= iSeenSteps; iStep++)
	{
		const Vector2 vPlace = this->vPlayer + vRay * ((float)iStep * 0.5f);
		this->pWorld->uSeen[(int)vPlace.fY][(int)vPlace.fX] = 1;
	}
	if((iX & 3) == 0)
	{
		const Vector2 vWall = this->vPlayer + vRay * (Hit.fDistance + 0.01f);
		this->pWorld->uSeen[GameMath::Clamp((int)vWall.fY, 0, MAZE_MAX_SIZE - 1)][GameMath::Clamp((int)vWall.fX, 0, MAZE_MAX_SIZE - 1)] = 1;
	}

	const int iHeight = (int)(FOCAL_LENGTH / fDepth);
	int iTop = this->iHorizon - iHeight / 2;
	int iBottom = iTop + iHeight;
	const int iStep = (TILE_SIZE << 16) / GameMath::Max(iHeight, 1);
	int iRow = 0;
	if(iTop < 0)
	{
		iRow = -iTop * iStep;
		iTop = 0;
	}
	iBottom = GameMath::Min(iBottom, MAZE_VIEW_HEIGHT);

	//One pair of sides is darker, so that the corners can be seen.
	uint uLight = this->LightAt(fDepth);
	uLight = Hit.bSideX ? uLight : uLight * 3 / 4;
	const uint *pTexture = this->Textures[Hit.iCell - 1].Pixels() + (int)(Hit.fAcross * (float)TILE_SIZE);
	uint *pOut = &this->pPixels[iTop * MAZE_VIEW_WIDTH + iX];
	for(int iY = iTop; iY < iBottom; iY++)
	{
		*pOut = GameMath::Shade(pTexture[((iRow >> 16) & 63) * TILE_SIZE], uLight);
		pOut += MAZE_VIEW_WIDTH;
		iRow += iStep;
	}
}

//The part of it between these columns, where no wall is in front of it.
void MazeRenderer::DrawSprite(const SPRITE *pSprite, int iLeft, int iRight)
{
	iLeft = GameMath::Max(iLeft, pSprite->iLeft);
	iRight = GameMath::Min(iRight, pSprite->iLeft + pSprite->iSize);
	const int iTop = GameMath::Max(pSprite->iTop, 0);
	const int iBottom = GameMath::Min(pSprite->iTop + pSprite->iSize, MAZE_VIEW_HEIGHT);
	const int iStep = (TILE_SIZE << 16) / pSprite->iSize;
	const uint uLight = this->LightAt(pSprite->fDepth);
	for(int iX = iLeft; iX < iRight; iX++)
	{
		if(this->fDepths[iX] < pSprite->fDepth)
		{
			continue;
		}
		const uint *pTexture = pSprite->pTexture->Pixels() + (((iX - pSprite->iLeft) * iStep >> 16) & 63);
		uint *pOut = &this->pPixels[iTop * MAZE_VIEW_WIDTH + iX];
		int iRow = (iTop - pSprite->iTop) * iStep;
		for(int iY = iTop; iY < iBottom; iY++)
		{
			const uint uPixel = pTexture[((iRow >> 16) & 63) * TILE_SIZE];
			if(uPixel >= 0x80000000) //Half of it is enough: there is no blending here.
			{
				*pOut = GameMath::Shade(uPixel, uLight);
			}
			pOut += MAZE_VIEW_WIDTH;
			iRow += iStep;
		}
	}
}

void MazeRenderer::DrawBandProc(void *pContext, int iBand)
{
	((MazeRenderer *)pContext)->DrawBand(iBand);
}

void MazeRenderer::DrawBand(int iBand)
{
	const int iLeft = iBand * MAZE_VIEW_WIDTH / MAZE_BANDS;
	const int iRight = (iBand + 1) * MAZE_VIEW_WIDTH / MAZE_BANDS;
	this->DrawFloors(iLeft, iRight);
	for(int iX = iLeft; iX < iRight; iX++)
	{
		this->DrawWall(iX);
	}
	for(int iSprite = 0; iSprite < this->iFound; iSprite++)
	{
		this->DrawSprite(&this->Found[iSprite], iLeft, iRight);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts everything in front of the player in Found, with the picture that it has now, from far to near.
void MazeRenderer::FindSprites(float fTime)
{
	this->iFound = 0;
	for(int iThing = 0; iThing < this->pWorld->ThingCount(); iThing++)
	{
		const MAZETHING *pThing = this->pWorld->Thing(iThing);
		const Vector2 vTo = Vector2(pThing->fX, pThing->fY) - this->vPlayer;
		const float fDepth = vTo.Dot(this->vForward);
		const float fSide = vTo.Dot(this->vRight);
		if(pThing->bGone || fDepth < 0.2f || GameMath::Abs(fSide) > fDepth * VIEW_SLOPE + 0.6f)
		{
			continue;
		}

		//Not all of them in the same step.
		const float fOwnTime = fTime + (float)iThing * 0.37f;
		int iPicture = SPRITE_KEY + pThing->iType - THING_KEY;
		float fRaise = 0.0f;
		if(MazeWorld::IsMonster(pThing->iType))
		{
			const bool bBat = pThing->iType == THING_BAT;
			const bool bMad = pThing->fHurt > 0.0f || pThing->fBite > 0.6f;
			iPicture = (bBat ? SPRITE_BAT : SPRITE_SLIME)
				+ ((pThing->iHealth <= 0) ? 3 : bMad ? 2 : ((int)(fOwnTime * (bBat ? 8.0f : 3.0f)) & 1));
			fRaise = (bBat && pThing->iHealth > 0) ? 0.06f * GameMath::Sin(fOwnTime * 5.0f) : 0.0f;
		}
		else if(pThing->iType == THING_COIN)
		{
			iPicture = SPRITE_COIN + ((int)(fOwnTime * 7.0f) & 3);
		}

		SPRITE Sprite;
		Sprite.fDepth = fDepth;
		Sprite.iSize = GameMath::Max((int)(FOCAL_LENGTH / fDepth), 1);
		Sprite.iLeft = MAZE_VIEW_WIDTH / 2 + (int)(fSide / fDepth * FOCAL_LENGTH) - Sprite.iSize / 2;
		Sprite.iTop = this->iHorizon - Sprite.iSize / 2 - (int)(fRaise * (float)Sprite.iSize);
		Sprite.pTexture = &this->SpriteTextures[iPicture];
		int iPlace = this->iFound++;
		while(iPlace > 0 && this->Found[iPlace - 1].fDepth < fDepth)
		{
			this->Found[iPlace] = this->Found[iPlace - 1];
			iPlace--;
		}
		this->Found[iPlace] = Sprite;
	}
}

void MazeRenderer::Draw(uint *pPixels, MazeWorld *pWorld, int iLookUp, float fTime, bool bFlash)
{
	this->pPixels = pPixels;
	this->pWorld = pWorld;
	this->vPlayer = Vector2(pWorld->PlayerX(), pWorld->PlayerY());
	this->vForward = Vector2::FromAngle(pWorld->PlayerAngle());
	this->vRight = Vector2(-this->vForward.fY, this->vForward.fX);
	this->iHorizon = MAZE_VIEW_HEIGHT / 2 + iLookUp;
	this->uBrightness = bFlash ? 60 : 0;
	this->FindSprites(fTime);
	this->Pool.Run(DrawBandProc, this, MAZE_BANDS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

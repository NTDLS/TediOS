////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERSCENE_CPP_
#define _RACER_RACERSCENE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RacerScene.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "../../../Common/Forms/Forms.h"
#include "RacerScene.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GROUND_TEXTURE	(1.0f / 9.0f)		//Textures for each meter.
#define ROCK_TEXTURE	(1.0f / 26.0f)
#define ROAD_TEXTURE	(1.0f / 16.0f)
#define SKY_DISTANCE	4000.0f
#define SKY_COLUMNS		32
#define SKY_LINES		10
#define TREE_STEPS		96					//Distances that the trees are sorted by.

static const struct {
	uint uPaint;
	uint uStripe;
} gPaints[RACE_CARS] = {
	{ RGB(206, 22, 26), RGB(240, 240, 240) }, { RGB(26, 84, 190), RGB(245, 245, 245) }, { RGB(238, 190, 28), RGB(24, 24, 28) }, { RGB(232, 234, 238), RGB(210, 30, 34) },
	{ RGB(28, 130, 70), RGB(240, 220, 70) }, { RGB(240, 108, 24), RGB(30, 40, 90) }, { RGB(122, 46, 160), RGB(235, 235, 240) }, { RGB(34, 36, 42), RGB(60, 210, 210) } };

uint RacerScene::PaintColor(int iPaint)
{
	return gPaints[iPaint].uPaint;
}

RacerScene::RacerScene(void)
{
	this->Body.CreateBody();
	this->Wheel.CreateWheel();
	this->iHeadlights = 0;
}

__attribute__((force_align_arg_pointer)) bool RacerScene::Load(int iTrack)
{
	return this->Art.Create(iTrack) && this->Road.Create(iTrack);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//It aligns the stack for SSE, see Raster::DrawBand().
__attribute__((force_align_arg_pointer)) void RacerScene::Draw(Raster *pRaster, WorkerPool *pPool, uint *pPixels, int iWidth, int iHeight,
	const RACECAMERA *pCamera, const Race *pRace, float fClock)
{
	this->pRaster = pRaster;
	this->pCamera = pCamera;
	this->pTheme = this->Road.Look();
	pRaster->Begin(pPixels, iWidth, iHeight);
	pRaster->SetCamera(pCamera->vPlace, pCamera->fYaw, pCamera->fPitch, pCamera->fRoll, pCamera->fFieldOfView);
	pRaster->SetFog(this->pTheme->uFog, this->pTheme->fFogHalf);
	this->FindHeadlights(pRace);

	//The solid things, the close ones first: what is behind them is not drawn then.
	for(int iCar = 0; iCar < pRace->iCars; iCar++)
	{
		if(iCar != pCamera->iHiddenCar)
		{
			this->DrawCar(&pRace->Cars[iCar]);
		}
	}
	this->DrawRoad();
	this->DrawWalls();
	this->DrawGround();
	this->DrawBalloons(fClock);
	this->DrawSky();

	//Then what one can see through, from far to near.
	this->DrawWater(fClock);
	for(int iCar = 0; iCar < pRace->iCars; iCar++)
	{
		this->DrawShadow(&pRace->Cars[iCar]);
	}
	this->DrawTrees();
	this->DrawTraces(pRace);
	this->DrawLamps();
	pRaster->End(pPool);
}

//At night, the cars that are closest to the camera have lights that shine on things.
void RacerScene::FindHeadlights(const Race *pRace)
{
	this->iHeadlights = 0;
	for(int iPlace = 0; this->pTheme->bNight && iPlace < pRace->iCars && this->iHeadlights < (this->pCamera->bSimple ? 1 : MAX_HEADLIGHTS); iPlace++)
	{
		const RacerCar *pCar = &pRace->Cars[iPlace];
		if((pCar->vPlace - this->pCamera->vPlace).Length() < 130.0f)
		{
			this->vHeadlightsTo[this->iHeadlights] = pCar->Forward();
			this->vHeadlights[this->iHeadlights++] = pCar->ToWorld(Vector3(0.0f, 0.6f, 2.0f));
		}
	}
}

void RacerScene::AddHeadlights(const Vector3 &vPlace, float *pRed, float *pGreen, float *pBlue) const
{
	for(int iLight = 0; iLight < this->iHeadlights; iLight++)
	{
		const float fX = vPlace.fX - this->vHeadlights[iLight].fX;
		const float fZ = vPlace.fZ - this->vHeadlights[iLight].fZ;
		const Vector2 &vFront = this->vHeadlightsTo[iLight];
		const float fAhead = fX * vFront.fX + fZ * vFront.fY;
		if(fAhead < -1.0f || fAhead > 95.0f)
		{
			continue;
		}
		const float fWide = 1.8f + fAhead * 0.34f;
		const float fSide = GameMath::Abs(fX * vFront.fY - fZ * vFront.fX) / fWide;
		if(fSide < 1.0f)
		{
			const float fPower = (1.0f - fSide * fSide) * 1.5f * GameMath::Min(fAhead * 0.25f + 0.25f, 1.0f) / (1.0f + fAhead * fAhead * 0.0011f);
			*pRed += fPower;
			*pGreen += fPower * 0.96f;
			*pBlue += fPower * 0.82f;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A half ball around the camera.
void RacerScene::DrawSky(void)
{
	RASTERPOINT Lines[2][SKY_COLUMNS + 1];
	for(int iLine = 0; iLine <= SKY_LINES; iLine++)
	{
		const float fPart = (float)iLine / (float)SKY_LINES;
		const float fPitch = SKY_LOW + fPart * fPart * (PI * 0.5f - SKY_LOW);	//See RacerArt::MakeSky().
		const float fUp = GameMath::Sin(fPitch) * SKY_DISTANCE;
		const float fOut = GameMath::Cos(fPitch) * SKY_DISTANCE;
		RASTERPOINT *pNow = Lines[iLine & 1];
		const RASTERPOINT *pLast = Lines[1 - (iLine & 1)];
		for(int iColumn = 0; iColumn <= SKY_COLUMNS; iColumn++)
		{
			const float fAround = (float)iColumn / (float)SKY_COLUMNS;
			const float fYaw = fAround * TWO_PI;
			this->pRaster->SetPoint(&pNow[iColumn], this->pCamera->vPlace + Vector3(GameMath::Sin(fYaw) * fOut, fUp, GameMath::Cos(fYaw) * fOut), fAround,
				0.998f - fPart * 0.996f, 1.0f, 1.0f, 1.0f);
			if(iLine && iColumn)
			{
				this->pRaster->Quad(&pLast[iColumn - 1], &pLast[iColumn], &pNow[iColumn], &pNow[iColumn - 1], this->Picture(TEXTURE_SKY), RASTER_SOLID, 1.0f, false);
			}
		}
	}
}

void RacerScene::DrawGround(void)
{
	for(int iBlockZ = 0; iBlockZ < GROUND_CELLS; iBlockZ += GROUND_BLOCK)
	{
		for(int iBlockX = 0; iBlockX < GROUND_CELLS; iBlockX += GROUND_BLOCK)
		{
			const float fHalf = (float)GROUND_BLOCK * GROUND_CELL * 0.5f;
			const Vector3 vMiddle(RacerTrack::GroundPlace(iBlockX) + fHalf, this->Road.GroundHeight(iBlockX + GROUND_BLOCK / 2, iBlockZ + GROUND_BLOCK / 2),
				RacerTrack::GroundPlace(iBlockZ) + fHalf);
			const float fAway = (vMiddle - this->pCamera->vPlace).Length();
			if(fAway > this->pCamera->fFar + fHalf || !this->pRaster->IsVisible(vMiddle, fHalf * 1.6f))
			{
				continue;
			}
			RASTERPOINT *pPoint = this->GroundPoints;
			for(int iZ = iBlockZ; iZ <= iBlockZ + GROUND_BLOCK; iZ++)
			{
				for(int iX = iBlockX; iX <= iBlockX + GROUND_BLOCK; iX++)
				{
					const Vector3 vPlace(RacerTrack::GroundPlace(iX), this->Road.GroundHeight(iX, iZ), RacerTrack::GroundPlace(iZ));
					const LIGHTCOLOR *pLight = this->Road.GroundLight(iX, iZ);
					float fRed = pLight->fRed, fGreen = pLight->fGreen, fBlue = pLight->fBlue;
					if(this->iHeadlights && fAway < 200.0f)
					{
						this->AddHeadlights(vPlace, &fRed, &fGreen, &fBlue);
					}
					this->pRaster->SetPoint(pPoint++, vPlace, vPlace.fX * GROUND_TEXTURE, vPlace.fZ * GROUND_TEXTURE, fRed, fGreen, fBlue);
				}
			}
			for(int iZ = 0; iZ < GROUND_BLOCK; iZ++)
			{
				for(int iX = 0; iX < GROUND_BLOCK; iX++)
				{
					RASTERPOINT *p = &this->GroundPoints[iZ * (GROUND_BLOCK + 1) + iX];
					if(!this->Road.IsRock(iBlockX + iX, iBlockZ + iZ))
					{
						this->pRaster->Quad(&p[0], &p[1], &p[GROUND_BLOCK + 2], &p[GROUND_BLOCK + 1], this->Picture(TEXTURE_GROUND), RASTER_SOLID);
						continue;
					}
					//Steep: the texture goes around and up, else it would be stretched.
					RASTERPOINT Rock[4] = { p[0], p[1], p[GROUND_BLOCK + 2], p[GROUND_BLOCK + 1] };
					for(int iCorner = 0; iCorner < 4; iCorner++)
					{
						const int iAtX = iBlockX + iX + ((iCorner == 1 || iCorner == 2) ? 1 : 0);
						const int iAtZ = iBlockZ + iZ + ((iCorner >= 2) ? 1 : 0);
						Rock[iCorner].fU = (RacerTrack::GroundPlace(iAtX) + RacerTrack::GroundPlace(iAtZ)) * ROCK_TEXTURE;
						Rock[iCorner].fV = -this->Road.GroundHeight(iAtX, iAtZ) * ROCK_TEXTURE;
					}
					this->pRaster->Quad(&Rock[0], &Rock[1], &Rock[2], &Rock[3], this->Picture(TEXTURE_ROCK), RASTER_SOLID);
				}
			}
		}
	}
}

//The water, and over it the light of the sky: the lower the look, the more.
void RacerScene::DrawWater(float fClock)
{
	const float fLevel = this->Road.WaterLevel();
	if(fLevel < -100.0f || this->pCamera->bSimple)
	{
		return;
	}
	const float fCell = 45.0f;
	RASTERPOINT Lines[2][13];
	RASTERPOINT Shine[2][13];
	for(int iZ = 0; iZ <= 12; iZ++)
	{
		for(int iX = 0; iX <= 12; iX++)
		{
			const Vector3 vPlace(-110.0f + (float)(iX - 6) * fCell, fLevel, 60.0f + (float)(iZ - 6) * fCell);
			const Vector3 vLook = (vPlace - this->pCamera->vPlace).Normalized();
			const float fFlat = 1.0f - GameMath::Min(GameMath::Abs(vLook.fY), 1.0f);
			const float fSky = 0.10f + fFlat * fFlat * fFlat * fFlat * 0.62f;
			//Towards the sun, it glitters.
			const Vector3 vMirror(vLook.fX, -vLook.fY, vLook.fZ);
			const float fSun = GameMath::Max(vMirror.Dot(this->Road.SunDirection()), 0.0f);
			const float fGlitter = fSun * fSun * fSun * fSun * fSun * fSun * 1.6f;
			this->pRaster->SetPoint(&Lines[iZ & 1][iX], vPlace, vPlace.fX / 22.0f + fClock * 0.02f, vPlace.fZ / 22.0f + fClock * 0.012f, 0.72f, 0.78f, 0.82f);
			Shine[iZ & 1][iX] = Lines[iZ & 1][iX];
			Shine[iZ & 1][iX].fU = vPlace.fX / 31.0f - fClock * 0.017f;
			Shine[iZ & 1][iX].fV = vPlace.fZ / 31.0f + fClock * 0.023f;
			Shine[iZ & 1][iX].fLight[2] = fSky * 2.6f + fGlitter;
			Shine[iZ & 1][iX].fLight[1] = fSky * 1.5f + fGlitter * 0.5f;
			Shine[iZ & 1][iX].fLight[0] = fSky * 1.35f + fGlitter * 0.3f;
			if(iX && iZ)
			{
				const RASTERPOINT *pLast = Lines[1 - (iZ & 1)];
				const RASTERPOINT *pNow = Lines[iZ & 1];
				this->pRaster->Quad(&pLast[iX - 1], &pLast[iX], &pNow[iX], &pNow[iX - 1], this->Picture(TEXTURE_WATER), RASTER_BLEND);
				pLast = Shine[1 - (iZ & 1)];
				pNow = Shine[iZ & 1];
				this->pRaster->Quad(&pLast[iX - 1], &pLast[iX], &pNow[iX], &pNow[iX - 1], this->Picture(TEXTURE_WATER), RASTER_ADD);
			}
		}
	}
}

void RacerScene::DrawRoad(void)
{
	static const float gAcross[TRACK_ACROSS] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 0.0f, 0.0f, 0.0f };
	RASTERPOINT Lines[2][TRACK_ACROSS];
	int iReady = -2;					//The point that Lines[iReady & 1] is for.
	for(int iPoint = 0; iPoint < this->Road.Points(); iPoint++)
	{
		const Vector3 vMiddle = this->Road.Point(iPoint)->vPlace;
		if((vMiddle - this->pCamera->vPlace).Length() > this->pCamera->fFar || !this->pRaster->IsVisible(vMiddle, 22.0f))
		{
			continue;
		}
		for(int iLine = iPoint; iLine <= iPoint + 1; iLine++)
		{
			if(iLine == iReady)
			{
				continue;
			}
			const TRACKPOINT *pPoint = this->Road.Point(iLine);
			for(int iCorner = 0; iCorner < TRACK_ACROSS; iCorner++)
			{
				float fRed = pPoint->Light[iCorner].fRed, fGreen = pPoint->Light[iCorner].fGreen, fBlue = pPoint->Light[iCorner].fBlue;
				if(this->iHeadlights)
				{
					this->AddHeadlights(pPoint->vAcross[iCorner], &fRed, &fGreen, &fBlue);
				}
				this->pRaster->SetPoint(&Lines[iLine & 1][iCorner], pPoint->vAcross[iCorner], gAcross[iCorner], (float)iLine * this->Road.Piece() * ROAD_TEXTURE, fRed,
					fGreen, fBlue);
			}
		}
		iReady = iPoint + 1;
		const TRACKPOINT *pFrom = this->Road.Point(iPoint);
		const TRACKPOINT *pTo = this->Road.Point(iPoint + 1);
		for(int iPart = 0; iPart + 1 < TRACK_ACROSS; iPart++)
		{
			RASTERPOINT Corners[4] = { Lines[iPoint & 1][iPart], Lines[iPoint & 1][iPart + 1], Lines[1 - (iPoint & 1)][iPart + 1], Lines[1 - (iPoint & 1)][iPart] };
			int iTexture = TEXTURE_ROAD;
			if(iPart < 3 || iPart > 6)
			{
				const bool bKerb = (iPart == 2 || iPart == 7) && pFrom->bKerb;
				iTexture = bKerb ? TEXTURE_KERB : pFrom->bTunnel ? TEXTURE_CONCRETE : TEXTURE_GROUND;
				const Vector3 *pPlaces[4] = { &pFrom->vAcross[iPart], &pFrom->vAcross[iPart + 1], &pTo->vAcross[iPart + 1], &pTo->vAcross[iPart] };
				for(int iCorner = 0; iCorner < 4; iCorner++)
				{
					//The ground goes on as it is next to the road.
					Corners[iCorner].fU = bKerb ? ((iCorner == 1 || iCorner == 2) ? 1.0f : 0.0f) : pPlaces[iCorner]->fX * GROUND_TEXTURE;
					Corners[iCorner].fV = bKerb ? (float)(iPoint & 1) + ((iCorner >= 2) ? 1.0f : 0.0f) : pPlaces[iCorner]->fZ * GROUND_TEXTURE;
				}
			}
			this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(iTexture), RASTER_SOLID);
		}
	}

	//The line at the start.
	const Vector3 vEdge[4] = { this->Road.At(-0.8f, -this->Road.Point(0)->fWidth), this->Road.At(-0.8f, this->Road.Point(0)->fWidth),
		this->Road.At(0.8f, this->Road.Point(0)->fWidth), this->Road.At(0.8f, -this->Road.Point(0)->fWidth) };
	RASTERPOINT Corners[4];
	const LIGHTCOLOR &Light = this->Road.Point(0)->Light[5];
	for(int iCorner = 0; iCorner < 4; iCorner++)
	{
		this->pRaster->SetPoint(&Corners[iCorner], vEdge[iCorner], (iCorner == 1 || iCorner == 2) ? 2.0f : 0.0f, (iCorner >= 2) ? 1.0f : 0.0f, Light.fRed, Light.fGreen,
			Light.fBlue);
	}
	this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(TEXTURE_CHECKERS), RASTER_CUT, 1.004f);
}

void RacerScene::DrawWalls(void)
{
	for(int iQuad = 0; iQuad < this->Road.iQuads; iQuad++)
	{
		const WALLQUAD *pQuad = &this->Road.pQuads[iQuad];
		const float fAway = (pQuad->vCenter - this->pCamera->vPlace).Length();
		//What is small can not be seen from far away.
		if(fAway > this->pCamera->fFar * 1.3f || fAway > pQuad->fRadius * 260.0f || !this->pRaster->IsVisible(pQuad->vCenter, pQuad->fRadius))
		{
			continue;
		}
		RASTERPOINT Corners[4];
		for(int iCorner = 0; iCorner < 4; iCorner++)
		{
			float fRed = pQuad->Light.fRed, fGreen = pQuad->Light.fGreen, fBlue = pQuad->Light.fBlue;
			if(this->iHeadlights && fAway < 120.0f)
			{
				this->AddHeadlights(pQuad->vCorners[iCorner], &fRed, &fGreen, &fBlue);
			}
			this->pRaster->SetPoint(&Corners[iCorner], pQuad->vCorners[iCorner], pQuad->fU[iCorner], pQuad->fV[iCorner], fRed, fGreen, fBlue);
		}
		this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(pQuad->iTexture), pQuad->bHoles ? RASTER_CUT : RASTER_SOLID);
	}
}

//The furthest ones first. Each step of distance has a list of its trees.
void RacerScene::DrawTrees(void)
{
	short iFirst[TREE_STEPS];
	memset(iFirst, 255, sizeof(iFirst));
	const float fFar = GameMath::Min(this->pCamera->fFar, 760.0f);
	const bool bShadows = !this->pCamera->bSimple && !this->pTheme->bNight;
	const Vector3 vSun = this->Road.SunDirection();
	const float fSunFlat = GameMath::Sqrt(vSun.fX * vSun.fX + vSun.fZ * vSun.fZ);
	for(int iTree = 0; iTree < this->Road.iTrees; iTree++)
	{
		const TREE *pTree = &this->Road.pTrees[iTree];
		const float fAhead = (pTree->vPlace - this->pCamera->vPlace).Dot(this->pRaster->Forward());
		if(fAhead < 0.5f || fAhead > fFar || !this->pRaster->IsVisible(pTree->vPlace + Vector3(0.0f, pTree->fHeight * 0.5f, 0.0f), pTree->fHeight))
		{
			continue;
		}
		const int iStep = (int)(GameMath::Sqrt(fAhead / fFar) * (float)(TREE_STEPS - 1));
		this->iTreeNext[iTree] = iFirst[iStep];
		iFirst[iStep] = (short)iTree;
		if(bShadows && fAhead < 170.0f && pTree->Light.fRed > this->pTheme->Ambient.fRed * 1.2f)
		{
			//On the ground, away from the sun.
			const float fLong = GameMath::Min(pTree->fHeight * fSunFlat / vSun.fY, pTree->fHeight * 1.6f);
			const Vector3 vAway(-vSun.fX / fSunFlat, 0.0f, -vSun.fZ / fSunFlat);
			const Vector3 vSide(vAway.fZ * pTree->fWidth * 0.42f, 0.0f, -vAway.fX * pTree->fWidth * 0.42f);
			RASTERPOINT Corners[4];
			for(int iCorner = 0; iCorner < 4; iCorner++)
			{
				Vector3 vAt = pTree->vPlace + vAway * ((iCorner >= 2) ? fLong : -0.6f) + vSide * ((iCorner == 1 || iCorner == 2) ? 1.0f : -1.0f);
				vAt.fY = this->Road.GroundAt(vAt.fX, vAt.fZ) + 0.08f;
				this->pRaster->SetPoint(&Corners[iCorner], vAt, (iCorner == 1 || iCorner == 2) ? 0.99f : 0.01f, (iCorner >= 2) ? 0.99f : 0.01f, 0.0f, 0.0f, 0.0f, 0.55f);
			}
			this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(TEXTURE_SHADOW), RASTER_BLEND, 1.012f);
		}
	}
	for(int iStep = TREE_STEPS - 1; iStep >= 0; iStep--)
	{
		for(int iTree = iFirst[iStep]; iTree >= 0; iTree = this->iTreeNext[iTree])
		{
			const TREE *pTree = &this->Road.pTrees[iTree];
			float fRed = pTree->Light.fRed, fGreen = pTree->Light.fGreen, fBlue = pTree->Light.fBlue;
			if(this->iHeadlights)
			{
				this->AddHeadlights(pTree->vPlace, &fRed, &fGreen, &fBlue);
			}
			//They stand upright, also when the camera looks down.
			const Vector3 vTop = pTree->vPlace + Vector3(0.0f, pTree->fHeight, 0.0f);
			const Vector3 vSide = Vector3(this->pRaster->Right().fX, 0.0f, this->pRaster->Right().fZ).Normalized() * (pTree->fWidth * 0.5f);
			RASTERPOINT Corners[4];
			this->pRaster->SetPoint(&Corners[0], vTop - vSide, 0.005f, 0.005f, fRed, fGreen, fBlue);
			this->pRaster->SetPoint(&Corners[1], vTop + vSide, 0.995f, 0.005f, fRed, fGreen, fBlue);
			this->pRaster->SetPoint(&Corners[2], pTree->vPlace + vSide, 0.995f, 0.995f, fRed, fGreen, fBlue);
			this->pRaster->SetPoint(&Corners[3], pTree->vPlace - vSide, 0.005f, 0.995f, fRed, fGreen, fBlue);
			this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(TEXTURE_TREE + pTree->iKind), RASTER_CUT);
		}
	}
}

//The light around the lamps of the city, and around the sun.
void RacerScene::DrawLamps(void)
{
	for(int iLamp = 0; iLamp < this->Road.iLamps; iLamp++)
	{
		const Vector3 &vLamp = this->Road.vLamps[iLamp];
		const float fAway = (vLamp - this->pCamera->vPlace).Length();
		if(fAway < this->pCamera->fFar && this->pRaster->IsVisible(vLamp, 3.0f))
		{
			const float fSize = 2.2f + fAway * 0.022f;
			this->pRaster->Sprite(vLamp, fSize, fSize, this->Picture(TEXTURE_GLOW), RASTER_ADD, 1.5f, 1.15f, 0.72f);
			this->pRaster->Sprite(vLamp, 0.7f, 0.5f, this->Picture(TEXTURE_GLOW), RASTER_ADD, 4.0f, 3.6f, 2.8f);
		}
	}
	const Vector3 vSun = this->pCamera->vPlace + this->Road.SunDirection() * (SKY_DISTANCE * 0.9f);
	const float fSize = this->pTheme->bNight ? 420.0f : 1700.0f;
	const float fPower = this->pTheme->bNight ? 0.5f : 0.75f;
	this->pRaster->Sprite(vSun, fSize, fSize, this->Picture(TEXTURE_GLOW), RASTER_ADD, fPower * 1.05f, fPower * 0.92f, fPower * 0.72f, 1.0f, false);
}

void RacerScene::DrawBalloons(float fClock)
{
	const int iAround = 12;
	const int iUp = 7;
	for(int iBalloon = 0; iBalloon < MAX_BALLOONS && !this->pTheme->bNight && !this->pCamera->bSimple; iBalloon++)
	{
		const Vector3 vCenter = this->Road.vBalloons[iBalloon] + Vector3(GameMath::Sin(fClock * 0.05f + (float)iBalloon) * 14.0f,
			GameMath::Sin(fClock * 0.21f + (float)iBalloon * 2.0f) * 4.0f, GameMath::Cos(fClock * 0.04f + (float)iBalloon) * 14.0f);
		if(!this->pRaster->IsVisible(vCenter, 16.0f))
		{
			continue;
		}
		RASTERPOINT Lines[2][13];
		const Vector3 vSun = this->Road.SunDirection();
		for(int iLine = 0; iLine <= iUp; iLine++)
		{
			const float fAngle = (float)iLine / (float)iUp * 2.72f;		//Open below.
			const float fOut = GameMath::Sin(fAngle) * ((fAngle > 1.57f) ? 1.0f - (fAngle - 1.57f) * 0.22f : 1.0f);
			const float fHeight = GameMath::Cos(fAngle) * ((fAngle > 1.57f) ? 1.35f : 1.0f);
			for(int iColumn = 0; iColumn <= iAround; iColumn++)
			{
				const float fYaw = (float)iColumn / (float)iAround * TWO_PI;
				const Vector3 vOut(GameMath::Sin(fYaw) * fOut, fHeight, GameMath::Cos(fYaw) * fOut);
				const float fSun = GameMath::Max(vOut.Dot(vSun), 0.0f);
				this->pRaster->SetPoint(&Lines[iLine & 1][iColumn], vCenter + vOut * 9.0f, (float)iColumn / 3.0f, (float)iLine / (float)iUp,
					this->pTheme->Ambient.fRed + this->pTheme->Sun.fRed * fSun, this->pTheme->Ambient.fGreen + this->pTheme->Sun.fGreen * fSun,
					this->pTheme->Ambient.fBlue + this->pTheme->Sun.fBlue * fSun);
				if(iLine && iColumn)
				{
					const RASTERPOINT *pLast = Lines[1 - (iLine & 1)];
					const RASTERPOINT *pNow = Lines[iLine & 1];
					this->pRaster->Quad(&pLast[iColumn - 1], &pLast[iColumn], &pNow[iColumn], &pNow[iColumn - 1], this->Picture(TEXTURE_BALLOON), RASTER_SOLID);
				}
			}
		}
		this->pRaster->Sprite(vCenter - Vector3(0.0f, 14.5f, 0.0f), 2.6f, 2.2f, this->Picture(TEXTURE_CONCRETE), RASTER_SOLID, 0.5f, 0.35f, 0.22f);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//pAxes are the right, up and front of the model in the world. Two times: the colors with their light, and what the paint reflects.
void RacerScene::DrawModel(const CarModel *pModel, const Vector3 *pAxes, const Vector3 &vPlace, const RacerCar *pCar, const LIGHTCOLOR &Sky,
	const LIGHTCOLOR &Sun)
{
	const Vector3 vFrom = this->pCamera->vPlace - vPlace;
	const Vector3 vCamera(vFrom.Dot(pAxes[0]), vFrom.Dot(pAxes[1]), vFrom.Dot(pAxes[2]));	//As the model sees it.
	const Vector3 vSun = this->Road.SunDirection();
	const bool bShine = !this->pCamera->bSimple && vFrom.Length() < 90.0f;
	float fLights[MODEL_MAX_CORNERS];
	float fSuns[MODEL_MAX_CORNERS];
	for(int iCorner = 0; iCorner < pModel->iCorners; iCorner++)
	{
		const MODELCORNER *pCorner = &pModel->Corners[iCorner];
		const Vector3 vAt = vPlace + pAxes[0] * pCorner->vPlace.fX + pAxes[1] * pCorner->vPlace.fY + pAxes[2] * pCorner->vPlace.fZ;
		const Vector3 vNormal = pAxes[0] * pCorner->vNormal.fX + pAxes[1] * pCorner->vNormal.fY + pAxes[2] * pCorner->vNormal.fZ;
		fLights[iCorner] = 0.62f + 0.38f * vNormal.fY;
		fSuns[iCorner] = GameMath::Max(vNormal.Dot(vSun), 0.0f);
		float fU = 0.5f, fV = 0.5f;
		if(bShine)
		{
			//Where the look goes after the paint, as a place in the round picture of the sky.
			const Vector3 vLook = (vAt - this->pCamera->vPlace).Normalized();
			const float fAcross = vLook.Dot(vNormal);
			const Vector3 vMirror = vLook - vNormal * (2.0f * fAcross);
			const float fScale = 0.5f / (1.0f + GameMath::Max(vMirror.fY, 0.0f));
			fU = 0.5f + vMirror.fX * fScale * 0.98f;
			fV = 0.5f + vMirror.fZ * fScale * 0.98f;
			const float fFlat = 1.0f - GameMath::Min(GameMath::Abs(fAcross), 1.0f);
			this->fShine[iCorner] = (0.20f + 0.80f * fFlat * fFlat * fFlat) * ((vMirror.fY < 0.0f) ? 0.35f : 1.0f);
		}
		this->pRaster->SetPoint(&this->ModelPoints[iCorner], vAt, fU, fV, 1.0f, 1.0f, 1.0f);
	}

	const uint uPaint = gPaints[pCar->iPaint].uPaint;
	const uint uStripe = gPaints[pCar->iPaint].uStripe;
	const uint uParts[PART_COUNT] = { uPaint, uStripe, RGB(22, 26, 34), RGB(22, 22, 24), RGB(236, 236, 226), RGB(150, 16, 16), RGB(176, 178, 184), RGB(30, 30, 32) };
	static const float gShines[PART_COUNT] = { 0.62f, 0.62f, 0.95f, 0.06f, 0.8f, 0.5f, 0.45f, 0.0f };
	const bool bBrakes = pCar->fBrake > 0.1f;
	for(int iSide = 0; iSide < pModel->iSides; iSide++)
	{
		const MODELSIDE *pSide = &pModel->Sides[iSide];
		if(pSide->vNormal.Dot(vCamera - pModel->Corners[pSide->iCorners[0]].vPlace) <= 0.0f)
		{
			continue;	//It faces away.
		}
		const uint uColor = uParts[pSide->iPart];
		const float fRed = (float)(int)((uColor >> 16) & 255) / 255.0f;
		const float fGreen = (float)(int)((uColor >> 8) & 255) / 255.0f;
		const float fBlue = (float)(int)(uColor & 255) / 255.0f;
		const bool bLit = (pSide->iPart == PART_HEADLIGHT && this->pTheme->bNight) || (pSide->iPart == PART_TAILLIGHT && (bBrakes || this->pTheme->bNight));
		const float fOwn = !bLit ? 0.0f : (pSide->iPart == PART_HEADLIGHT) ? 2.0f : bBrakes ? 2.6f : 1.0f;
		RASTERPOINT Corners[3];
		for(int iAt = 0; iAt < 3; iAt++)
		{
			const int iCorner = pSide->iCorners[iAt];
			Corners[iAt] = this->ModelPoints[iCorner];
			Corners[iAt].fLight[2] = fRed * (Sky.fRed * fLights[iCorner] + Sun.fRed * fSuns[iCorner] + fOwn);
			Corners[iAt].fLight[1] = fGreen * (Sky.fGreen * fLights[iCorner] + Sun.fGreen * fSuns[iCorner] + fOwn);
			Corners[iAt].fLight[0] = fBlue * (Sky.fBlue * fLights[iCorner] + Sun.fBlue * fSuns[iCorner] + fOwn);
		}
		this->pRaster->Triangle(&Corners[0], &Corners[1], &Corners[2], this->Picture(TEXTURE_WHITE), RASTER_SOLID);
		if(bShine && gShines[pSide->iPart] > 0.0f)
		{
			const float fBright = gShines[pSide->iPart] * GameMath::Min(Sky.fGreen + Sun.fGreen + 0.15f, 1.0f);
			for(int iAt = 0; iAt < 3; iAt++)
			{
				const float fPower = this->fShine[pSide->iCorners[iAt]] * fBright;
				Corners[iAt].fLight[0] = Corners[iAt].fLight[1] = Corners[iAt].fLight[2] = fPower;
			}
			this->pRaster->Triangle(&Corners[0], &Corners[1], &Corners[2], this->Picture(TEXTURE_MIRROR), RASTER_ADD, 1.0002f);
		}
	}
}

void RacerScene::DrawCar(const RacerCar *pCar)
{
	if((pCar->vPlace - this->pCamera->vPlace).Length() > this->pCamera->fFar * 0.8f || !this->pRaster->IsVisible(pCar->vPlace, 3.0f))
	{
		return;
	}
	//The light of the road under it.
	const TRACKPOINT *pPoint = this->Road.Point(pCar->Where.iPoint);
	const LIGHTCOLOR &Ground = pPoint->Light[GameMath::Clamp(5 + GameMath::Round(pCar->Where.fAcross / pPoint->fWidth * 2.0f), 3, 7)];
	LIGHTCOLOR Sky = this->pTheme->Ambient;
	LIGHTCOLOR Sun = this->pTheme->Sun;
	if(pPoint->bTunnel || this->pTheme->bNight)
	{
		Sky.fRed = Ground.fRed * 0.9f; Sky.fGreen = Ground.fGreen * 0.9f; Sky.fBlue = Ground.fBlue * 0.9f;
		Sun.fRed *= pPoint->bTunnel ? 0.0f : 1.0f; Sun.fGreen *= pPoint->bTunnel ? 0.0f : 1.0f; Sun.fBlue *= pPoint->bTunnel ? 0.0f : 1.0f;
		if(this->iHeadlights && (pCar->ToWorld(Vector3(0.0f, 0.0f, 2.0f)) - this->vHeadlights[0]).Length() > 1.0f)
		{
			this->AddHeadlights(pCar->vPlace, &Sky.fRed, &Sky.fGreen, &Sky.fBlue);
		}
	}
	else if(Ground.fRed < this->pTheme->Ambient.fRed * 1.15f)
	{
		Sun.fRed = Sun.fGreen = Sun.fBlue = 0.0f;	//In the shadow of a hill.
	}

	Vector3 vAxes[3] = { pCar->Turned(Vector3(1.0f, 0.0f, 0.0f)), pCar->vUp, pCar->Turned(Vector3(0.0f, 0.0f, 1.0f)) };
	for(int iWheel = 0; iWheel < 4; iWheel++)
	{
		const bool bRight = iWheel & 1;
		const bool bFront = iWheel < 2;
		const float fTurn = bFront ? pCar->fSteer * 0.42f : 0.0f;
		const float fSin = GameMath::Sin(fTurn), fCos = GameMath::Cos(fTurn);
		const Vector3 vSide = vAxes[0] * fCos - vAxes[2] * fSin;
		const Vector3 vAhead = vAxes[2] * fCos + vAxes[0] * fSin;
		const float fSpinSin = GameMath::Sin(pCar->fSpin), fSpinCos = GameMath::Cos(pCar->fSpin);
		const Vector3 vWheel[3] = { vSide * (bRight ? 1.0f : -1.0f), vAxes[1] * fSpinCos + vAhead * fSpinSin, vAhead * fSpinCos - vAxes[1] * fSpinSin };
		this->DrawModel(&this->Wheel, vWheel, pCar->ToWorld(Vector3(bRight ? WHEEL_SIDE : -WHEEL_SIDE, WHEEL_RADIUS, bFront ? WHEEL_FRONT : -WHEEL_REAR)), pCar, Sky, Sun);
	}

	//The body leans on its springs.
	const Vector3 vRight = (vAxes[0] + vAxes[1] * pCar->fLean).Normalized();
	const Vector3 vAhead = (vAxes[2] - vAxes[1] * pCar->fDive).Normalized();
	const Vector3 vBody[3] = { vRight, vAhead.Cross(vRight).Normalized(), vAhead };
	this->DrawModel(&this->Body, vBody, pCar->vPlace, pCar, Sky, Sun);

	const float fRed = (pCar->fBrake > 0.1f) ? 1.6f : this->pTheme->bNight ? 0.8f : 0.0f;
	const float fAway = (pCar->vPlace - this->pCamera->vPlace).Length();
	const float fFacing = vAxes[2].Dot((pCar->vPlace - this->pCamera->vPlace) * (1.0f / GameMath::Max(fAway, 0.1f)));
	for(int iSide = -1; iSide <= 1; iSide += 2)
	{
		if(fRed > 0.0f && fFacing > 0.0f)
		{
			this->pRaster->Sprite(pCar->ToWorld(Vector3((float)iSide * 0.62f, 0.73f, -2.32f)), 1.1f + fAway * 0.012f, 0.8f + fAway * 0.012f, this->Picture(TEXTURE_GLOW), RASTER_ADD,
				fRed, fRed * 0.12f, fRed * 0.08f);
		}
		if(this->pTheme->bNight && fFacing < 0.0f)
		{
			const float fPower = -fFacing * 2.2f;
			this->pRaster->Sprite(pCar->ToWorld(Vector3((float)iSide * 0.60f, 0.60f, 2.2f)), 1.5f + fAway * 0.025f, 1.5f + fAway * 0.025f, this->Picture(TEXTURE_GLOW), RASTER_ADD, fPower,
				fPower * 0.95f, fPower * 0.8f);
		}
	}
}

void RacerScene::DrawShadow(const RacerCar *pCar)
{
	if((pCar->vPlace - this->pCamera->vPlace).Length() > 240.0f || !this->pRaster->IsVisible(pCar->vPlace, 4.0f))
	{
		return;
	}
	const Vector3 vSun = this->Road.SunDirection();
	const bool bSun = !this->pTheme->bNight && !this->Road.Point(pCar->Where.iPoint)->bTunnel;
	const float fAside = bSun ? 0.35f : 0.0f;
	const Vector3 vMiddle(pCar->vPlace.fX - vSun.fX * fAside, pCar->Where.fHeight + 0.02f, pCar->vPlace.fZ - vSun.fZ * fAside);
	const Vector3 vRight = pCar->Turned(Vector3(1.28f, 0.0f, 0.0f));
	const Vector3 vAhead = pCar->Turned(Vector3(0.0f, 0.0f, 2.6f));
	const float fAlpha = bSun ? 1.15f : 0.85f;
	RASTERPOINT Corners[4];
	this->pRaster->SetPoint(&Corners[0], vMiddle - vRight - vAhead, 0.01f, 0.01f, 0.0f, 0.0f, 0.0f, fAlpha);
	this->pRaster->SetPoint(&Corners[1], vMiddle + vRight - vAhead, 0.99f, 0.01f, 0.0f, 0.0f, 0.0f, fAlpha);
	this->pRaster->SetPoint(&Corners[2], vMiddle + vRight + vAhead, 0.99f, 0.99f, 0.0f, 0.0f, 0.0f, fAlpha);
	this->pRaster->SetPoint(&Corners[3], vMiddle - vRight + vAhead, 0.01f, 0.99f, 0.0f, 0.0f, 0.0f, fAlpha);
	this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(TEXTURE_SHADOW), RASTER_BLEND, 1.008f);
}

//The marks of the tires, smoke, dust and sparks.
void RacerScene::DrawTraces(const Race *pRace)
{
	for(int iMark = 0; iMark < MAX_MARKS && !this->pCamera->bSimple; iMark++)
	{
		const TIREMARK *pMark = &pRace->Marks[iMark];
		if(pMark->fStrength <= 0.0f || (pMark->vCorners[0] - this->pCamera->vPlace).Length() > 160.0f || !this->pRaster->IsVisible(pMark->vCorners[0], 2.0f))
		{
			continue;
		}
		RASTERPOINT Corners[4];
		for(int iCorner = 0; iCorner < 4; iCorner++)
		{
			this->pRaster->SetPoint(&Corners[iCorner], pMark->vCorners[iCorner], (iCorner == 1 || iCorner == 2) ? 0.98f : 0.02f, (iCorner >= 2) ? 1.0f : 0.0f, 1.0f, 1.0f,
				1.0f, pMark->fStrength);
		}
		this->pRaster->Quad(&Corners[0], &Corners[1], &Corners[2], &Corners[3], this->Picture(TEXTURE_SKID), RASTER_BLEND, 1.005f);
	}
	const LIGHTCOLOR &Light = this->pTheme->Ambient;
	const LIGHTCOLOR &Sun = this->pTheme->Sun;
	for(int iPuff = 0; iPuff < MAX_PUFFS; iPuff++)
	{
		const PUFF *pPuff = &pRace->Puffs[iPuff];
		if(pPuff->fAge >= 1.0f || !this->pRaster->IsVisible(pPuff->vPlace, pPuff->fSize))
		{
			continue;
		}
		const float fLeft = 1.0f - pPuff->fAge;
		if(pPuff->iKind == PUFF_SPARK)
		{
			this->pRaster->Sprite(pPuff->vPlace, 0.16f, 0.16f, this->Picture(TEXTURE_GLOW), RASTER_ADD, 6.0f * fLeft, 4.0f * fLeft, 1.4f * fLeft);
			continue;
		}
		const bool bDust = pPuff->iKind == PUFF_DUST;
		float fRed = Light.fRed + Sun.fRed * 0.55f, fGreen = Light.fGreen + Sun.fGreen * 0.55f, fBlue = Light.fBlue + Sun.fBlue * 0.55f;
		this->AddHeadlights(pPuff->vPlace, &fRed, &fGreen, &fBlue);
		const bool bRed = this->Road.Number() == THEME_CANYON;
		this->pRaster->Sprite(pPuff->vPlace, pPuff->fSize, pPuff->fSize, this->Picture(TEXTURE_SMOKE), RASTER_BLEND, fRed * (bDust ? 0.80f : 0.92f),
			fGreen * (bDust ? (bRed ? 0.56f : 0.70f) : 0.92f), fBlue * (bDust ? (bRed ? 0.40f : 0.48f) : 0.94f), fLeft * (bDust ? 0.55f : 0.42f));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

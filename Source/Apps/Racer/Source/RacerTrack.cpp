////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERTRACK_CPP_
#define _RACER_RACERTRACK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RacerTrack.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "RacerTrack.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GRAVITY			9.81f
#define ROAD_GRIP		15.0f	//Meters per second, every second. What the racing line is made for.
#define ROAD_BRAKES		11.0f

//X, height, Z, and half the width of the road. The start is at the first one.
typedef struct _tag_Course_Point {
	short iX;
	short iHeight;
	short iZ;
	short iWidth;
} COURSEPOINT;

static const COURSEPOINT gLakeside[] = {
	{ -300, 8, -60, 8 }, { -300, 8, 90, 8 }, { -298, 10, 240, 8 }, { -250, 15, 385, 7 }, { -120, 24, 440, 7 }, { 10, 27, 385, 7 }, { 55, 21, 250, 7 },
	{ 160, 14, 175, 7 }, { 310, 10, 225, 7 }, { 430, 8, 160, 7 }, { 430, 6, 10, 7 }, { 310, 9, -65, 7 }, { 190, 13, -45, 7 }, { 95, 17, -130, 7 },
	{ 165, 14, -255, 7 }, { 315, 9, -320, 7 }, { 300, 6, -450, 8 }, { 120, 6, -480, 8 }, { -60, 9, -430, 7 }, { -190, 11, -425, 7 }, { -285, 9, -340, 7 },
	{ -300, 8, -210, 8 } };

static const COURSEPOINT gCanyon[] = {
	{ 0, 12, -450, 8 }, { 180, 14, -445, 8 }, { 350, 22, -400, 7 }, { 455, 34, -275, 7 }, { 425, 48, -120, 7 }, { 290, 44, -55, 7 }, { 245, 34, 70, 7 },
	{ 350, 28, 180, 7 }, { 380, 38, 330, 7 }, { 240, 54, 425, 7 }, { 65, 60, 385, 7 }, { -45, 49, 270, 7 }, { -175, 36, 245, 7 }, { -330, 29, 325, 7 },
	{ -455, 25, 235, 7 }, { -425, 21, 85, 7 }, { -290, 24, 20, 7 }, { -225, 30, -95, 7 }, { -330, 24, -210, 7 }, { -370, 16, -340, 7 }, { -190, 12, -440, 8 } };

static const COURSEPOINT gCity[] = {
	{ -400, 6, -200, 8 }, { -400, 6, -60, 8 }, { -400, 6, 90, 8 }, { -360, 9, 225, 7 }, { -235, 15, 270, 7 }, { -105, 16, 235, 7 }, { -40, 11, 120, 7 },
	{ 65, 7, 55, 7 }, { 185, 6, 115, 7 }, { 255, 6, 245, 7 }, { 395, 6, 290, 7 }, { 485, 6, 180, 7 }, { 465, 10, 5, 7 }, { 355, 16, -80, 7 },
	{ 235, 16, -90, 7 }, { 175, 10, -190, 7 }, { 240, 6, -305, 7 }, { 195, 6, -425, 7 }, { 20, 6, -450, 7 }, { -115, 6, -395, 7 }, { -225, 6, -430, 7 },
	{ -350, 6, -440, 7 }, { -400, 6, -340, 8 } };

typedef struct _tag_Course {
	const COURSEPOINT *pPoints;
	int iPoints;
	float fTunnelFrom;			//As parts of the length. From 0 for none.
	float fTunnelTo;
	float fWater;
} COURSE;

static const COURSE gCourses[TRACK_COUNT] = {
	{ gLakeside, sizeof(gLakeside) / sizeof(COURSEPOINT), 0.700f, 0.775f, 3.0f },
	{ gCanyon, sizeof(gCanyon) / sizeof(COURSEPOINT), 0.400f, 0.470f, -1000.0f },
	{ gCity, sizeof(gCity) / sizeof(COURSEPOINT), 0.255f, 0.345f, -1000.0f }
};

//How far each corner of a piece of road is from the edge of the road, and the middle ones as a part of its width.
static const float gOutside[3] = { 9.5f, TRACK_VERGE, 1.2f };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RacerTrack::RacerTrack(void)
{
	this->iTrack = 0;
	this->iPoints = 0;
	this->fPiece = TRACK_PIECE;
	this->fWater = -1000.0f;
	this->iTrees = this->iQuads = this->iLamps = 0;
	const int iCorners = (GROUND_CELLS + 1) * (GROUND_CELLS + 1);
	this->pPoints = (TRACKPOINT *)malloc(TRACK_MAX_POINTS * sizeof(TRACKPOINT));
	this->pTrees = (TREE *)malloc(MAX_TREES * sizeof(TREE));
	this->pQuads = (WALLQUAD *)malloc(MAX_QUADS * sizeof(WALLQUAD));
	this->pHeights = (float *)malloc(iCorners * sizeof(float));
	this->pLights = (LIGHTCOLOR *)malloc(iCorners * sizeof(LIGHTCOLOR));
	this->pRock = (byte *)malloc(GROUND_CELLS * GROUND_CELLS);
}

RacerTrack::~RacerTrack(void)
{
	free(this->pPoints);
	free(this->pTrees);
	free(this->pQuads);
	free(this->pHeights);
	free(this->pLights);
	free(this->pRock);
}

bool RacerTrack::Create(int iTrack)
{
	if(!this->pPoints || !this->pTrees || !this->pQuads || !this->pHeights || !this->pLights || !this->pRock)
	{
		return false;
	}
	const THEME *pTheme = RacerArt::Theme(iTrack);
	this->iTrack = iTrack;
	this->iTrees = this->iQuads = this->iLamps = 0;
	this->fWater = gCourses[iTrack].fWater;
	this->Chance.SetSeed(1000 + iTrack);
	this->vSun = Vector3(GameMath::Sin(pTheme->fSunYaw) * GameMath::Cos(pTheme->fSunPitch), GameMath::Sin(pTheme->fSunPitch),
		GameMath::Cos(pTheme->fSunYaw) * GameMath::Cos(pTheme->fSunPitch));
	this->MakeLine();
	this->MakeRacingLine();
	this->MakeGround();
	if(pTheme->bNight)
	{
		this->MakeLamps();
	}
	this->MakeRoad();
	this->MakeRails();
	const COURSE *pCourse = &gCourses[iTrack];
	this->MakeTunnel((int)(pCourse->fTunnelFrom * (float)this->iPoints), (int)(pCourse->fTunnelTo * (float)this->iPoints));
	this->MakeStart();
	if(iTrack == THEME_CITY)
	{
		this->MakeCity();
	}
	this->MakeTrees();
	for(int iBalloon = 0; iBalloon < MAX_BALLOONS; iBalloon++)
	{
		const float fAngle = (float)iBalloon * 1.35f + 0.4f;
		this->vBalloons[iBalloon] = Vector3(GameMath::Sin(fAngle) * 330.0f, 110.0f + (float)(iBalloon * 37 % 50), GameMath::Cos(fAngle) * 330.0f);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A smooth line through four numbers, from the second to the third one.
static float Curve(float fA, float fB, float fC, float fD, float fPart)
{
	return fB + 0.5f * fPart * (fC - fA + fPart * (2.0f * fA - 5.0f * fB + 4.0f * fC - fD + fPart * (3.0f * (fB - fC) + fD - fA)));
}

static Vector3 CoursePlace(const COURSE *pCourse, int iPoint, float fPart, float *pWidth)
{
	const COURSEPOINT *p[4];
	for(int iNear = 0; iNear < 4; iNear++)
	{
		p[iNear] = &pCourse->pPoints[(iPoint + iNear - 1 + pCourse->iPoints) % pCourse->iPoints];
	}
	*pWidth = Curve(p[0]->iWidth, p[1]->iWidth, p[2]->iWidth, p[3]->iWidth, fPart);
	return Vector3(Curve(p[0]->iX, p[1]->iX, p[2]->iX, p[3]->iX, fPart), Curve(p[0]->iHeight, p[1]->iHeight, p[2]->iHeight, p[3]->iHeight, fPart),
		Curve(p[0]->iZ, p[1]->iZ, p[2]->iZ, p[3]->iZ, fPart));
}

//The points of the road, all at the same distance from each other.
void RacerTrack::MakeLine(void)
{
	const COURSE *pCourse = &gCourses[this->iTrack];
	const int iFine = 200;			//Steps between two points of the course.
	float fWidth;
	float fLength = 0.0f;
	Vector3 vLast = CoursePlace(pCourse, 0, 0.0f, &fWidth);
	for(int iStep = 1; iStep <= pCourse->iPoints * iFine; iStep++)
	{
		const Vector3 vNext = CoursePlace(pCourse, iStep / iFine, (float)(iStep % iFine) / (float)iFine, &fWidth);
		fLength += (vNext - vLast).Length();
		vLast = vNext;
	}
	this->iPoints = GameMath::Min((int)(fLength / TRACK_PIECE), TRACK_MAX_POINTS);
	this->fPiece = fLength / (float)this->iPoints;

	float fDone = 0.0f;
	int iPoint = 0;
	vLast = CoursePlace(pCourse, 0, 0.0f, &fWidth);
	for(int iStep = 0; iStep <= pCourse->iPoints * iFine && iPoint < this->iPoints; iStep++)
	{
		const Vector3 vNext = CoursePlace(pCourse, iStep / iFine, (float)(iStep % iFine) / (float)iFine, &fWidth);
		fDone += (vNext - vLast).Length();
		vLast = vNext;
		if(fDone >= (float)iPoint * this->fPiece)
		{
			this->pPoints[iPoint].vPlace = vNext;
			this->pPoints[iPoint].fWidth = fWidth;
			iPoint++;
		}
	}
	this->iPoints = iPoint;

	for(iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		TRACKPOINT *pPoint = &this->pPoints[iPoint];
		pPoint->vForward = (this->Point(iPoint + 1)->vPlace - this->Point(iPoint - 1)->vPlace).Normalized();
		pPoint->fYaw = GameMath::Atan2(pPoint->vForward.fX, pPoint->vForward.fZ);
	}
	const int iFrom = (int)(pCourse->fTunnelFrom * (float)this->iPoints);
	const int iTo = (int)(pCourse->fTunnelTo * (float)this->iPoints);
	for(iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		TRACKPOINT *pPoint = &this->pPoints[iPoint];
		const float fTurn = GameMath::WrapAngle(this->Point(iPoint + 3)->fYaw - this->Point(iPoint - 3)->fYaw);
		pPoint->fCurve = fTurn / (6.0f * this->fPiece);
		pPoint->bTunnel = iPoint >= iFrom && iPoint < iTo;
		pPoint->bKerb = GameMath::Abs(pPoint->fCurve) > 0.0055f;
		pPoint->fLimit = pPoint->fWidth + (pPoint->bTunnel ? 0.6f : TRACK_VERGE - 1.2f);
	}
	for(iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		//Curves lean to the inside, and the lean starts and ends slowly.
		float fLean = 0.0f;
		for(int iNear = -6; iNear <= 6; iNear++)
		{
			fLean += this->Point(iPoint + iNear)->fCurve / 13.0f;
		}
		fLean = GameMath::Clamp(fLean * 6.0f, -0.10f, 0.10f);
		TRACKPOINT *pPoint = &this->pPoints[iPoint];
		const Vector3 vFlat = Vector3(pPoint->vForward.fZ, 0.0f, -pPoint->vForward.fX).Normalized();
		pPoint->vRight = (vFlat + Vector3(0.0f, -fLean, 0.0f)).Normalized();
		pPoint->vUp = pPoint->vForward.Cross(pPoint->vRight).Normalized();
		if(pPoint->vUp.fY < 0.0f)
		{
			pPoint->vUp = pPoint->vUp * -1.0f;
		}
	}
}

//Pulls a rubber band around the track tight: each point goes to the middle between the two next to it, as far as the road allows. That
//	cuts the curves. Then the speed for each point, from the last one back: one has to brake before a curve.
void RacerTrack::MakeRacingLine(void)
{
	for(int iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		this->pPoints[iPoint].fLine = 0.0f;
	}
	for(int iRound = 0; iRound < 420; iRound++)
	{
		const int iFar = (iRound < 200) ? 6 : (iRound < 340) ? 3 : 1;
		for(int iPoint = 0; iPoint < this->iPoints; iPoint++)
		{
			const TRACKPOINT *pBefore = this->Point(iPoint - iFar);
			const TRACKPOINT *pAfter = this->Point(iPoint + iFar);
			TRACKPOINT *pPoint = &this->pPoints[iPoint];
			const Vector3 vMiddle = (pBefore->vPlace + pBefore->vRight * pBefore->fLine + pAfter->vPlace + pAfter->vRight * pAfter->fLine) * 0.5f;
			const float fRoom = pPoint->fWidth - 1.4f;
			pPoint->fLine = GameMath::Clamp((vMiddle - pPoint->vPlace).Dot(pPoint->vRight), -fRoom, fRoom);
		}
	}
	for(int iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		const TRACKPOINT *p[3] = { this->Point(iPoint - 4), this->Point(iPoint), this->Point(iPoint + 4) };
		Vector3 v[3];
		for(int iNear = 0; iNear < 3; iNear++)
		{
			v[iNear] = p[iNear]->vPlace + p[iNear]->vRight * p[iNear]->fLine;
		}
		const Vector3 vIn = v[1] - v[0];
		const Vector3 vOut = v[2] - v[1];
		const float fTurn = GameMath::WrapAngle(GameMath::Atan2(vOut.fX, vOut.fZ) - GameMath::Atan2(vIn.fX, vIn.fZ));
		const float fCurve = GameMath::Max(GameMath::Abs(fTurn) / ((vIn.Length() + vOut.Length()) * 0.5f), 0.0005f);
		this->pPoints[iPoint].fSpeed = GameMath::Min(GameMath::Sqrt(ROAD_GRIP / fCurve), 95.0f);
	}
	for(int iPoint = this->iPoints * 2; iPoint > 0; iPoint--)
	{
		TRACKPOINT *pPoint = &this->pPoints[iPoint % this->iPoints];
		const float fNext = this->Point(iPoint + 1)->fSpeed;
		pPoint->fSpeed = GameMath::Min(pPoint->fSpeed, GameMath::Sqrt(fNext * fNext + 2.0f * ROAD_BRAKES * this->fPiece));
	}
}

void RacerTrack::Locate(float fX, float fZ, int iNear, TRACKPLACE *pOut) const
{
	int iBest = 0;
	float fBest = 1.0e12f;
	const int iCount = (iNear < 0) ? this->iPoints : 25;
	for(int iStep = 0; iStep < iCount; iStep++)
	{
		const int iPoint = (iNear < 0) ? iStep : (iNear + iStep - 12 + this->iPoints) % this->iPoints;
		const float fFromX = fX - this->pPoints[iPoint].vPlace.fX;
		const float fFromZ = fZ - this->pPoints[iPoint].vPlace.fZ;
		const float fDistance = fFromX * fFromX + fFromZ * fFromZ;
		if(fDistance < fBest)
		{
			fBest = fDistance;
			iBest = iPoint;
		}
	}
	const TRACKPOINT *pPoint = this->Point(iBest);
	float fAhead = (fX - pPoint->vPlace.fX) * pPoint->vForward.fX + (fZ - pPoint->vPlace.fZ) * pPoint->vForward.fZ;
	if(fAhead < 0.0f)
	{
		iBest = (iBest + this->iPoints - 1) % this->iPoints;
		pPoint = this->Point(iBest);
		fAhead = (fX - pPoint->vPlace.fX) * pPoint->vForward.fX + (fZ - pPoint->vPlace.fZ) * pPoint->vForward.fZ;
	}
	const TRACKPOINT *pNext = this->Point(iBest + 1);
	const float fPart = GameMath::Clamp(fAhead / this->fPiece, 0.0f, 1.0f);
	const Vector3 vMiddle = pPoint->vPlace + (pNext->vPlace - pPoint->vPlace) * fPart;
	const Vector3 vRight = pPoint->vRight + (pNext->vRight - pPoint->vRight) * fPart;
	const float fFlat = vRight.fX * vRight.fX + vRight.fZ * vRight.fZ;
	pOut->iPoint = iBest;
	pOut->fPart = fPart;
	pOut->fAcross = ((fX - vMiddle.fX) * vRight.fX + (fZ - vMiddle.fZ) * vRight.fZ) / fFlat;
	pOut->fHeight = vMiddle.fY + vRight.fY * pOut->fAcross;
	pOut->vUp = (pPoint->vUp + (pNext->vUp - pPoint->vUp) * fPart).Normalized();
}

Vector3 RacerTrack::At(float fDistance, float fAcross) const
{
	const float fPoint = fDistance / this->fPiece;
	const int iPoint = GameMath::Floor(fPoint);
	const float fPart = fPoint - (float)iPoint;
	const TRACKPOINT *pPoint = this->Point(((iPoint % this->iPoints) + this->iPoints) % this->iPoints);
	const TRACKPOINT *pNext = this->Point(((iPoint + 1) % this->iPoints + this->iPoints) % this->iPoints);
	return (pPoint->vPlace + pPoint->vRight * fAcross) * (1.0f - fPart) + (pNext->vPlace + pNext->vRight * fAcross) * fPart;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The landscape.

static float SmoothStep(float fFrom, float fTo, float fValue)
{
	const float fPart = GameMath::Clamp((fValue - fFrom) / (fTo - fFrom), 0.0f, 1.0f);
	return fPart * fPart * (3.0f - 2.0f * fPart);
}

//Without the road.
float RacerTrack::NaturalHeight(float fX, float fZ) const
{
	const float fEdge = SmoothStep(560.0f, 840.0f, GameMath::Max(GameMath::Abs(fX), GameMath::Abs(fZ)));
	const float fHills = RacerArt::Clouds(fX / 260.0f + 40.0f, fZ / 260.0f + 40.0f, 5, 0, 200 + (uint)this->iTrack);
	if(this->iTrack == THEME_CANYON)
	{
		//Steps of rock: flat on top, and steep between them.
		const float fRaw = GameMath::Max(fHills * 2.0f + 0.62f + fEdge * 0.7f, 0.0f) * 4.2f;
		const float fStep = (float)(int)fRaw;
		return 10.0f + (fStep + SmoothStep(0.55f, 0.95f, fRaw - fStep)) * 19.0f + fHills * 8.0f;
	}
	if(this->iTrack == THEME_CITY)
	{
		return 5.0f + fHills * 3.0f + fEdge * (30.0f + fHills * 40.0f);
	}
	//The lake is in the middle.
	const float fLakeX = (fX + 110.0f) / 135.0f;
	const float fLakeZ = (fZ - 60.0f) / 190.0f;
	const float fLake = 1.0f - SmoothStep(0.55f, 1.35f, GameMath::Sqrt(fLakeX * fLakeX + fLakeZ * fLakeZ) + fHills * 0.5f);
	const float fLand = 15.0f + fHills * 46.0f + fEdge * (60.0f + fHills * 60.0f);
	return fLand * (1.0f - fLake) - 6.0f * fLake;
}

void RacerTrack::MakeGround(void)
{
	const THEME *pTheme = this->Look();
	const int iSide = GROUND_CELLS + 1;
	//How fast the ground goes from the road to what it would be without one.
	const float fBlend = (this->iTrack == THEME_CANYON) ? 34.0f : 75.0f;
	for(int iZ = 0; iZ < iSide; iZ++)
	{
		for(int iX = 0; iX < iSide; iX++)
		{
			const float fX = GroundPlace(iX);
			const float fZ = GroundPlace(iZ);
			TRACKPLACE Place;
			this->Locate(fX, fZ, -1, &Place);
			const TRACKPOINT *pPoint = this->Point(Place.iPoint);
			const float fFromX = fX - pPoint->vPlace.fX;
			const float fFromZ = fZ - pPoint->vPlace.fZ;
			const float fAway = GameMath::Sqrt(fFromX * fFromX + fFromZ * fFromZ) - pPoint->fWidth;
			const float fAcross = GameMath::Clamp(Place.fAcross, -pPoint->fWidth - 9.0f, pPoint->fWidth + 9.0f);
			const float fRoad = pPoint->vPlace.fY + (this->Point(Place.iPoint + 1)->vPlace.fY - pPoint->vPlace.fY) * Place.fPart
				+ pPoint->vRight.fY * fAcross - 1.0f;
			const float fPart = SmoothStep(21.0f, 21.0f + fBlend, fAway);
			this->pHeights[iZ * iSide + iX] = fRoad + (this->NaturalHeight(fX, fZ) - fRoad) * fPart;
		}
	}
	for(int iZ = 0; iZ < iSide; iZ++)
	{
		for(int iX = 0; iX < iSide; iX++)
		{
			const int iLeft = GameMath::Max(iX - 1, 0), iRight = GameMath::Min(iX + 1, GROUND_CELLS);
			const int iBack = GameMath::Max(iZ - 1, 0), iFront = GameMath::Min(iZ + 1, GROUND_CELLS);
			const Vector3 vNormal = Vector3((this->GroundHeight(iLeft, iZ) - this->GroundHeight(iRight, iZ)) / ((float)(iRight - iLeft) * GROUND_CELL), 1.0f,
				(this->GroundHeight(iX, iBack) - this->GroundHeight(iX, iFront)) / ((float)(iFront - iBack) * GROUND_CELL)).Normalized();
			const Vector3 vPlace(GroundPlace(iX), this->GroundHeight(iX, iZ) + 0.5f, GroundPlace(iZ));
			LIGHTCOLOR Light = this->LightOn(vNormal, this->IsInShadow(vPlace));
			//Large patches that are lighter or darker, so that the texture does not look the same everywhere.
			const float fPatch = 1.0f + RacerArt::Clouds(vPlace.fX / 90.0f, vPlace.fZ / 90.0f, 3, 0, 300) * 0.42f;
			Light.fRed *= fPatch;
			Light.fGreen *= fPatch * ((pTheme->bNight || this->iTrack == THEME_CANYON) ? 1.0f : 1.0f + RacerArt::Noise(vPlace.fX / 60.0f, vPlace.fZ / 60.0f, 0, 301) * 0.08f);
			Light.fBlue *= fPatch;
			this->pLights[iZ * iSide + iX] = Light;
		}
	}
	for(int iZ = 0; iZ < GROUND_CELLS; iZ++)
	{
		for(int iX = 0; iX < GROUND_CELLS; iX++)
		{
			const float fA = this->GroundHeight(iX, iZ), fB = this->GroundHeight(iX + 1, iZ);
			const float fC = this->GroundHeight(iX, iZ + 1), fD = this->GroundHeight(iX + 1, iZ + 1);
			const float fMost = GameMath::Max(GameMath::Max(fA, fB), GameMath::Max(fC, fD));
			const float fLeast = GameMath::Min(GameMath::Min(fA, fB), GameMath::Min(fC, fD));
			this->pRock[iZ * GROUND_CELLS + iX] = fMost - fLeast > ((this->iTrack == THEME_CANYON) ? 5.5f : 10.0f);
		}
	}
}

float RacerTrack::GroundAt(float fX, float fZ) const
{
	const float fCellX = GameMath::Clamp(fX / GROUND_CELL + (float)GROUND_CELLS * 0.5f, 0.0f, (float)GROUND_CELLS - 0.01f);
	const float fCellZ = GameMath::Clamp(fZ / GROUND_CELL + (float)GROUND_CELLS * 0.5f, 0.0f, (float)GROUND_CELLS - 0.01f);
	const int iX = (int)fCellX;
	const int iZ = (int)fCellZ;
	const float fPartX = fCellX - (float)iX;
	const float fPartZ = fCellZ - (float)iZ;
	return (this->GroundHeight(iX, iZ) * (1.0f - fPartX) + this->GroundHeight(iX + 1, iZ) * fPartX) * (1.0f - fPartZ)
		+ (this->GroundHeight(iX, iZ + 1) * (1.0f - fPartX) + this->GroundHeight(iX + 1, iZ + 1) * fPartX) * fPartZ;
}

//Walks towards the sun, until it hits a hill.
bool RacerTrack::IsInShadow(const Vector3 &vPlace) const
{
	for(int iStep = 1; iStep < 22; iStep++)
	{
		const Vector3 vAt = vPlace + this->vSun * ((float)iStep * GROUND_CELL * (1.0f + (float)iStep * 0.06f));
		if(this->GroundAt(vAt.fX, vAt.fZ) > vAt.fY)
		{
			return true;
		}
	}
	return false;
}

LIGHTCOLOR RacerTrack::LightOn(const Vector3 &vNormal, bool bShadow) const
{
	const THEME *pTheme = this->Look();
	const float fSun = bShadow ? 0.0f : GameMath::Max(vNormal.Dot(this->vSun), 0.0f);
	//More light from above, where the sky is.
	const float fSky = 0.75f + 0.25f * vNormal.fY;
	LIGHTCOLOR Light;
	Light.fRed = pTheme->Ambient.fRed * fSky + pTheme->Sun.fRed * fSun;
	Light.fGreen = pTheme->Ambient.fGreen * fSky + pTheme->Sun.fGreen * fSun;
	Light.fBlue = pTheme->Ambient.fBlue * fSky + pTheme->Sun.fBlue * fSun;
	return Light;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What stands on it.

WALLQUAD *RacerTrack::AddQuad(const Vector3 &vA, const Vector3 &vB, const Vector3 &vC, const Vector3 &vD, float fU, float fV, int iTexture,
	const LIGHTCOLOR &Light)
{
	WALLQUAD *pQuad = &this->pQuads[this->iQuads];
	this->iQuads += (this->iQuads < MAX_QUADS - 1) ? 1 : 0;
	pQuad->vCorners[0] = vA; pQuad->vCorners[1] = vB; pQuad->vCorners[2] = vC; pQuad->vCorners[3] = vD;
	pQuad->fU[0] = pQuad->fU[3] = 0.0f;
	pQuad->fU[1] = pQuad->fU[2] = fU;
	pQuad->fV[0] = pQuad->fV[1] = 0.0f;
	pQuad->fV[2] = pQuad->fV[3] = fV;
	pQuad->Light = Light;
	pQuad->iTexture = iTexture;
	pQuad->bHoles = false;
	pQuad->vCenter = (vA + vB + vC + vD) * 0.25f;
	pQuad->fRadius = GameMath::Max((vA - pQuad->vCenter).Length(), (vB - pQuad->vCenter).Length());
	return pQuad;
}

//vRight and vForward go from the middle to the sides. fU and fV are meters for one texture.
void RacerTrack::AddBox(const Vector3 &vBottom, const Vector3 &vRight, const Vector3 &vForward, float fHeight, float fU, float fV, int iTexture, int iRoof)
{
	const Vector3 vUp(0.0f, fHeight, 0.0f);
	Vector3 vCorners[4] = { vBottom - vRight - vForward, vBottom + vRight - vForward, vBottom + vRight + vForward, vBottom - vRight + vForward };
	for(int iSide = 0; iSide < 4; iSide++)
	{
		const Vector3 vFrom = vCorners[iSide];
		const Vector3 vTo = vCorners[(iSide + 1) % 4];
		const Vector3 vAlong = vTo - vFrom;
		const LIGHTCOLOR Light = this->LightOn(Vector3(vAlong.fZ, 0.0f, -vAlong.fX).Normalized(), false);
		LIGHTCOLOR Own = Light;
		if(iTexture == TEXTURE_TOWER || iTexture == TEXTURE_OFFICE)
		{
			Own.fRed = Own.fGreen = Own.fBlue = (iSide & 1) ? 0.95f : 0.72f;	//The light is behind the windows.
		}
		this->AddQuad(vFrom + vUp, vTo + vUp, vTo, vFrom, (float)GameMath::Max(GameMath::Round(vAlong.Length() / fU), 1), fHeight / fV, iTexture, Own);
	}
	this->AddQuad(vCorners[0] + vUp, vCorners[1] + vUp, vCorners[2] + vUp, vCorners[3] + vUp, 2.0f, 2.0f, iRoof, this->LightOn(Vector3(0.0f, 1.0f, 0.0f), false));
}

//The lamps of the city, at both sides in turns.
void RacerTrack::MakeLamps(void)
{
	for(int iPoint = 5; iPoint < this->iPoints - 4 && this->iLamps < MAX_LAMPS; iPoint += 9)
	{
		const TRACKPOINT *pPoint = this->Point(iPoint);
		if(pPoint->bTunnel)
		{
			continue;
		}
		const float fSide = (iPoint / 9 & 1) ? 1.0f : -1.0f;
		const Vector3 vFoot = pPoint->vPlace + pPoint->vRight * (fSide * (pPoint->fWidth + TRACK_VERGE + 0.4f));
		const Vector3 vTop = vFoot + Vector3(0.0f, 7.6f, 0.0f);
		const Vector3 vHead = vTop - pPoint->vRight * (fSide * 3.2f) + Vector3(0.0f, 0.5f, 0.0f);
		const LIGHTCOLOR Dark = { 0.22f, 0.23f, 0.28f };
		const Vector3 vThick = pPoint->vRight * 0.09f;
		const Vector3 vAlong = pPoint->vForward * 0.09f;
		this->AddQuad(vTop - vThick, vTop + vThick, vFoot + vThick, vFoot - vThick, 1.0f, 1.0f, TEXTURE_WHITE, Dark);
		this->AddQuad(vTop - vAlong, vTop + vAlong, vFoot + vAlong, vFoot - vAlong, 1.0f, 1.0f, TEXTURE_WHITE, Dark);
		this->AddQuad(vTop, vHead, vHead - Vector3(0.0f, 0.16f, 0.0f), vTop - Vector3(0.0f, 0.2f, 0.0f), 1.0f, 1.0f, TEXTURE_WHITE, Dark);
		this->vLamps[this->iLamps++] = vHead;
	}
}

//Puts the corners of each piece of road where they belong, and finds out how much light there is.
void RacerTrack::MakeRoad(void)
{
	for(int iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		TRACKPOINT *pPoint = &this->pPoints[iPoint];
		for(int iCorner = 0; iCorner < TRACK_ACROSS; iCorner++)
		{
			float fAcross;
			if(iCorner < 3)
			{
				fAcross = -pPoint->fWidth - gOutside[iCorner];
			}
			else if(iCorner > 7)
			{
				fAcross = pPoint->fWidth + gOutside[TRACK_ACROSS - 1 - iCorner];
			}
			else{
				fAcross = pPoint->fWidth * (float)(iCorner - 5) * 0.5f;
			}
			Vector3 vPlace = pPoint->vPlace + pPoint->vRight * fAcross;
			//The edges go into the ground.
			vPlace.fY -= (iCorner == 0 || iCorner == TRACK_ACROSS - 1) ? 2.8f : 0.0f;
			pPoint->vAcross[iCorner] = vPlace;

			LIGHTCOLOR Light = this->LightOn(pPoint->vUp, this->IsInShadow(vPlace + Vector3(0.0f, 2.0f, 0.0f)));
			for(int iLamp = 0; iLamp < this->iLamps; iLamp++)
			{
				const Vector3 vTo = this->vLamps[iLamp] - vPlace;
				const float fDistance = vTo.Dot(vTo);
				if(fDistance < 1600.0f)
				{
					const float fPower = 72.0f / (fDistance + 22.0f);
					Light.fRed += fPower * 1.00f;
					Light.fGreen += fPower * 0.80f;
					Light.fBlue += fPower * 0.52f;
				}
			}
			if(pPoint->bTunnel)
			{
				const float fLamp = ((iPoint % 4) < 2) ? 1.0f : 0.78f;
				Light.fRed = 0.92f * fLamp;
				Light.fGreen = 0.76f * fLamp;
				Light.fBlue = 0.50f * fLamp;
			}
			pPoint->Light[iCorner] = Light;
		}
	}
}

//Rails at both sides, boards with names at the straight parts, and arrows at the outside of sharp curves.
void RacerTrack::MakeRails(void)
{
	const Vector3 vHigh(0.0f, 1.0f, 0.0f);
	for(int iPoint = 0; iPoint < this->iPoints; iPoint++)
	{
		const TRACKPOINT *pPoint = this->Point(iPoint);
		const TRACKPOINT *pNext = this->Point(iPoint + 1);
		if(pPoint->bTunnel)
		{
			continue;
		}
		for(int iSide = 0; iSide < 2; iSide++)
		{
			const int iCorner = iSide ? TRACK_ACROSS - 2 : 1;
			const Vector3 vFrom = pPoint->vAcross[iCorner];
			const Vector3 vTo = pNext->vAcross[iCorner];
			const bool bOutside = iSide ? pPoint->fCurve < 0.0f : pPoint->fCurve > 0.0f;
			LIGHTCOLOR Light = pPoint->Light[iCorner];
			Light.fRed *= 0.9f; Light.fGreen *= 0.9f; Light.fBlue *= 0.9f;
			const int iGroup = (iPoint / 5 + iSide * 2) % 14;
			if(bOutside && GameMath::Abs(pPoint->fCurve) > 0.013f && (iPoint % 4) < 2)
			{
				//The arrows point to where the road goes.
				WALLQUAD *pQuad = this->AddQuad(vFrom + vHigh * 1.9f, vTo + vHigh * 1.9f, vTo + vHigh * 0.2f, vFrom + vHigh * 0.2f, 1.0f, 1.0f, TEXTURE_ARROWS, Light);
				for(int iAt = 0; iAt < 4; iAt++)
				{
					pQuad->fU[iAt] = -pQuad->fU[iAt];
				}
			}
			else if(iGroup < 4 && GameMath::Abs(pPoint->fCurve) < 0.006f)
			{
				//One board is five pieces long. Seen from the road it has to be read from left to right.
				const float fLeft = (float)(iPoint % 5) / 5.0f;
				const float fTop = (float)((iPoint / 70 + iGroup) % 4) / 4.0f;
				WALLQUAD *pQuad = this->AddQuad(vFrom + vHigh * 1.25f, vTo + vHigh * 1.25f, vTo + vHigh * 0.05f, vFrom + vHigh * 0.05f, 0.2f, 0.25f, TEXTURE_ADS, Light);
				for(int iAt = 0; iAt < 4; iAt++)
				{
					const float fU = fLeft + pQuad->fU[iAt];
					pQuad->fU[iAt] = iSide ? 1.0f - fU : fU;
					pQuad->fV[iAt] = fTop + 0.004f + pQuad->fV[iAt] * 0.968f;
				}
			}
			else{
				this->AddQuad(vFrom + vHigh, vTo + vHigh, vTo, vFrom, 1.0f, 1.0f, TEXTURE_RAIL, Light)->bHoles = true;
			}
		}
	}
}

//A tube over the road, with a wall around both ends.
void RacerTrack::MakeTunnel(int iFrom, int iTo)
{
	#define ARCH	9
	if(iFrom <= 0)
	{
		return;
	}
	const LIGHTCOLOR Inside = { 0.95f, 0.82f, 0.60f };
	for(int iPoint = iFrom; iPoint < iTo; iPoint++)
	{
		Vector3 vInner[2][ARCH];
		Vector3 vOuter[2][ARCH];
		for(int iEnd = 0; iEnd < 2; iEnd++)
		{
			const TRACKPOINT *pPoint = this->Point(iPoint + iEnd);
			const float fHalf = pPoint->fWidth + 1.9f;
			for(int iAt = 0; iAt < ARCH; iAt++)
			{
				//Straight up at the sides, then an arch.
				const float fAngle = PI * ((float)iAt - 1.0f) / (float)(ARCH - 3);
				float fX = -GameMath::Cos(fAngle);
				float fY = 3.4f + GameMath::Sin(fAngle) * 3.6f;
				fX = (iAt == 0) ? -1.0f : (iAt == ARCH - 1) ? 1.0f : fX;
				fY = (iAt == 0 || iAt == ARCH - 1) ? -0.5f : fY;
				vInner[iEnd][iAt] = pPoint->vPlace + pPoint->vRight * (fX * fHalf) + Vector3(0.0f, fY, 0.0f);
				vOuter[iEnd][iAt] = pPoint->vPlace + pPoint->vRight * (fX * (fHalf + 2.2f)) + Vector3(0.0f, (fY < 0.0f) ? -4.0f : fY * 1.16f + 0.4f, 0.0f);
			}
		}
		for(int iAt = 0; iAt + 1 < ARCH; iAt++)
		{
			WALLQUAD *pQuad = this->AddQuad(vInner[0][iAt], vInner[0][iAt + 1], vInner[1][iAt + 1], vInner[1][iAt], 1.0f, 0.5f, TEXTURE_TUNNEL, Inside);
			//Across the texture: the sides have more of it.
			static const float gAcross[ARCH] = { 0.0f, 0.18f, 0.27f, 0.36f, 0.5f, 0.64f, 0.73f, 0.82f, 1.0f };
			pQuad->fU[0] = pQuad->fU[3] = gAcross[iAt];
			pQuad->fU[1] = pQuad->fU[2] = gAcross[iAt + 1];
			for(int iCorner = 0; iCorner < 4; iCorner++)
			{
				pQuad->fV[iCorner] = (float)(iPoint % 4) * 0.5f + ((iCorner >= 2) ? 0.5f : 0.0f);
			}
			const Vector3 vSide = vOuter[0][iAt + 1] - vOuter[0][iAt];
			const Vector3 vNormal = this->Point(iPoint)->vForward.Cross(vSide).Normalized();
			this->AddQuad(vOuter[0][iAt], vOuter[0][iAt + 1], vOuter[1][iAt + 1], vOuter[1][iAt], 1.0f, 1.0f, TEXTURE_CONCRETE,
				this->LightOn((vNormal.fY < 0.0f) ? vNormal * -1.0f : vNormal, false));
			if(iPoint == iFrom || iPoint == iTo - 1)
			{
				const int iEnd = (iPoint == iFrom) ? 0 : 1;
				this->AddQuad(vInner[iEnd][iAt], vInner[iEnd][iAt + 1], vOuter[iEnd][iAt + 1], vOuter[iEnd][iAt], 1.0f, 1.0f, TEXTURE_CONCRETE,
					this->LightOn(this->Point(iPoint)->vForward * ((iEnd == 0) ? -1.0f : 1.0f), false));
			}
		}
	}
}

//The line, the bridge over it, and seats for the people.
void RacerTrack::MakeStart(void)
{
	const TRACKPOINT *pPoint = this->Point(0);
	const LIGHTCOLOR Light = this->Look()->bNight ? this->LightOn(Vector3(0.0f, 1.0f, 0.0f), false) : pPoint->Light[5];
	const LIGHTCOLOR Bright = { 1.0f, 1.0f, 1.0f };
	const float fHalf = pPoint->fWidth + TRACK_VERGE + 0.5f;
	const Vector3 vUp(0.0f, 1.0f, 0.0f);
	const Vector3 vAlong = pPoint->vForward;
	const Vector3 vFoot[2] = { pPoint->vPlace - pPoint->vRight * fHalf, pPoint->vPlace + pPoint->vRight * fHalf };
	for(int iSide = 0; iSide < 2; iSide++)
	{
		this->AddBox(vFoot[iSide] - vUp, pPoint->vRight * 0.4f, vAlong * 0.4f, 8.0f, 2.0f, 2.0f, TEXTURE_CONCRETE, TEXTURE_CONCRETE);
	}
	//A name at each side of the bridge.
	for(int iFace = 0; iFace < 2; iFace++)
	{
		const Vector3 vOut = vAlong * (iFace ? 0.5f : -0.5f);
		WALLQUAD *pQuad = this->AddQuad(vFoot[iFace] + vUp * 8.0f + vOut, vFoot[1 - iFace] + vUp * 8.0f + vOut, vFoot[1 - iFace] + vUp * 5.6f + vOut,
			vFoot[iFace] + vUp * 5.6f + vOut, 3.0f, 0.242f, TEXTURE_ADS, this->Look()->bNight ? Bright : Light);
		for(int iCorner = 0; iCorner < 4; iCorner++)
		{
			pQuad->fV[iCorner] += 0.004f;
		}
		this->AddQuad(vFoot[0] + vUp * 5.6f + vOut, vFoot[1] + vUp * 5.6f + vOut, vFoot[1] + vUp * 5.2f + vOut, vFoot[0] + vUp * 5.2f + vOut, 6.0f, 0.5f,
			TEXTURE_CHECKERS, Light);
	}
	this->AddQuad(vFoot[0] + vUp * 5.2f - vAlong * 0.5f, vFoot[1] + vUp * 5.2f - vAlong * 0.5f, vFoot[1] + vUp * 5.2f + vAlong * 0.5f,
		vFoot[0] + vUp * 5.2f + vAlong * 0.5f, 8.0f, 1.0f, TEXTURE_CONCRETE, Light);

	for(int iStand = 0; iStand < 6; iStand++)
	{
		const TRACKPOINT *pAt = this->Point(iStand * 7 - 16);
		const float fSide = (iStand & 1) ? -1.0f : 1.0f;
		const Vector3 vFront = pAt->vPlace + pAt->vRight * (fSide * (pAt->fWidth + TRACK_VERGE + 4.0f)) + vUp * 1.2f;
		const Vector3 vBack = vFront + pAt->vRight * (fSide * 12.0f) + vUp * 7.5f;
		const Vector3 vHalf = pAt->vForward * 22.0f;
		const LIGHTCOLOR Seat = this->LightOn((vUp * 0.8f - pAt->vRight * (fSide * 0.5f)).Normalized(), false);
		LIGHTCOLOR People = Seat;
		if(this->Look()->bNight)
		{
			People.fRed = 0.8f; People.fGreen = 0.72f; People.fBlue = 0.62f;
		}
		this->AddQuad(vBack - vHalf, vBack + vHalf, vFront + vHalf, vFront - vHalf, 3.0f, 2.0f, TEXTURE_CROWD, People);
		const Vector3 vDeep(0.0f, 4.0f, 0.0f);
		const LIGHTCOLOR Dark = { Seat.fRed * 0.7f, Seat.fGreen * 0.7f, Seat.fBlue * 0.7f };
		this->AddQuad(vFront - vHalf, vFront + vHalf, vFront + vHalf - vDeep, vFront - vHalf - vDeep, 11.0f, 1.0f, TEXTURE_CONCRETE, Seat);
		//The back, the roof and the sides.
		const Vector3 vBackLow = vBack - vUp * 12.0f;
		const Vector3 vRoofBack = vBack + vUp * 4.6f;
		const Vector3 vRoofFront = vRoofBack - pAt->vRight * (fSide * 11.0f) + vUp * 0.8f;
		this->AddQuad(vRoofBack - vHalf, vRoofBack + vHalf, vBackLow + vHalf, vBackLow - vHalf, 11.0f, 4.0f, TEXTURE_CONCRETE, Dark);
		this->AddQuad(vRoofFront - vHalf, vRoofFront + vHalf, vRoofBack + vHalf, vRoofBack - vHalf, 11.0f, 3.0f, TEXTURE_CONCRETE, Seat);
		for(int iEnd = 0; iEnd < 2; iEnd++)
		{
			const Vector3 vEnd = iEnd ? vHalf : vHalf * -1.0f;
			this->AddQuad(vBack + vEnd, vFront + vEnd, vFront + vEnd - vDeep, vBackLow + vEnd, 3.0f, 2.0f, TEXTURE_CONCRETE, Dark);
		}
	}
}

bool RacerTrack::IsFree(float fX, float fZ, float fFromRoad) const
{
	for(int iPoint = 0; iPoint < this->iPoints; iPoint += 2)
	{
		const float fFromX = fX - this->pPoints[iPoint].vPlace.fX;
		const float fFromZ = fZ - this->pPoints[iPoint].vPlace.fZ;
		const float fLeast = fFromRoad + this->pPoints[iPoint].fWidth;
		if(fFromX * fFromX + fFromZ * fFromZ < fLeast * fLeast)
		{
			return false;
		}
	}
	return true;
}

//Towers along the road, and higher ones further away.
void RacerTrack::MakeCity(void)
{
	for(int iRow = 0; iRow < 2; iRow++)
	{
		for(int iPoint = 14; iPoint < this->iPoints - 14; iPoint += iRow ? 13 : 8)
		{
			const TRACKPOINT *pPoint = this->Point(iPoint);
			for(int iSide = -1; iSide <= 1; iSide += 2)
			{
				const float fHalf = iRow ? 15.0f : 9.0f + this->Chance.Float() * 4.0f;
				const float fDeep = iRow ? 15.0f : 8.0f + this->Chance.Float() * 5.0f;
				const float fOut = pPoint->fWidth + 13.0f + fDeep + (iRow ? 50.0f + this->Chance.Float() * 26.0f : this->Chance.Float() * 5.0f);
				const Vector3 vAt = pPoint->vPlace + pPoint->vRight * ((float)iSide * fOut);
				if(!this->IsFree(vAt.fX, vAt.fZ, GameMath::Max(fHalf, fDeep) * 1.2f + 7.0f) || this->Chance.Chance(iRow ? 25 : 14))
				{
					continue;
				}
				const float fHeight = iRow ? 42.0f + this->Chance.Float() * 70.0f : 14.0f + this->Chance.Float() * this->Chance.Float() * 44.0f;
				const float fGround = GameMath::Min(this->GroundAt(vAt.fX, vAt.fZ), pPoint->vPlace.fY) - 6.0f;
				const Vector3 vFlat = Vector3(pPoint->vForward.fX, 0.0f, pPoint->vForward.fZ).Normalized();
				const Vector3 vSide(vFlat.fZ, 0.0f, -vFlat.fX);
				const bool bOffice = this->Chance.Chance(40);
				this->AddBox(Vector3(vAt.fX, fGround, vAt.fZ), vSide * fDeep, vFlat * fHalf, fHeight + 6.0f, bOffice ? 16.0f : 24.0f, 48.0f,
					bOffice ? TEXTURE_OFFICE : TEXTURE_TOWER, TEXTURE_CONCRETE);
			}
		}
	}
}

//Woods where the noise is high, and some along the road. Never on it, in the water, or on steep rock.
void RacerTrack::MakeTrees(void)
{
	const int iMost = (this->iTrack == THEME_LAKE) ? MAX_TREES : (this->iTrack == THEME_CANYON) ? 1500 : 420;
	for(int iTry = 0; iTry < iMost * 5 && this->iTrees < iMost; iTry++)
	{
		float fX, fZ;
		const bool bNear = this->iTrack == THEME_CITY || (iTry % 3) == 0;
		if(bNear)
		{
			const TRACKPOINT *pPoint = this->Point(this->Chance.Range(0, this->iPoints - 1));
			const float fOut = (pPoint->fWidth + TRACK_VERGE + 2.5f + this->Chance.Float() * ((this->iTrack == THEME_CITY) ? 2.5f : 42.0f)) * (this->Chance.Chance(50) ? 1.0f : -1.0f);
			fX = pPoint->vPlace.fX + pPoint->vRight.fX * fOut;
			fZ = pPoint->vPlace.fZ + pPoint->vRight.fZ * fOut;
			if(pPoint->bTunnel)
			{
				continue;
			}
		}
		else{
			fX = (this->Chance.Float() - 0.5f) * 1640.0f;
			fZ = (this->Chance.Float() - 0.5f) * 1640.0f;
			if(RacerArt::Clouds(fX / 120.0f, fZ / 120.0f, 3, 0, 500) < 0.02f)
			{
				continue;
			}
		}
		const float fHeight = this->GroundAt(fX, fZ);
		const int iCellX = GameMath::Clamp((int)(fX / GROUND_CELL + (float)GROUND_CELLS * 0.5f), 0, GROUND_CELLS - 1);
		const int iCellZ = GameMath::Clamp((int)(fZ / GROUND_CELL + (float)GROUND_CELLS * 0.5f), 0, GROUND_CELLS - 1);
		if(fHeight < this->fWater + 1.0f || this->IsRock(iCellX, iCellZ) || !this->IsFree(fX, fZ, TRACK_VERGE + 2.0f))
		{
			continue;
		}
		//Not through the people at the start.
		const TRACKPOINT *pStart = this->Point(0);
		const float fAhead = (fX - pStart->vPlace.fX) * pStart->vForward.fX + (fZ - pStart->vPlace.fZ) * pStart->vForward.fZ;
		const float fAside = (fX - pStart->vPlace.fX) * pStart->vRight.fX + (fZ - pStart->vPlace.fZ) * pStart->vRight.fZ;
		if(fAhead > -110.0f && fAhead < 130.0f && GameMath::Abs(fAside) < 40.0f)
		{
			continue;
		}
		TREE *pTree = &this->pTrees[this->iTrees++];
		const float fSize = 0.75f + this->Chance.Float() * 0.6f;
		if(this->iTrack == THEME_CANYON)
		{
			pTree->iKind = this->Chance.Range(0, 3);
			const float fRock = (pTree->iKind == 3) ? 9.0f : 2.4f;
			pTree->fHeight = ((pTree->iKind == 0) ? 5.5f : (pTree->iKind == 2) ? 3.6f : fRock * 0.8f) * fSize;
			pTree->fWidth = (pTree->iKind == 0) ? pTree->fHeight * 0.5f : (pTree->iKind == 2) ? pTree->fHeight : fRock * 1.2f * fSize;
		}
		else if(this->iTrack == THEME_CITY)
		{
			pTree->iKind = 3;
			pTree->fHeight = pTree->fWidth = 8.5f * fSize;
		}
		else{
			//Pines higher up.
			const bool bPine = this->Chance.Float() * 34.0f < fHeight;
			pTree->iKind = bPine ? 0 : this->Chance.Chance(70) ? 1 : 2;
			pTree->fHeight = (bPine ? 14.0f : 10.0f) * fSize;
			pTree->fWidth = bPine ? pTree->fHeight * 0.5f : pTree->fHeight;
		}
		pTree->vPlace = Vector3(fX, fHeight - 0.25f, fZ);
		const bool bShadow = this->IsInShadow(Vector3(fX, fHeight + 4.0f, fZ));
		pTree->Light = this->LightOn(Vector3(this->vSun.fX * 0.5f, 0.7f, this->vSun.fZ * 0.5f).Normalized(), bShadow);
		for(int iLamp = 0; iLamp < this->iLamps; iLamp++)
		{
			const Vector3 vTo = this->vLamps[iLamp] - pTree->vPlace;
			const float fPower = 34.0f / (vTo.Dot(vTo) + 40.0f);
			pTree->Light.fRed += fPower;
			pTree->Light.fGreen += fPower * 0.8f;
			pTree->Light.fBlue += fPower * 0.52f;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_CARMODEL_CPP_
#define _RACER_CARMODEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of CarModel.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "CarModel.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where the rings are: Z, half the width, the height of the top and of the bottom.
static const float gBody[][4] = {
	{ -2.22f, 0.78f, 0.76f, 0.40f }, { -2.10f, 0.90f, 0.89f, 0.28f }, { -1.70f, 0.95f, 0.93f, 0.17f }, { -1.20f, 0.96f, 0.91f, 0.15f }, { -0.60f, 0.93f, 0.85f, 0.15f },
	{ 0.10f, 0.91f, 0.80f, 0.15f }, { 0.75f, 0.93f, 0.81f, 0.15f }, { 1.25f, 0.95f, 0.79f, 0.15f }, { 1.70f, 0.92f, 0.68f, 0.17f }, { 2.05f, 0.80f, 0.53f, 0.20f },
	{ 2.22f, 0.60f, 0.41f, 0.25f } };
//One half of a ring, from the middle below to the middle on top: parts of the width and of the height. What it is made of up to the next one.
static const float gBodyRing[][2] = { { 0.0f, 0.0f }, { 0.90f, 0.0f }, { 1.0f, 0.20f }, { 1.0f, 0.55f }, { 0.965f, 0.78f }, { 0.86f, 0.93f }, { 0.60f, 0.99f }, { 0.26f, 1.015f }, { 0.0f, 1.02f } };
static const int gBodyParts[] = { PART_BLACK, PART_BLACK, PART_PAINT, PART_PAINT, PART_PAINT, PART_PAINT, PART_PAINT, PART_STRIPE };

//The upper part with the windows.
static const float gCabin[][4] = {
	{ -1.66f, 0.62f, 0.93f, 0.80f }, { -1.00f, 0.70f, 1.13f, 0.78f }, { -0.50f, 0.71f, 1.215f, 0.76f }, { 0.00f, 0.69f, 1.20f, 0.74f }, { 0.22f, 0.68f, 1.13f, 0.74f },
	{ 1.02f, 0.62f, 0.80f, 0.72f } };
static const float gCabinRing[][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.97f, 0.35f }, { 0.86f, 0.78f }, { 0.74f, 0.94f }, { 0.26f, 1.0f }, { 0.0f, 1.0f } };

#define BODY_RINGS		(int)(sizeof(gBody) / sizeof(gBody[0]))
#define BODY_HALF		(int)(sizeof(gBodyRing) / sizeof(gBodyRing[0]))
#define CABIN_RINGS		(int)(sizeof(gCabin) / sizeof(gCabin[0]))
#define CABIN_HALF		(int)(sizeof(gCabinRing) / sizeof(gCabinRing[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CarModel::AddCorner(const Vector3 &vPlace)
{
	this->Corners[this->iCorners].vPlace = vPlace;
	return this->iCorners++;
}

void CarModel::AddSide(int iA, int iB, int iC, int iPart, const Vector3 &vInside)
{
	const Vector3 vA = this->Corners[iA].vPlace;
	const Vector3 vCross = (this->Corners[iB].vPlace - vA).Cross(this->Corners[iC].vPlace - vA);
	if(vCross.Length() < 0.00001f)
	{
		return;
	}
	MODELSIDE *pSide = &this->Sides[this->iSides++];
	pSide->iCorners[0] = (short)iA;
	pSide->iCorners[1] = (short)iB;
	pSide->iCorners[2] = (short)iC;
	pSide->iPart = (short)iPart;
	pSide->vNormal = vCross * ((vCross.Dot(vA - vInside) < 0.0f) ? -1.0f : 1.0f);	//As long as it is large, for Finish().
}

void CarModel::AddFour(int iA, int iB, int iC, int iD, int iPart, const Vector3 &vInside)
{
	this->AddSide(iA, iB, iC, iPart, vInside);
	this->AddSide(iA, iC, iD, iPart, vInside);
}

void CarModel::AddBox(const Vector3 &vCenter, const Vector3 &vSize, int iPart)
{
	for(int iAxis = 0; iAxis < 3; iAxis++)
	{
		for(int iEnd = -1; iEnd <= 1; iEnd += 2)
		{
			const float fEnd = (float)iEnd * 0.5f;
			int iCorner[4];
			for(int iAt = 0; iAt < 4; iAt++)
			{
				const float fA = (iAt == 1 || iAt == 2) ? 0.5f : -0.5f;
				const float fB = (iAt >= 2) ? 0.5f : -0.5f;
				iCorner[iAt] = this->AddCorner(vCenter + ((iAxis == 0) ? Vector3(fEnd * vSize.fX, fA * vSize.fY, fB * vSize.fZ)
					: (iAxis == 1) ? Vector3(fA * vSize.fX, fEnd * vSize.fY, fB * vSize.fZ) : Vector3(fA * vSize.fX, fB * vSize.fY, fEnd * vSize.fZ)));
			}
			this->AddFour(iCorner[0], iCorner[1], iCorner[2], iCorner[3], iPart, vCenter);
		}
	}
}

//At a right angle to X. fOut is 1 or -1, the side that can be seen.
void CarModel::AddDisk(const Vector3 &vCenter, float fRadius, float fOut, int iPart)
{
	const int iMiddle = this->AddCorner(vCenter);
	int iLast = 0;
	for(int iStep = 0; iStep <= 14; iStep++)
	{
		const float fAngle = (float)iStep * TWO_PI / 14.0f;
		const int iNext = this->AddCorner(vCenter + Vector3(0.0f, GameMath::Cos(fAngle) * fRadius, GameMath::Sin(fAngle) * fRadius));
		if(iStep > 0)
		{
			this->AddSide(iMiddle, iLast, iNext, iPart, vCenter - Vector3(fOut, 0.0f, 0.0f));
		}
		iLast = iNext;
	}
}

//Each corner faces where the sides around it face together, so that the car looks round.
void CarModel::Finish(void)
{
	for(int iSide = 0; iSide < this->iSides; iSide++)
	{
		for(int iAt = 0; iAt < 3; iAt++)
		{
			MODELCORNER *pCorner = &this->Corners[this->Sides[iSide].iCorners[iAt]];
			pCorner->vNormal = pCorner->vNormal + this->Sides[iSide].vNormal;
		}
		this->Sides[iSide].vNormal = this->Sides[iSide].vNormal.Normalized();
	}
	for(int iCorner = 0; iCorner < this->iCorners; iCorner++)
	{
		this->Corners[iCorner].vNormal = this->Corners[iCorner].vNormal.Normalized();
	}
}

void CarModel::CreateBody(void)
{
	for(int iShape = 0; iShape < 2; iShape++)
	{
		const bool bCabin = iShape == 1;
		const int iHalf = bCabin ? CABIN_HALF : BODY_HALF;
		const int iRings = bCabin ? CABIN_RINGS : BODY_RINGS;
		const int iAround = (iHalf - 1) * 2;
		const int iFirst = this->iCorners;
		for(int iRing = 0; iRing < iRings; iRing++)
		{
			const float *pRing = bCabin ? gCabin[iRing] : gBody[iRing];
			for(int iAt = 0; iAt < iAround; iAt++)
			{
				//Up on the right side, and down on the left one.
				const int iPoint = (iAt < iHalf) ? iAt : iAround - iAt;
				const float *pPoint = bCabin ? gCabinRing[iPoint] : gBodyRing[iPoint];
				this->AddCorner(Vector3(pPoint[0] * pRing[1] * ((iAt < iHalf) ? 1.0f : -1.0f), pRing[3] + (pRing[2] - pRing[3]) * pPoint[1], pRing[0]));
			}
		}
		for(int iRing = 0; iRing + 1 < iRings; iRing++)
		{
			const float *pRing = bCabin ? gCabin[iRing] : gBody[iRing];
			const float *pNext = bCabin ? gCabin[iRing + 1] : gBody[iRing + 1];
			const Vector3 vInside(0.0f, (pRing[2] + pRing[3] + pNext[2] + pNext[3]) * 0.25f, (pRing[0] + pNext[0]) * 0.5f);
			for(int iAt = 0; iAt < iAround; iAt++)
			{
				const int iNext = (iAt + 1) % iAround;
				const int iPoint = (iAt < iHalf - 1) ? iAt : iAround - 1 - iAt;
				int iPart = bCabin ? PART_GLASS : gBodyParts[iPoint];
				if(bCabin && iPoint >= 3 && iRing >= 1 && iRing <= 2)
				{
					iPart = (iPoint == 5) ? PART_STRIPE : PART_PAINT;	//The roof.
				}
				if(bCabin && iPoint >= 2 && iPoint < 4 && (iRing == 0 || iRing == 4))
				{
					iPart = PART_PAINT;		//Beside the front and the rear window.
				}
				const int iA = iFirst + iRing * iAround;
				this->AddFour(iA + iAt, iA + iNext, iA + iAround + iNext, iA + iAround + iAt, iPart, vInside);
			}
		}
		for(int iEnd = 0; iEnd < 2 && !bCabin; iEnd++)
		{
			//Own corners, else the edge would look round.
			const float *pRing = gBody[iEnd ? iRings - 1 : 0];
			const int iMiddle = this->AddCorner(Vector3(0.0f, (pRing[2] + pRing[3]) * 0.5f, pRing[0]));
			const int iOwn = this->iCorners;
			for(int iAt = 0; iAt < iAround; iAt++)
			{
				this->AddCorner(this->Corners[iFirst + (iEnd ? (iRings - 1) * iAround : 0) + iAt].vPlace);
			}
			for(int iAt = 0; iAt < iAround; iAt++)
			{
				this->AddSide(iMiddle, iOwn + iAt, iOwn + (iAt + 1) % iAround, PART_BLACK, Vector3(0.0f, 0.5f, 0.0f));
			}
		}
	}
	for(int iSide = -1; iSide <= 1; iSide += 2)
	{
		const float fSide = (float)iSide;
		this->AddDisk(Vector3(fSide * 0.965f, WHEEL_RADIUS + 0.02f, WHEEL_FRONT), 0.41f, fSide, PART_BLACK);	//Around the wheels.
		this->AddDisk(Vector3(fSide * 0.972f, WHEEL_RADIUS + 0.02f, -WHEEL_REAR), 0.41f, fSide, PART_BLACK);
		this->AddBox(Vector3(fSide * 0.60f, 0.565f, 1.93f), Vector3(0.30f, 0.08f, 0.26f), PART_HEADLIGHT);
		this->AddBox(Vector3(fSide * 0.62f, 0.72f, -2.17f), Vector3(0.38f, 0.11f, 0.12f), PART_TAILLIGHT);
		this->AddBox(Vector3(fSide * 1.00f, 0.90f, 0.62f), Vector3(0.20f, 0.11f, 0.12f), PART_PAINT);			//The mirrors.
		this->AddBox(Vector3(fSide * 0.55f, 1.02f, -1.98f), Vector3(0.05f, 0.28f, 0.16f), PART_BLACK);			//The wing stands on these.
		this->AddBox(Vector3(fSide * 0.88f, 1.18f, -2.02f), Vector3(0.03f, 0.18f, 0.40f), PART_PAINT);
		this->AddBox(Vector3(fSide * 0.30f, 0.33f, -2.24f), Vector3(0.14f, 0.09f, 0.10f), PART_RIM);			//The exhaust.
	}
	this->AddBox(Vector3(0.0f, 0.60f, -2.225f), Vector3(0.52f, 0.12f, 0.02f), PART_HEADLIGHT);	//The number plate.
	this->AddBox(Vector3(0.0f, 1.17f, -2.02f), Vector3(1.74f, 0.035f, 0.34f), PART_PAINT);
	this->AddBox(Vector3(0.0f, 0.18f, 2.12f), Vector3(1.50f, 0.04f, 0.34f), PART_BLACK);
	this->Finish();
}

void CarModel::CreateWheel(void)
{
	const float fWide = 0.13f;
	const int iSteps = 15;
	const Vector3 vCenter(0.0f, 0.0f, 0.0f);
	const int iHub = this->AddCorner(Vector3(fWide - 0.03f, 0.0f, 0.0f));
	const int iFirst = this->iCorners;
	for(int iStep = 0; iStep < iSteps; iStep++)
	{
		const float fAngle = (float)iStep * TWO_PI / (float)iSteps;
		const float fY = GameMath::Cos(fAngle);
		const float fZ = GameMath::Sin(fAngle);
		this->AddCorner(Vector3(fWide - 0.01f, fY * 0.235f, fZ * 0.235f));
		this->AddCorner(Vector3(fWide, fY * 0.25f, fZ * 0.25f));
		this->AddCorner(Vector3(fWide, fY * (WHEEL_RADIUS - 0.02f), fZ * (WHEEL_RADIUS - 0.02f)));
		this->AddCorner(Vector3(fWide - 0.03f, fY * WHEEL_RADIUS, fZ * WHEEL_RADIUS));
		this->AddCorner(Vector3(-fWide, fY * WHEEL_RADIUS, fZ * WHEEL_RADIUS));
	}
	for(int iStep = 0; iStep < iSteps; iStep++)
	{
		const int iA = iFirst + iStep * 5;
		const int iB = iFirst + ((iStep + 1) % iSteps) * 5;
		this->AddSide(iHub, iA, iB, (iStep % 3) ? PART_RIM : PART_BLACK, vCenter);
		this->AddFour(iA, iB, iB + 1, iA + 1, PART_RIM, vCenter);
		this->AddFour(iA + 1, iB + 1, iB + 2, iA + 2, PART_TIRE, vCenter);
		this->AddFour(iA + 2, iB + 2, iB + 3, iA + 3, PART_TIRE, vCenter);
		this->AddFour(iA + 3, iB + 3, iB + 4, iA + 4, PART_TIRE, vCenter);
	}
	this->Finish();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

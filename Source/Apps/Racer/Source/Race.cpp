////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACE_CPP_
#define _RACER_RACE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Race.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "Race.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STEP		(1.0f / 120.0f)
#define COUNTDOWN	4.2f

static const char *gNames[RACE_CARS] = { "You", "Ada", "Linus", "Grace", "Ken", "Dennis", "Margaret", "Alan" };

const char *Race::DriverName(int iCar)
{
	return gNames[iCar];
}

Race::Race(void)
{
	this->pTrack = NULL;
	this->iCars = 0;
	this->iLaps = 0;
	this->iState = RACE_COUNTDOWN;
	this->fTime = 0.0f;
	this->bShow = true;
}

void Race::Start(const RacerTrack *pTrack, int iLaps, int iCars, int iLevel)
{
	static const float gSkills[4] = { 0.80f, 0.88f, 0.95f, 1.01f };
	this->pTrack = pTrack;
	this->iLaps = iLaps;
	this->iCars = iCars;
	this->bShow = iLaps == 0;
	this->iState = this->bShow ? RACE_RUNNING : RACE_COUNTDOWN;
	this->fTime = this->bShow ? 0.0f : -COUNTDOWN;
	this->fLeft = 0.0f;
	this->iNextPuff = this->iNextMark = 0;
	memset(this->Cars, 0, sizeof(this->Cars));
	for(int iPuff = 0; iPuff < MAX_PUFFS; iPuff++)
	{
		this->Puffs[iPuff].fAge = 1.0f;
	}
	for(int iMark = 0; iMark < MAX_MARKS; iMark++)
	{
		this->Marks[iMark].fStrength = 0.0f;
	}
	for(int iCar = 0; iCar < iCars; iCar++)
	{
		RacerCar *pCar = &this->Cars[iCar];
		//The player starts last.
		const int iPlace = (iCar == PLAYER) ? iCars - 1 : iCar - 1;
		const float fFrom = -8.0f - (float)iPlace * 7.5f;
		pCar->fTotal = pCar->fHardest = fFrom;
		pCar->Place(pTrack, fFrom, (iPlace & 1) ? 2.9f : -2.9f);
		pCar->iPaint = iCar;
		pCar->fSkill = gSkills[iLevel] + (float)(iCars - iPlace) * 0.008f + (this->Chance.Float() - 0.5f) * 0.02f;
		pCar->fLane = (this->Chance.Float() - 0.5f) * 1.2f;
		this->iOrder[iPlace] = iCar;
		this->bMarking[iCar] = false;
		this->fPuffWait[iCar] = 0.0f;
	}
	this->SortCars();
}

//TEMP
int gPutBacks;
//TEMP END
void Race::PutBack(int iCar)
{
	gPutBacks++;	//TEMP
	RacerCar *pCar = &this->Cars[iCar];
	const float fAt = ((float)pCar->Where.iPoint + pCar->Where.fPart) * this->pTrack->Piece();
	pCar->Place(this->pTrack, fAt, this->pTrack->Point(pCar->Where.iPoint)->fLine * 0.5f);
	this->bMarking[iCar] = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//In steps that are always the same, so that the cars drive alike on slow and on fast computers.
void Race::Update(float fSeconds)
{
	this->fLeft += fSeconds;
	while(this->fLeft >= STEP)
	{
		this->fLeft -= STEP;
		this->Step(STEP);
	}
	for(int iCar = 0; iCar < this->iCars; iCar++)
	{
		this->LeaveTraces(iCar, fSeconds);
	}
	for(int iPuff = 0; iPuff < MAX_PUFFS; iPuff++)
	{
		PUFF *pPuff = &this->Puffs[iPuff];
		if(pPuff->fAge < 1.0f)
		{
			pPuff->fAge += pPuff->fAging * fSeconds;
			pPuff->vPlace = pPuff->vPlace + pPuff->vSpeed * fSeconds;
			if(pPuff->iKind == PUFF_SPARK)
			{
				pPuff->vSpeed.fY -= 9.8f * fSeconds;
			}
			else{
				pPuff->vSpeed = pPuff->vSpeed * (1.0f - GameMath::Min(fSeconds * 1.6f, 1.0f));
				pPuff->fSize += fSeconds * 2.2f;
			}
		}
	}
	this->SortCars();
}

void Race::Step(float fSeconds)
{
	this->fTime += fSeconds;
	if(this->iState == RACE_COUNTDOWN)
	{
		if(this->fTime < 0.0f)
		{
			//The engines already run.
			RacerCar *pPlayer = &this->Cars[PLAYER];
			pPlayer->fRevs += (0.08f + pPlayer->fThrottle * 0.75f - pPlayer->fRevs) * fSeconds * 6.0f;
			return;
		}
		this->iState = RACE_RUNNING;
	}

	for(int iCar = 0; iCar < this->iCars; iCar++)
	{
		RacerCar *pCar = &this->Cars[iCar];
		if(iCar != PLAYER || this->bShow || pCar->bFinished)
		{
			pCar->Think(this->pTrack, this->Cars, this->iCars, fSeconds);
			if(pCar->bFinished)
			{
				pCar->fThrottle *= 0.6f;
			}
			else if(iCar != PLAYER && !this->bShow)
			{
				//Nobody is too far away from the player for long.
				const float fAhead = pCar->fTotal - this->Cars[PLAYER].fTotal;
				pCar->fThrottle *= (fAhead > 160.0f) ? 0.86f : 1.0f;
			}
			if(pCar->fStuck > 3.0f)
			{
				this->PutBack(iCar);
			}
		}
		//Less air in the way, behind another car.
		float fStream = 0.0f;
		const Vector2 vFront = pCar->Forward();
		for(int iOther = 0; iOther < this->iCars; iOther++)
		{
			const Vector2 vTo(this->Cars[iOther].vPlace.fX - pCar->vPlace.fX, this->Cars[iOther].vPlace.fZ - pCar->vPlace.fZ);
			const float fAhead = vTo.Dot(vFront);
			const float fSide = vTo.fX * vFront.fY - vTo.fY * vFront.fX;
			if(iOther != iCar && fAhead > 3.0f && fAhead < 32.0f && GameMath::Abs(fSide) < 1.8f)
			{
				fStream = GameMath::Max(fStream, 1.0f - fAhead / 40.0f);
			}
		}
		pCar->fSlipStream += (fStream - pCar->fSlipStream) * fSeconds * 3.0f;
	}
	for(int iCar = 0; iCar < this->iCars; iCar++)
	{
		this->Cars[iCar].Drive(this->pTrack, fSeconds);
		this->CountLap(&this->Cars[iCar], fSeconds);
	}
	for(int iCar = 0; iCar < this->iCars; iCar++)
	{
		for(int iOther = iCar + 1; iOther < this->iCars; iOther++)
		{
			this->Collide(&this->Cars[iCar], &this->Cars[iOther]);
		}
	}
}

//Each car is two circles, one around the front and one around the rear.
void Race::Collide(RacerCar *pA, RacerCar *pB)
{
	const float fFromX = pB->vPlace.fX - pA->vPlace.fX;
	const float fFromZ = pB->vPlace.fZ - pA->vPlace.fZ;
	if(fFromX * fFromX + fFromZ * fFromZ > 25.0f || GameMath::Abs(pA->vPlace.fY - pB->vPlace.fY) > 2.0f)
	{
		return;
	}
	for(int iPair = 0; iPair < 4; iPair++)
	{
		const float fAtA = (iPair & 1) ? 1.15f : -1.15f;
		const float fAtB = (iPair & 2) ? 1.15f : -1.15f;
		const Vector2 vA = Vector2(pA->vPlace.fX, pA->vPlace.fZ) + pA->Forward() * fAtA;
		const Vector2 vB = Vector2(pB->vPlace.fX, pB->vPlace.fZ) + pB->Forward() * fAtB;
		Vector2 vTo = vB - vA;
		const float fDistance = vTo.Length();
		const float fNeeded = 2.05f;
		if(fDistance >= fNeeded || fDistance < 0.01f)
		{
			continue;
		}
		vTo = vTo * (1.0f / fDistance);
		const float fPush = (fNeeded - fDistance) * 0.5f;
		pA->vPlace.fX -= vTo.fX * fPush; pA->vPlace.fZ -= vTo.fY * fPush;
		pB->vPlace.fX += vTo.fX * fPush; pB->vPlace.fZ += vTo.fY * fPush;
		const float fCloser = (pA->vSpeed - pB->vSpeed).Dot(vTo);
		if(fCloser > 0.0f)
		{
			pA->vSpeed = pA->vSpeed - vTo * (fCloser * 0.62f);
			pB->vSpeed = pB->vSpeed + vTo * (fCloser * 0.62f);
			//Hit at one end, it turns a bit.
			const Vector2 vFrontA = pA->Forward();
			const Vector2 vFrontB = pB->Forward();
			pA->fYawRate -= (vTo.fX * vFrontA.fY - vTo.fY * vFrontA.fX) * fAtA * fCloser * 0.035f;
			pB->fYawRate += (vTo.fX * vFrontB.fY - vTo.fY * vFrontB.fX) * fAtB * fCloser * 0.035f;
			if(fCloser > 1.5f && fCloser > pA->fContact)
			{
				pA->fContact = fCloser;
				pA->vContact = Vector3(vA.fX + vTo.fX, pA->vPlace.fY + 0.5f, vA.fY + vTo.fY);
			}
		}
	}
}

void Race::CountLap(RacerCar *pCar, float fSeconds)
{
	if(pCar->bFinished)
	{
		return;
	}
	pCar->fLapTime += fSeconds;
	if(pCar->fTotal <= pCar->fHardest)
	{
		return;
	}
	pCar->fHardest = pCar->fTotal;
	const int iLap = GameMath::Floor(pCar->fTotal / this->pTrack->Length()) + 1;
	if(iLap <= pCar->iLap)
	{
		return;
	}
	//Over the line. The part of the step after it belongs to the next lap.
	const float fOver = (pCar->fTotal - (float)(iLap - 1) * this->pTrack->Length()) / GameMath::Max(pCar->Speed(), 1.0f);
	if(pCar->iLap > 0)
	{
		pCar->fLastLap = pCar->fLapTime - fOver;
		pCar->fBestLap = (pCar->fBestLap <= 0.0f || pCar->fLastLap < pCar->fBestLap) ? pCar->fLastLap : pCar->fBestLap;
		pCar->fLapTime = fOver;
	}
	pCar->iLap = iLap;
	if(this->iLaps && iLap > this->iLaps)
	{
		pCar->bFinished = true;
		pCar->fFinishTime = this->fTime - fOver;
		pCar->iLap = this->iLaps;
		if(pCar == &this->Cars[PLAYER])
		{
			this->iState = RACE_OVER;
		}
	}
}

//Those that have finished by their time, the others by how far they are.
void Race::SortCars(void)
{
	for(int iPlace = 1; iPlace < this->iCars; iPlace++)
	{
		const int iCar = this->iOrder[iPlace];
		const RacerCar *pCar = &this->Cars[iCar];
		int iAt = iPlace;
		while(iAt > 0)
		{
			const RacerCar *pBefore = &this->Cars[this->iOrder[iAt - 1]];
			const bool bAhead = (pCar->bFinished && pBefore->bFinished) ? pCar->fFinishTime < pBefore->fFinishTime
				: (pCar->bFinished != pBefore->bFinished) ? pCar->bFinished : pCar->fTotal > pBefore->fTotal;
			if(!bAhead)
			{
				break;
			}
			this->iOrder[iAt] = this->iOrder[iAt - 1];
			iAt--;
		}
		this->iOrder[iAt] = iCar;
	}
	for(int iPlace = 0; iPlace < this->iCars; iPlace++)
	{
		this->Cars[this->iOrder[iPlace]].iRank = iPlace + 1;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Race::AddPuff(const Vector3 &vPlace, const Vector3 &vSpeed, float fSize, float fSeconds, int iKind)
{
	PUFF *pPuff = &this->Puffs[this->iNextPuff];
	this->iNextPuff = (this->iNextPuff + 1) % MAX_PUFFS;
	pPuff->vPlace = vPlace;
	pPuff->vSpeed = vSpeed;
	pPuff->fSize = fSize;
	pPuff->fAge = 0.0f;
	pPuff->fAging = 1.0f / fSeconds;
	pPuff->iKind = iKind;
}

//Smoke and marks from tires that slide, dust from the ground beside the road, and sparks.
void Race::LeaveTraces(int iCar, float fSeconds)
{
	RacerCar *pCar = &this->Cars[iCar];
	if(pCar->fContact > 1.5f)
	{
		const int iSparks = GameMath::Min((int)(pCar->fContact * 2.0f), 16);
		for(int iSpark = 0; iSpark < iSparks; iSpark++)
		{
			const Vector3 vAway((this->Chance.Float() - 0.5f) * 6.0f, 1.0f + this->Chance.Float() * 4.0f, (this->Chance.Float() - 0.5f) * 6.0f);
			this->AddPuff(pCar->vContact, vAway + Vector3(pCar->vSpeed.fX, 0.0f, pCar->vSpeed.fY) * 0.7f, 0.12f, 0.35f + this->Chance.Float() * 0.4f, PUFF_SPARK);
		}
	}
	pCar->fContact = 0.0f;

	const bool bSlides = pCar->fSlide > 0.6f && pCar->Speed() > 2.0f;
	const bool bDust = !pCar->bOnRoad && pCar->Speed() > 8.0f;
	const bool bMark = bSlides && pCar->bOnRoad && !pCar->bFlying;
	this->fPuffWait[iCar] -= fSeconds;
	if((bSlides || bDust) && this->fPuffWait[iCar] <= 0.0f && !pCar->bFlying)
	{
		this->fPuffWait[iCar] = 0.028f;
		const float fSide = this->Chance.Chance(50) ? 0.8f : -0.8f;
		const Vector3 vRise((this->Chance.Float() - 0.5f) * 1.5f, 0.6f + this->Chance.Float(), (this->Chance.Float() - 0.5f) * 1.5f);
		this->AddPuff(pCar->ToWorld(Vector3(fSide, 0.25f, -1.5f)), vRise + Vector3(pCar->vSpeed.fX, 0.0f, pCar->vSpeed.fY) * 0.25f, 0.7f,
			0.7f + this->Chance.Float() * 0.5f, pCar->bOnRoad ? PUFF_SMOKE : PUFF_DUST);
	}

	//A mark goes from where the tire was at the last one to where it is now.
	for(int iTire = 0; iTire < 2; iTire++)
	{
		const float fAt = iTire ? 0.84f : -0.84f;
		const Vector3 vInner = pCar->ToWorld(Vector3(fAt - 0.12f, 0.015f, -1.36f));
		const Vector3 vOuter = pCar->ToWorld(Vector3(fAt + 0.12f, 0.015f, -1.36f));
		Vector3 *pLast = this->vLastMark[iCar][iTire];
		if(bMark && this->bMarking[iCar])
		{
			if((vInner - pLast[0]).Length() < 0.7f)
			{
				continue;
			}
			TIREMARK *pMark = &this->Marks[this->iNextMark];
			this->iNextMark = (this->iNextMark + 1) % MAX_MARKS;
			pMark->vCorners[0] = pLast[0];
			pMark->vCorners[1] = pLast[1];
			pMark->vCorners[2] = vOuter;
			pMark->vCorners[3] = vInner;
			pMark->fStrength = GameMath::Clamp(pCar->fSlide * 0.35f, 0.35f, 1.0f);
		}
		pLast[0] = vInner;
		pLast[1] = vOuter;
	}
	this->bMarking[iCar] = bMark;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

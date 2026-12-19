////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERCAR_CPP_
#define _RACER_RACERCAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RacerCar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "CarModel.h"
#include "RacerCar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GRAVITY			9.81f
#define GRIP_ROAD		1.62f		//Times gravity.
#define GRIP_GRASS		0.72f
#define POWER			330.0f		//Watts for each kilogram.
#define PULL			9.8f		//The most that the tires can speed it up.
#define DRAG			0.00068f
#define WHEEL_BASE		2.68f

//The speed at which each gear ends.
static const float gGears[CAR_GEARS + 1] = { 12.0f, 17.0f, 28.0f, 40.0f, 53.0f, 67.0f, 84.0f };

static float Towards(float fValue, float fGoal, float fStep)
{
	return (fValue < fGoal) ? GameMath::Min(fValue + fStep, fGoal) : GameMath::Max(fValue - fStep, fGoal);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RacerCar::Place(const RacerTrack *pTrack, float fDistance, float fAcross)
{
	this->vPlace = pTrack->At(fDistance, fAcross);
	pTrack->Locate(this->vPlace.fX, this->vPlace.fZ, -1, &this->Where);
	this->fYaw = pTrack->Point(this->Where.iPoint)->fYaw;
	this->vUp = this->Where.vUp;
	this->vSpeed = Vector2(0.0f, 0.0f);
	this->fRise = this->fYawRate = this->fSteer = this->fLean = this->fDive = 0.0f;
	this->fThrottle = this->fBrake = this->fWheelTurn = 0.0f;
	this->bHandBrake = this->bReverse = this->bFlying = false;
	this->bOnRoad = true;
	this->iGear = 1;
	this->fRevs = 0.1f;
	this->fSlide = this->fContact = this->fSlipStream = this->fDodge = this->fStuck = 0.0f;
}

Vector3 RacerCar::Turned(const Vector3 &vDirection) const
{
	const Vector3 vFlat(GameMath::Sin(this->fYaw), 0.0f, GameMath::Cos(this->fYaw));
	const Vector3 vRight = this->vUp.Cross(vFlat).Normalized();
	const Vector3 vFront = vRight.Cross(this->vUp);
	return vRight * vDirection.fX + this->vUp * vDirection.fY + vFront * vDirection.fZ;
}

Vector3 RacerCar::ToWorld(const Vector3 &vFrom) const
{
	return this->vPlace + this->Turned(vFrom);
}

void RacerCar::Hit(const Vector3 &vAt, float fHow)
{
	if(fHow > this->fContact)
	{
		this->fContact = fHow;
		this->vContact = vAt;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RacerCar::Drive(const RacerTrack *pTrack, float fSeconds)
{
	const Vector2 vFront = this->Forward();
	const Vector2 vSide(vFront.fY, -vFront.fX);
	float fAhead = this->vSpeed.Dot(vFront);
	float fAcross = this->vSpeed.Dot(vSide);
	const float fBefore = fAhead;
	const TRACKPOINT *pPoint = pTrack->Point(this->Where.iPoint);
	this->bOnRoad = GameMath::Abs(this->Where.fAcross) < pPoint->fWidth + 1.4f;
	const float fGrip = this->bFlying ? 0.0f : GRAVITY * (this->bOnRoad ? GRIP_ROAD : GRIP_GRASS) + fAhead * fAhead * 0.0009f;

	//The gear, and what the engine does with it.
	if(this->bReverse)
	{
		this->iGear = 0;
	}
	else{
		this->iGear = GameMath::Max(this->iGear, 1);
		if(fAhead > gGears[this->iGear] * 0.98f && this->iGear < CAR_GEARS)
		{
			this->iGear++;
		}
		else if(this->iGear > 1 && fAhead < gGears[this->iGear - 1] * 0.80f)
		{
			this->iGear--;
		}
	}
	const float fWanted = GameMath::Clamp(GameMath::Abs(fAhead) / gGears[this->iGear], 0.08f, 1.0f);
	this->fRevs += (GameMath::Max(fWanted, (fAhead < 4.0f) ? this->fThrottle * 0.55f : 0.0f) - this->fRevs) * GameMath::Min(fSeconds * 12.0f, 1.0f);

	float fPush = 0.0f;
	if(this->bReverse)
	{
		fPush = (fAhead > -11.0f) ? -this->fThrottle * 6.0f : 0.0f;
	}
	else{
		fPush = this->fThrottle * GameMath::Min(PULL * (this->bOnRoad ? 1.0f : 0.62f), POWER / GameMath::Max(fAhead, 5.0f));
	}
	fPush -= fAhead * GameMath::Abs(fAhead) * DRAG * (1.0f - 0.45f * this->fSlipStream);
	fPush -= fAhead * (this->bOnRoad ? 0.012f : 0.16f);
	const float fSlope = vFront.fX * this->vUp.fX + vFront.fY * this->vUp.fZ;	//Down is positive.
	fPush += GRAVITY * fSlope * 0.8f;
	if(this->bFlying)
	{
		fPush = 0.0f;
	}
	fAhead += fPush * fSeconds;
	const float fStop = (this->fBrake * 0.86f + (this->bHandBrake ? 0.42f : 0.0f)) * fGrip + ((this->fThrottle < 0.05f) ? 0.9f : 0.0f);
	fAhead = Towards(fAhead, 0.0f, fStop * fSeconds);

	//The faster, the less the wheels turn.
	this->fSteer = Towards(this->fSteer, this->fWheelTurn, fSeconds * ((GameMath::Abs(this->fWheelTurn) < GameMath::Abs(this->fSteer)) ? 7.0f : 4.2f));
	const float fAngle = this->fSteer * 0.62f / (1.0f + GameMath::Abs(fAhead) * 0.062f);
	float fTurn = fAhead * GameMath::Tan(fAngle) / WHEEL_BASE;
	const float fMost = fGrip * (this->bHandBrake ? 1.75f : 1.06f) / GameMath::Max(GameMath::Abs(fAhead), 3.0f);
	fTurn = GameMath::Clamp(fTurn, -fMost, fMost);
	//The front of a car that slides turns to where it goes.
	if(fAhead > 6.0f && !this->bFlying)
	{
		fTurn += GameMath::Atan2(fAcross, fAhead) * (this->bHandBrake ? 0.7f : 2.2f);
	}
	if(!this->bFlying)
	{
		this->fYawRate += (fTurn - this->fYawRate) * GameMath::Min(fSeconds * 10.0f, 1.0f);
	}
	this->fYaw = GameMath::WrapAngle(this->fYaw + this->fYawRate * fSeconds);

	//The tires stop it from going to the side, as far as they can. Braking and speeding up take a part of that.
	const float fUsed = GameMath::Max(this->fBrake * 0.35f, (fAhead < 25.0f) ? this->fThrottle * 0.25f : 0.0f);
	const float fHold = fGrip * (1.0f - fUsed) * (this->bHandBrake ? 0.50f : 1.0f);
	const float fSideways = GameMath::Clamp(-fAcross * 13.0f, -fHold, fHold);
	fAcross += fSideways * fSeconds;
	if(GameMath::Abs(fAcross) > 2.5f)
	{
		fAhead -= fAhead * 0.10f * fSeconds * GameMath::Min(GameMath::Abs(fAcross) * 0.2f, 1.5f);	//Sliding costs speed.
	}
	const bool bSpins = this->fThrottle > 0.8f && fAhead > 0.5f && fAhead < 9.0f;
	this->fSlide = this->bFlying ? 0.0f : GameMath::Max(GameMath::Max(GameMath::Abs(fAcross) - 1.3f, 0.0f), bSpins ? 2.0f : (this->fBrake > 0.95f && fAhead > 12.0f) ? 1.2f : 0.0f);

	this->vSpeed = vFront * fAhead + vSide * fAcross;
	this->vPlace.fX += this->vSpeed.fX * fSeconds;
	this->vPlace.fZ += this->vSpeed.fY * fSeconds;
	pTrack->Locate(this->vPlace.fX, this->vPlace.fZ, this->Where.iPoint, &this->Where);
	pPoint = pTrack->Point(this->Where.iPoint);

	//The rail, or the wall of a tunnel: it goes back from it, and along it with less speed.
	if(GameMath::Abs(this->Where.fAcross) > pPoint->fLimit)
	{
		const float fWall = (this->Where.fAcross > 0.0f) ? 1.0f : -1.0f;
		const Vector2 vRight = Vector2(pPoint->vRight.fX, pPoint->vRight.fZ).Normalized();
		const float fOut = (GameMath::Abs(this->Where.fAcross) - pPoint->fLimit) * fWall;
		this->vPlace.fX -= vRight.fX * fOut;
		this->vPlace.fZ -= vRight.fY * fOut;
		const float fInto = this->vSpeed.Dot(vRight) * fWall;
		if(fInto > 0.0f)
		{
			this->vSpeed = this->vSpeed - vRight * (fInto * fWall * 1.25f);
			this->vSpeed = this->vSpeed * (1.0f - GameMath::Min(fInto * 0.025f, 0.35f));
			//The front goes along the rail.
			const float fAlong = GameMath::WrapAngle(pPoint->fYaw - this->fYaw);
			if(GameMath::Abs(fAlong) < 1.2f)
			{
				this->fYaw += fAlong * GameMath::Min(fInto * 0.06f, 0.5f);
			}
			this->Hit(this->ToWorld(Vector3(0.0f, 0.4f, 0.8f)) + Vector3(vRight.fX, 0.0f, vRight.fY) * (fWall * 1.0f), fInto);
		}
		this->vSpeed = this->vSpeed * (1.0f - 0.35f * fSeconds);
	}

	//Up and down. It leaves the ground when that falls away faster than the car does.
	this->fRise -= GRAVITY * 1.4f * fSeconds;
	this->vPlace.fY += this->fRise * fSeconds;
	const float fGround = this->Where.fHeight;
	this->bFlying = this->vPlace.fY > fGround + 0.05f;
	if(this->vPlace.fY <= fGround)
	{
		const float fClimb = (fGround - this->vPlace.fY) / fSeconds + this->fRise;
		if(this->fRise < -5.0f)
		{
			this->fDive += 0.04f;
		}
		this->fRise = GameMath::Clamp(fClimb, -20.0f, 12.0f);
		this->vPlace.fY = fGround;
	}
	this->vUp = (this->vUp + (this->Where.vUp - this->vUp) * GameMath::Min(fSeconds * (this->bFlying ? 1.0f : 14.0f), 1.0f)).Normalized();

	//The springs.
	const float fSoft = GameMath::Min(fSeconds * 7.0f, 1.0f);
	const float fChange = (fAhead - fBefore) / fSeconds;
	this->fLean += (GameMath::Clamp(fSideways * 0.0040f, -0.075f, 0.075f) - this->fLean) * fSoft;
	this->fDive += (GameMath::Clamp(-fChange * 0.0030f, -0.04f, 0.05f) - this->fDive) * fSoft;
	this->fSpin = GameMath::WrapAngle(this->fSpin + (bSpins ? 14.0f : fAhead) / WHEEL_RADIUS * fSeconds);

	//How far it is.
	const float fLength = pTrack->Length();
	const float fNow = ((float)this->Where.iPoint + this->Where.fPart) * pTrack->Piece();
	float fStep = fNow - (this->fTotal - fLength * (float)GameMath::Floor(this->fTotal / fLength));
	fStep = (fStep > fLength * 0.5f) ? fStep - fLength : (fStep < -fLength * 0.5f) ? fStep + fLength : fStep;
	this->fTotal += fStep;
	this->fStuck = (GameMath::Abs(fAhead) < 1.5f) ? this->fStuck + fSeconds : 0.0f;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RacerCar::Think(const RacerTrack *pTrack, const RacerCar *pCars, int iCars, float fSeconds)
{
	const float fSpeed = this->Speed();
	const Vector2 vFront = this->Forward();

	//Another car in the way: to the side of it where there is more room.
	float fDodgeTo = 0.0f;
	float fSlower = 100.0f;
	for(int iCar = 0; iCar < iCars; iCar++)
	{
		const RacerCar *pOther = &pCars[iCar];
		const Vector2 vTo(pOther->vPlace.fX - this->vPlace.fX, pOther->vPlace.fZ - this->vPlace.fZ);
		const float fAhead = vTo.Dot(vFront);
		const float fSide = vTo.fX * vFront.fY - vTo.fY * vFront.fX;
		const float fCloser = fSpeed - pOther->Speed();
		if(pOther == this || fAhead < -3.0f || fAhead > 9.0f + GameMath::Max(fCloser, 0.0f) * 1.6f || GameMath::Abs(fSide) > 3.0f)
		{
			continue;
		}
		const float fRight = pOther->Where.fAcross + 2.9f;
		const float fLeft = pOther->Where.fAcross - 2.9f;
		const float fRoom = pTrack->Point(this->Where.iPoint)->fWidth - 1.1f;
		const bool bRight = (fRight < fRoom) && (fSide < 0.0f || fLeft < -fRoom);
		fDodgeTo = bRight ? 3.0f : -3.0f;
		if(fAhead > 3.5f && fAhead < 8.0f && GameMath::Abs(fSide) < 1.7f)
		{
			fSlower = GameMath::Min(fSlower, pOther->Speed() + 1.0f);
		}
	}
	this->fDodge = Towards(this->fDodge, fDodgeTo, fSeconds * 3.5f);

	const int iAhead = 2 + (int)(fSpeed * 0.42f / pTrack->Piece());
	const TRACKPOINT *pGoal = pTrack->Point(this->Where.iPoint + iAhead);
	const float fRoom = pGoal->fWidth - 1.2f;
	const float fAcross = GameMath::Clamp(pGoal->fLine + this->fLane + this->fDodge, -fRoom, fRoom);
	const Vector3 vGoal = pGoal->vPlace + pGoal->vRight * fAcross;
	const float fOff = GameMath::WrapAngle(GameMath::Atan2(vGoal.fX - this->vPlace.fX, vGoal.fZ - this->vPlace.fZ) - this->fYaw);
	//The turn that goes through that place, and the wheels for it.
	const float fDistance = GameMath::Max((float)iAhead * pTrack->Piece(), 4.0f);
	const float fNeeded = 2.0f * GameMath::Sin(fOff) / fDistance * WHEEL_BASE;
	this->fWheelTurn = GameMath::Clamp(fNeeded * (1.0f + fSpeed * 0.062f) / 0.62f * 1.15f, -1.0f, 1.0f);

	const TRACKPOINT *pSoon = pTrack->Point(this->Where.iPoint + 1 + (int)(fSpeed * 0.10f / pTrack->Piece()));
	const float fGoal = GameMath::Min(pSoon->fSpeed * this->fSkill, fSlower);
	this->fThrottle = GameMath::Clamp((fGoal - fSpeed) * 0.5f + 0.35f, 0.0f, 1.0f);
	this->fBrake = GameMath::Clamp((fSpeed - fGoal - 0.6f) * 0.35f, 0.0f, 1.0f);
	this->bHandBrake = false;
	this->bReverse = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

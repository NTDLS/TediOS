////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERCAR_H_
#define _RACER_RACERCAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RacerCar: one car, how it drives, and the driver of those that the player does not drive. All cars obey the same rules: the tires can
        only hold so much, then the car slides.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RacerTrack.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CAR_GEARS		6

class RacerCar {
public:
	RacerCar(void) {}			//Race sets all of it.

	void Place(const RacerTrack *pTrack, float fDistance, float fAcross);	//Stands on the road there. fDistance is from the start line.
	void Drive(const RacerTrack *pTrack, float fSeconds);					//Moves it for a short time, with the controls as they are.
	//Sets the controls like a good driver. pCars are all of them, also this one.
	void Think(const RacerTrack *pTrack, const RacerCar *pCars, int iCars, float fSeconds);

	Vector2 Forward(void) const { return Vector2(GameMath::Sin(this->fYaw), GameMath::Cos(this->fYaw)); }
	float Speed(void) const { return this->vSpeed.Length(); }				//Meters per second.
	//From the car to the world: to its right, up, and to its front.
	Vector3 ToWorld(const Vector3 &vPlace) const;
	Vector3 Turned(const Vector3 &vDirection) const;

	//The controls.
	float fThrottle;			//0 to 1
	float fBrake;
	float fWheelTurn;			//-1 is left, 1 is right.
	bool bHandBrake;
	bool bReverse;

	Vector3 vPlace;				//The middle, on the ground.
	Vector2 vSpeed;				//X and Z
	float fRise;				//The speed up.
	float fYaw;
	float fYawRate;
	float fSteer;				//What the wheels do: they need some time.
	Vector3 vUp;				//Of the ground, a bit later.
	float fLean;				//The body on its springs, to the side and to the front.
	float fDive;
	float fSpin;				//The angle of the wheels.
	int iGear;					//From 1. 0 is backwards.
	float fRevs;				//0 to 1
	TRACKPLACE Where;
	bool bOnRoad;
	bool bFlying;
	float fSlide;				//How fast it slides to the side, or spins its wheels.
	float fContact;				//How hard it hit something, since Race looked the last time.
	Vector3 vContact;
	float fSlipStream;			//0 to 1, behind another car.

	float fTotal;				//Meters since the start line of the first round.
	float fHardest;				//The furthest it was: going back over the line does not count.
	int iLap;					//From 1, 0 before the start line.
	float fLapTime;
	float fBestLap;				//0 if there is none.
	float fLastLap;
	int iRank;					//From 1.
	bool bFinished;
	float fFinishTime;

	float fSkill;				//1 drives as fast as the curves allow.
	float fLane;				//Where it likes to be, next to the fastest line.
	float fDodge;				//To the side, past another car.
	float fStuck;				//Seconds without moving.
	int iPaint;

private:
	void Hit(const Vector3 &vAt, float fHow);
	float Ground(const RacerTrack *pTrack, Vector3 *pUp);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

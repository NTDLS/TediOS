////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACE_H_
#define _RACER_RACE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Race: the cars on the track, their order and times, and what they leave behind: smoke, sparks and the marks of their tires.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RacerCar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RACE_CARS		8
#define PLAYER			0

#define MAX_PUFFS		260
#define PUFF_SMOKE		0
#define PUFF_DUST		1
#define PUFF_SPARK		2

typedef struct _tag_Puff {
	_tag_Puff(void) {}
	Vector3 vPlace;
	Vector3 vSpeed;
	float fSize;
	float fAge;					//0 to 1, then it is gone.
	float fAging;				//For each second.
	int iKind;
} PUFF;

#define MAX_MARKS		700

typedef struct _tag_Tire_Mark {
	_tag_Tire_Mark(void) {}
	Vector3 vCorners[4];
	float fStrength;			//0 if it is not used.
} TIREMARK;

#define RACE_COUNTDOWN	0
#define RACE_RUNNING	1
#define RACE_OVER		2		//The player has finished. The others go on.

class Race {
public:
	Race(void);

	//iLaps 0 is a race that does not end, with the computer in all cars: for the title.
	void Start(const RacerTrack *pTrack, int iLaps, int iCars, int iLevel);
	void Update(float fSeconds);
	void PutBack(int iCar);		//On the road, like after an accident.

	RacerCar Cars[RACE_CARS];
	int iCars;
	int iLaps;
	int iState;					//RACE_*
	float fTime;				//Since the start, negative before it.
	bool bShow;					//The computer also drives the car of the player.
	int iOrder[RACE_CARS];		//The cars, the first one first.

	PUFF Puffs[MAX_PUFFS];
	TIREMARK Marks[MAX_MARKS];
	int iNextMark;

	static const char *DriverName(int iCar);

private:
	void Step(float fSeconds);
	void Collide(RacerCar *pA, RacerCar *pB);
	void CountLap(RacerCar *pCar, float fSeconds);
	void SortCars(void);
	void LeaveTraces(int iCar, float fSeconds);
	void AddPuff(const Vector3 &vPlace, const Vector3 &vSpeed, float fSize, float fSeconds, int iKind);

	const RacerTrack *pTrack;
	float fLeft;				//Time that is too short for a step.
	int iNextPuff;
	Vector3 vLastMark[RACE_CARS][2][2];	//The edges of the last mark of both rear tires.
	bool bMarking[RACE_CARS];
	float fPuffWait[RACE_CARS];
	Random Chance;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

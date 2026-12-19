////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_CARMODEL_H_
#define _RACER_CARMODEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CarModel: the shape of a car, made of rounded rings along its length, and of a wheel. All cars have the same shape, with other colors.
        The middle of the car is at 0, its front to Z, and the road at height 0.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game3D/Math3D.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PART_PAINT		0
#define PART_STRIPE		1
#define PART_GLASS		2
#define PART_BLACK		3
#define PART_HEADLIGHT	4
#define PART_TAILLIGHT	5
#define PART_RIM		6
#define PART_TIRE		7
#define PART_COUNT		8

#define MODEL_MAX_CORNERS	900
#define MODEL_MAX_SIDES		1300

#define WHEEL_RADIUS	0.345f
#define WHEEL_SIDE		0.86f		//From the middle of the car.
#define WHEEL_FRONT		1.32f
#define WHEEL_REAR		1.36f		//Behind the middle.

typedef struct _tag_Model_Corner {
	_tag_Model_Corner(void) {}
	Vector3 vPlace;
	Vector3 vNormal;
} MODELCORNER;

typedef struct _tag_Model_Side {
	_tag_Model_Side(void) {}
	short iCorners[3];
	short iPart;					//PART_*
	Vector3 vNormal;
} MODELSIDE;

class CarModel {
public:
	CarModel(void) { this->iCorners = this->iSides = 0; }

	void CreateBody(void);
	void CreateWheel(void);			//Its outside is to the right.

	MODELCORNER Corners[MODEL_MAX_CORNERS];
	MODELSIDE Sides[MODEL_MAX_SIDES];
	int iCorners;
	int iSides;

private:
	int AddCorner(const Vector3 &vPlace);
	void AddSide(int iA, int iB, int iC, int iPart, const Vector3 &vInside);	//vInside: any place on the inner side.
	void AddFour(int iA, int iB, int iC, int iD, int iPart, const Vector3 &vInside);
	void AddBox(const Vector3 &vCenter, const Vector3 &vSize, int iPart);
	void AddDisk(const Vector3 &vCenter, float fRadius, float fOut, int iPart);
	void Finish(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

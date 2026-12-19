////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERTRACK_H_
#define _RACER_RACERTRACK_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RacerTrack: the road and the landscape around it. The road is a smooth closed line through some points, cut in pieces of
        about four meters. The landscape is calculated from noise, and goes down or up to the road near it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RacerArt.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TRACK_MAX_POINTS	1100
#define TRACK_PIECE			4.0f	//Meters, about.
#define TRACK_ACROSS		11		//Corners from one side of the road to the other.
#define TRACK_VERGE			5.5f	//From the edge of the road to the rail.
#define TRACK_COUNT			THEME_COUNT

#define GROUND_CELLS		144		//On a side.
#define GROUND_CELL			12.0f	//Meters.
#define GROUND_BLOCK		8		//Cells on a side that are drawn or left out together.

#define MAX_TREES			3600
#define MAX_LAMPS			160
#define MAX_QUADS			9000
#define MAX_BALLOONS		5

//The constructors do nothing. They are here because the compiler makes its own ones without SSE, which do not fit the rest.
typedef struct _tag_Track_Point {
	_tag_Track_Point(void) {}
	Vector3 vPlace;				//The middle of the road.
	Vector3 vForward;
	Vector3 vRight;				//Not level in a curve.
	Vector3 vUp;
	float fYaw;
	float fCurve;				//1 / radius, to the right is positive.
	float fWidth;				//From the middle to the edge.
	float fLimit;				//How far from the middle the middle of a car can be.
	float fLine;				//The fastest way through: meters to the right of the middle.
	float fSpeed;				//That a car can have there, with the curves after it in mind.
	bool bTunnel;
	bool bKerb;
	Vector3 vAcross[TRACK_ACROSS];
	LIGHTCOLOR Light[TRACK_ACROSS];
} TRACKPOINT;

//Where something is on the road.
typedef struct _tag_Track_Place {
	_tag_Track_Place(void) {}
	int iPoint;
	float fPart;				//From that point to the next one, 0 to 1.
	float fAcross;				//Meters to the right of the middle.
	float fHeight;				//Of the ground there.
	Vector3 vUp;				//The direction away from the ground.
} TRACKPLACE;

typedef struct _tag_Tree {
	_tag_Tree(void) {}
	Vector3 vPlace;
	float fWidth;
	float fHeight;
	int iKind;
	LIGHTCOLOR Light;
} TREE;

//Rails, houses, tunnels and everything else with flat sides.
typedef struct _tag_Wall_Quad {
	_tag_Wall_Quad(void) {}
	Vector3 vCorners[4];
	float fU[4];
	float fV[4];
	LIGHTCOLOR Light;
	Vector3 vCenter;
	float fRadius;
	int iTexture;
	bool bHoles;
} WALLQUAD;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RacerTrack {
public:
	RacerTrack(void);
	~RacerTrack(void);

	bool Create(int iTrack);
	int Number(void) const { return this->iTrack; }
	const THEME *Look(void) const { return RacerArt::Theme(this->iTrack); }

	int Points(void) const { return this->iPoints; }
	const TRACKPOINT *Point(int iPoint) const { return &this->pPoints[(iPoint + this->iPoints) % this->iPoints]; }
	float Piece(void) const { return this->fPiece; }			//The distance between two points.
	float Length(void) const { return this->fPiece * (float)this->iPoints; }

	//iNear is a point that it was near to before, -1 to search all of them.
	void Locate(float fX, float fZ, int iNear, TRACKPLACE *pOut) const;
	Vector3 At(float fDistance, float fAcross) const;			//A place on the road, from the start.
	float GroundAt(float fX, float fZ) const;					//The landscape, not the road.

	//For RacerScene.
	const Vector3 &SunDirection(void) const { return this->vSun; }
	float GroundHeight(int iX, int iZ) const { return this->pHeights[iZ * (GROUND_CELLS + 1) + iX]; }
	const LIGHTCOLOR *GroundLight(int iX, int iZ) const { return &this->pLights[iZ * (GROUND_CELLS + 1) + iX]; }
	bool IsRock(int iX, int iZ) const { return this->pRock[iZ * GROUND_CELLS + iX] != 0; }
	static float GroundPlace(int iCell) { return ((float)iCell - (float)GROUND_CELLS * 0.5f) * GROUND_CELL; }
	float WaterLevel(void) const { return this->fWater; }		//Below everything if there is none.

	int iTrees;
	TREE *pTrees;
	int iQuads;
	WALLQUAD *pQuads;
	int iLamps;
	Vector3 vLamps[MAX_LAMPS];
	Vector3 vBalloons[MAX_BALLOONS];

private:
	RacerTrack(const RacerTrack &);
	RacerTrack &operator=(const RacerTrack &);

	void MakeLine(void);
	void MakeRacingLine(void);
	void MakeGround(void);
	float NaturalHeight(float fX, float fZ) const;
	bool IsInShadow(const Vector3 &vPlace) const;
	LIGHTCOLOR LightOn(const Vector3 &vNormal, bool bShadow) const;
	void MakeRoad(void);
	void MakeRails(void);
	void MakeTunnel(int iFrom, int iTo);
	void MakeStart(void);
	void MakeLamps(void);
	void MakeCity(void);
	void MakeTrees(void);
	bool IsFree(float fX, float fZ, float fFromRoad) const;	//Nothing of the road is closer than that.
	WALLQUAD *AddQuad(const Vector3 &vA, const Vector3 &vB, const Vector3 &vC, const Vector3 &vD, float fU, float fV, int iTexture,
		const LIGHTCOLOR &Light);
	void AddBox(const Vector3 &vBottom, const Vector3 &vRight, const Vector3 &vForward, float fHeight, float fU, float fV, int iTexture, int iRoof);

	int iTrack;
	TRACKPOINT *pPoints;
	int iPoints;
	float fPiece;
	float *pHeights;
	LIGHTCOLOR *pLights;
	byte *pRock;
	Vector3 vSun;
	float fWater;
	Random Chance;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

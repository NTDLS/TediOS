////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERSCENE_H_
#define _RACER_RACERSCENE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RacerScene: draws the track, the landscape and the cars from any place, with a Raster.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "CarModel.h"
#include "Race.h"
#include "Raster.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Race_Camera {
	_tag_Race_Camera(void) {}
	Vector3 vPlace;
	float fYaw;
	float fPitch;
	float fRoll;
	float fFieldOfView;
	int iHiddenCar;				//The one that the camera is in, -1 for none.
	float fFar;					//Meters. Less for the mirror.
	bool bSimple;				//Without reflections and other small things.
} RACECAMERA;

#define MAX_HEADLIGHTS	4

class RacerScene {
public:
	RacerScene(void);

	bool Load(int iTrack);		//Makes the track and its pictures.
	const RacerTrack *Track(void) const { return &this->Road; }

	//Into pPixels, with all CPUs. fClock is the time, for what moves by itself.
	void Draw(Raster *pRaster, WorkerPool *pPool, uint *pPixels, int iWidth, int iHeight, const RACECAMERA *pCamera, const Race *pRace, float fClock);
	static uint PaintColor(int iPaint);

private:
	void FindHeadlights(const Race *pRace);
	void AddHeadlights(const Vector3 &vPlace, float *pRed, float *pGreen, float *pBlue) const;
	void DrawSky(void);
	void DrawGround(void);
	void DrawWater(float fClock);
	void DrawRoad(void);
	void DrawWalls(void);
	void DrawTrees(void);
	void DrawLamps(void);
	void DrawBalloons(float fClock);
	void DrawCar(const RacerCar *pCar);
	void DrawModel(const CarModel *pModel, const Vector3 *pAxes, const Vector3 &vPlace, const RacerCar *pCar, const LIGHTCOLOR &Sky, const LIGHTCOLOR &Sun);
	void DrawShadow(const RacerCar *pCar);
	void DrawTraces(const Race *pRace);
	const MipTexture *Picture(int iTexture) const { return this->Art.Get(iTexture); }

	RacerArt Art;
	RacerTrack Road;
	CarModel Body;
	CarModel Wheel;

	//While it draws.
	Raster *pRaster;
	const RACECAMERA *pCamera;
	const THEME *pTheme;
	Vector3 vHeadlights[MAX_HEADLIGHTS];
	Vector2 vHeadlightsTo[MAX_HEADLIGHTS];	//Where they shine.
	int iHeadlights;
	RASTERPOINT GroundPoints[(GROUND_BLOCK + 1) * (GROUND_BLOCK + 1)];
	RASTERPOINT ModelPoints[MODEL_MAX_CORNERS];
	float fShine[MODEL_MAX_CORNERS];
	short iTreeNext[MAX_TREES];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

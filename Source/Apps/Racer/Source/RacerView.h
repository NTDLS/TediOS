////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERVIEW_H_
#define _RACER_RACERVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RacerView: the racing game on the screen: the title with its choices, the race with the instruments, the cameras and the keys.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Game/Game.h"
#include "RacerScene.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VIEW_SIZES		4
#define CAMERA_COUNT	4

class RacerView : public GameView {
public:
	RacerView(void);

	//For the menu of the form.
	void ShowTitle(void);
	void StartRace(void);
	void TogglePause(void);
	bool IsPlaying(void) { return this->iMode == MODE_RACE; }
	bool IsPaused(void) { return this->bPaused; }
	void NextCamera(void);
	void ToggleMirror(void);
	bool HasMirror(void) { return this->bMirror; }
	void ToggleDetails(void) { this->bDetails = !this->bDetails; }
	bool HasDetails(void) { return this->bDetails; }
	void SetSize(int iSize);					//Of the picture, 0 to VIEW_SIZES - 1.
	int Size(void) { return this->iSize; }
	static const char *SizeText(int iSize);

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);

private:
	enum { MODE_TITLE, MODE_RACE };
	enum { CHOICE_TRACK, CHOICE_LEVEL, CHOICE_LAPS, CHOICE_CARS, CHOICE_START, CHOICE_COUNT };

	void LoadTrack(void);
	void Change(int iChoice, int iStep);
	Rect ChoiceRect(int iChoice);
	void ReadKeys(float fSeconds);
	void MoveCamera(float fSeconds);
	void FollowCar(const RacerCar *pCar, float fSeconds);
	void WatchCar(const RacerCar *pCar, float fSeconds);
	void SaveBestLap(void);

	void DrawFlare(void);
	void DrawMirror(Painter *pPainter);
	void DrawTitle(Painter *pPainter);
	void DrawInstruments(Painter *pPainter);
	void DrawDial(Painter *pPainter, int iX, int iY, int iRadius);
	void DrawMap(Painter *pPainter, const Rect &rArea);
	void DrawStartLights(Painter *pPainter);
	void DrawResults(Painter *pPainter);
	void DrawDetails(Painter *pPainter);
	int DrawShadowed(Painter *pPainter, int iX, int iY, const char *sText, uint uColor, int iScale);
	void DrawCentered(Painter *pPainter, int iY, const char *sText, uint uColor, int iScale);
	void AddDisk(int iX, int iY, int iRadius, uint uColor, float fStrength, bool bRing);
	void DimDisk(int iX, int iY, int iRadius, uint uLeft);

	RacerScene Scene;
	Race Game;
	Raster Picture;
	Raster MirrorPicture;
	WorkerPool Pool;
	uint *pMirror;							//The pixels of the mirror.
	int iMirrorWidth;
	int iMirrorHeight;

	int iMode;
	bool bPaused;
	bool bReady;							//The track is made.
	int iLoad;								//Counts down to LoadTrack(): the picture says so first.
	bool bStartAfterLoad;
	int iLoadedTrack;
	const char *sError;

	int iChoice;
	int iTrack;
	int iLevel;
	int iLaps;
	int iCars;
	int iSize;
	int iCamera;
	bool bMirror;
	bool bDetails;

	RACECAMERA Camera;
	float fClock;
	float fCameraYaw;
	bool bCameraJump;						//It starts at a new place.
	int iWatchPoint;						//Where the camera beside the road stands.
	float fWatchTime;
	int iWatchedCar;
	float fFlare;							//How much of the sun one can see.
	float fMessage;							//Seconds that sMessage is still displayed.
	char sMessage[48];
	float fSteerKeys;
	bool bBestLap;							//The last lap was the best one ever.
	float fSceneTime;						//Milliseconds for the last pictures.
	AppSettings Saved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

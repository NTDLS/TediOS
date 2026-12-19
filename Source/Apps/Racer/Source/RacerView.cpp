////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RACER_RACERVIEW_CPP_
#define _RACER_RACERVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RacerView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")
#pragma GCC target ("sse2,fpmath=sse")

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "RacerView.h"
//TEMP
static char gLog[9][140];
extern int gPutBacks;
static void RunRaces(RacerScene *pScene, Race *pGame)
{
	static const int iLevels[3] = { 0, 1, 3 };
	for(int i = 0; i < 9; i++)
	{
		if(i % 3 == 0) pScene->Load(i / 3);
		gPutBacks = 0;
		pGame->Start(pScene->Track(), 2, 8, iLevels[i % 3]);
		pGame->bShow = true;
		int iOff = 0, iDone = 0, iSpin = 0;
		float fTop = 0.0f;
		for(int iFrame = 0; iFrame < 60 * 260 && iDone < 8; iFrame++)
		{
			pGame->Update(1.0f / 60.0f);
			iDone = 0;
			for(int c = 0; c < 8; c++)
			{
				const RacerCar *p = &pGame->Cars[c];
				iDone += p->bFinished; iOff += !p->bOnRoad && !p->bFinished; iSpin += p->fSlide > 2.0f && !p->bFinished; fTop = GameMath::Max(fTop, p->Speed());
			}
		}
		const RacerCar *a = &pGame->Cars[pGame->iOrder[0]], *b = &pGame->Cars[pGame->iOrder[7]];
		float fBest = 999.0f;
		for(int c = 0; c < 8; c++) if(pGame->Cars[c].fBestLap > 0.0f) fBest = GameMath::Min(fBest, pGame->Cars[c].fBestLap);
		snprintf(gLog[i], 140, "track %d (%d m) level %d: done %d, first %d s, last %d s, best lap %d, top %d km/h, off %d s, slide %d s, back %d", i / 3, (int)pScene->Track()->Length(), iLevels[i % 3], iDone,
			(int)a->fFinishTime, (int)b->fFinishTime, (int)fBest, (int)(fTop * 3.6f), iOff / 60, iSpin / 60, gPutBacks);
	}
}
//TEMP END

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_LIGHT		RGB(255, 255, 255)
#define COLOR_DIM		RGB(170, 180, 195)
#define COLOR_GOLD		RGB(255, 210, 80)
#define COLOR_GOOD		RGB(120, 240, 130)
#define COLOR_BAD		RGB(255, 90, 80)

static const struct {
	const char *sText;
	int iWidth;
	int iHeight;
} gSizes[VIEW_SIZES] = { { "480 x 300", 480, 300 }, { "640 x 400", 640, 400 }, { "960 x 600", 960, 600 }, { "1280 x 800", 1280, 800 } };

static const char *gLevels[4] = { "Easy", "Normal", "Hard", "Champion" };
static const int gLapChoices[4] = { 1, 3, 5, 10 };
static const char *gCameras[CAMERA_COUNT] = { "Behind the car", "Far behind", "On the hood", "In front" };

//Like "1:23.45".
static void TimeText(char *sOut, int iSize, float fSeconds)
{
	const int iHundredths = (int)(fSeconds * 100.0f);
	if(fSeconds <= 0.0f)
	{
		snprintf(sOut, iSize, "-:--.--");
		return;
	}
	snprintf(sOut, iSize, "%d:%02d.%02d", iHundredths / 6000, iHundredths / 100 % 60, iHundredths % 100);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RacerView::RacerView(void) : Saved("Racer")
{
	this->pMirror = NULL;
	this->iMirrorWidth = this->iMirrorHeight = 0;
	this->iMode = MODE_TITLE;
	this->bPaused = false;
	this->bReady = false;
	this->bStartAfterLoad = false;
	this->iLoad = 3;
	this->iLoadedTrack = -1;
	this->sError = NULL;
	this->iChoice = CHOICE_START;
	this->iTrack = GameMath::Clamp(this->Saved.Get("track", 0), 0, TRACK_COUNT - 1);
	this->iLevel = GameMath::Clamp(this->Saved.Get("level", 1), 0, 3);
	this->iLaps = GameMath::Clamp(this->Saved.Get("laps", 1), 0, 3);
	this->iCars = GameMath::Clamp(this->Saved.Get("cars", RACE_CARS), 1, RACE_CARS);
	this->iCamera = GameMath::Clamp(this->Saved.Get("camera", 0), 0, CAMERA_COUNT - 1);
	this->bMirror = this->Saved.Get("mirror", 1) != 0;
	this->bDetails = false;
	memset(&this->Camera, 0, sizeof(this->Camera));
	this->fClock = this->fCameraYaw = this->fWatchTime = this->fFlare = this->fMessage = this->fSteerKeys = this->fSceneTime = 0.0f;
	this->bCameraJump = true;
	this->iWatchPoint = -1;
	this->iWatchedCar = 1;
	this->bBestLap = false;
	this->sMessage[0] = '\0';
	this->SetSize(GameMath::Clamp(this->Saved.Get("size", 2), 0, VIEW_SIZES - 1));
}

const char *RacerView::SizeText(int iSize)
{
	return gSizes[iSize].sText;
}

void RacerView::SetSize(int iSize)
{
	this->iSize = iSize;
	this->SetResolution(gSizes[iSize].iWidth, gSizes[iSize].iHeight);
	delete [] this->pMirror;
	this->iMirrorWidth = gSizes[iSize].iWidth * 5 / 16 & ~1;
	this->iMirrorHeight = this->iMirrorWidth * 7 / 30;
	this->pMirror = new uint[this->iMirrorWidth * this->iMirrorHeight];
	this->Saved.Set("size", iSize);
	this->Saved.Save();
}

void RacerView::NextCamera(void)
{
	this->iCamera = (this->iCamera + 1) % CAMERA_COUNT;
	this->bCameraJump = true;
	snprintf(this->sMessage, sizeof(this->sMessage), "%s", gCameras[this->iCamera]);
	this->fMessage = 1.2f;
	this->Saved.Set("camera", this->iCamera);
	this->Saved.Save();
}

void RacerView::ToggleMirror(void)
{
	this->bMirror = !this->bMirror;
	this->Saved.Set("mirror", this->bMirror);
	this->Saved.Save();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A race that only the computer drives, behind the title.
void RacerView::ShowTitle(void)
{
	this->iMode = MODE_TITLE;
	this->bPaused = false;
	this->bCameraJump = true;
	this->iWatchPoint = -1;
	this->fMessage = 0.0f;
	if(this->bReady)
	{
		this->Game.Start(this->Scene.Track(), 0, RACE_CARS, 2);
	}
}

void RacerView::StartRace(void)
{
	if(!this->bReady || this->iLoadedTrack != this->iTrack)
	{
		this->bStartAfterLoad = true;
		return;
	}
	this->iMode = MODE_RACE;
	this->bPaused = false;
	this->bCameraJump = true;
	this->bBestLap = false;
	this->fSteerKeys = 0.0f;
	this->fMessage = 0.0f;
	this->Game.Start(this->Scene.Track(), gLapChoices[this->iLaps], this->iCars, this->iLevel);
}

void RacerView::TogglePause(void)
{
	if(this->iMode == MODE_RACE)
	{
		this->bPaused = !this->bPaused;
	}
}

void RacerView::LoadTrack(void)
{
	this->bReady = this->Scene.Load(this->iTrack);
	this->iLoadedTrack = this->iTrack;
	this->sError = this->bReady ? NULL : "There is not enough memory.";
	this->ShowTitle();
	if(this->bStartAfterLoad && this->bReady)
	{
		this->bStartAfterLoad = false;
		this->StartRace();
	}
}

void RacerView::Change(int iChoice, int iStep)
{
	switch(iChoice)
	{
		case CHOICE_TRACK:
			this->iTrack = (this->iTrack + iStep + TRACK_COUNT) % TRACK_COUNT;
			this->iLoad = 24;		//Not while one still goes through them.
			this->Saved.Set("track", this->iTrack);
			break;
		case CHOICE_LEVEL:
			this->iLevel = (this->iLevel + iStep + 4) % 4;
			this->Saved.Set("level", this->iLevel);
			break;
		case CHOICE_LAPS:
			this->iLaps = (this->iLaps + iStep + 4) % 4;
			this->Saved.Set("laps", this->iLaps);
			break;
		case CHOICE_CARS:
			this->iCars = (this->iCars - 1 + iStep + RACE_CARS) % RACE_CARS + 1;
			this->Saved.Set("cars", this->iCars);
			break;
		case CHOICE_START:
			this->StartRace();
			break;
	}
	this->Saved.Save();
}

bool RacerView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_ALT | KEYMOD_CTRL))
	{
		return false;
	}
	if(this->iMode == MODE_TITLE)
	{
		switch(pKey->uKey)
		{
			case KEY_ARROWUP: this->iChoice = (this->iChoice + CHOICE_COUNT - 1) % CHOICE_COUNT; return true;
			case KEY_ARROWDOWN: this->iChoice = (this->iChoice + 1) % CHOICE_COUNT; return true;
			case KEY_ARROWLEFT: if(this->iChoice != CHOICE_START) this->Change(this->iChoice, -1); return true;
			case KEY_ARROWRIGHT: if(this->iChoice != CHOICE_START) this->Change(this->iChoice, 1); return true;
			case KEY_RETURN:
			case KEY_SPACE: this->Change((this->iChoice == CHOICE_START || pKey->uKey == KEY_RETURN) ? CHOICE_START : this->iChoice, 1); return true;
		}
	}
	else{
		const bool bOver = this->Game.iState == RACE_OVER;
		switch(pKey->uKey)
		{
			case KEY_ESCAPE: if(bOver) this->ShowTitle(); else this->TogglePause(); return true;
			case KEY_P: this->TogglePause(); return true;
			case KEY_RETURN:
				if(bOver)
				{
					this->StartRace();
				}
				else if(this->bPaused)
				{
					this->TogglePause();
				}
				return true;
			case KEY_Q: if(this->bPaused) this->ShowTitle(); return true;
			case KEY_R:
				if(!this->bPaused && this->Game.iState == RACE_RUNNING)
				{
					this->Game.PutBack(PLAYER);
					this->bCameraJump = true;
				}
				return true;
			case KEY_SPACE:
			case KEY_ARROWUP: case KEY_ARROWDOWN: case KEY_ARROWLEFT: case KEY_ARROWRIGHT: return true;
		}
	}
	switch(pKey->uKey)
	{
		case KEY_C: this->NextCamera(); return true;
		case KEY_T: this->Game.bShow = true; return true;	//TEMP
		case KEY_Y: RunRaces(&this->Scene, &this->Game); this->iLoadedTrack = 2; return true;	//TEMP
		case KEY_M: this->ToggleMirror(); return true;
		case KEY_F: this->ToggleDetails(); return true;
	}
	return GameView::OnKeyDown(pKey);
}

void RacerView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const int iX = this->ToViewX(pMouse->iX);
	const int iY = this->ToViewY(pMouse->iY);
	for(int iAt = 0; iAt < CHOICE_COUNT && this->iMode == MODE_TITLE; iAt++)
	{
		const Rect rChoice = this->ChoiceRect(iAt);
		if(iX >= rChoice.iX && iX < rChoice.Right() && iY >= rChoice.iY && iY < rChoice.Bottom())
		{
			this->iChoice = iAt;
			this->Change(iAt, (iX < rChoice.iX + rChoice.iWidth / 2) ? -1 : 1);
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Arrow keys or W A S D. They are all or nothing: the wheels turn slower the faster it goes, and go back by themselves.
void RacerView::ReadKeys(float fSeconds)
{
	RacerCar *pCar = &this->Game.Cars[PLAYER];
	const bool bUp = this->IsKeyDown(KEY_ARROWUP) || this->IsKeyDown(KEY_W);
	const bool bDown = this->IsKeyDown(KEY_ARROWDOWN) || this->IsKeyDown(KEY_S);
	const bool bLeft = this->IsKeyDown(KEY_ARROWLEFT) || this->IsKeyDown(KEY_A);
	const bool bRight = this->IsKeyDown(KEY_ARROWRIGHT) || this->IsKeyDown(KEY_D);
	const float fGoal = (bRight ? 1.0f : 0.0f) - (bLeft ? 1.0f : 0.0f);
	const float fStep = fSeconds * ((fGoal == 0.0f || fGoal * this->fSteerKeys < 0.0f) ? 6.5f : 3.6f);
	this->fSteerKeys = (this->fSteerKeys < fGoal) ? GameMath::Min(this->fSteerKeys + fStep, fGoal) : GameMath::Max(this->fSteerKeys - fStep, fGoal);
	pCar->fWheelTurn = this->fSteerKeys;
	pCar->bHandBrake = this->IsKeyDown(KEY_SPACE);

	const float fAhead = pCar->vSpeed.Dot(pCar->Forward());
	if(pCar->bReverse)
	{
		//Down goes back, up brakes first.
		pCar->fThrottle = bDown ? 1.0f : 0.0f;
		pCar->fBrake = bUp ? 1.0f : 0.0f;
		pCar->bReverse = !(bUp && fAhead > -0.5f);
	}
	else{
		pCar->fThrottle = bUp ? 1.0f : 0.0f;
		pCar->fBrake = bDown ? 1.0f : 0.0f;
		pCar->bReverse = bDown && !bUp && fAhead < 0.5f && this->Game.iState != RACE_COUNTDOWN;
	}
}

__attribute__((force_align_arg_pointer)) void RacerView::OnUpdate(float fSeconds)
{
	this->fClock += fSeconds;
	if(this->iLoad > 0 && --this->iLoad == 0 && this->iLoadedTrack != this->iTrack)
	{
		this->LoadTrack();
		return;
	}
	if(!this->bReady)
	{
		return;
	}
	if(this->bStartAfterLoad && this->iLoadedTrack == this->iTrack)
	{
		this->bStartAfterLoad = false;
		this->StartRace();
	}
	if(this->iMode == MODE_RACE && !this->HasKeyboard() && this->Game.iState != RACE_OVER)
	{
		this->bPaused = true;
	}
	this->fMessage -= fSeconds;
	if(this->bPaused)
	{
		return;
	}
	if(this->iMode == MODE_RACE && this->Game.iState != RACE_OVER)
	{
		this->ReadKeys(fSeconds);
	}
	const RacerCar *pPlayer = &this->Game.Cars[PLAYER];
	const float fLastLap = pPlayer->fLastLap;
	this->Game.Update(fSeconds);
	if(this->iMode == MODE_RACE && pPlayer->fLastLap != fLastLap)
	{
		this->SaveBestLap();
	}
	this->MoveCamera(fSeconds);
}

//After each lap of the player.
void RacerView::SaveBestLap(void)
{
	char sName[16];
	char sTime[16];
	snprintf(sName, sizeof(sName), "best_%d", this->iLoadedTrack);
	const int iTime = (int)(this->Game.Cars[PLAYER].fLastLap * 1000.0f);
	const int iBest = this->Saved.Get(sName, 0);
	this->bBestLap = iBest == 0 || iTime < iBest;
	TimeText(sTime, sizeof(sTime), this->Game.Cars[PLAYER].fLastLap);
	snprintf(this->sMessage, sizeof(this->sMessage), this->bBestLap ? "New record: %s" : "Lap: %s", sTime);
	this->fMessage = 3.0f;
	if(this->bBestLap)
	{
		this->Saved.Set(sName, iTime);
		this->Saved.Save();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RacerView::MoveCamera(float fSeconds)
{
	this->Camera.iHiddenCar = -1;
	this->Camera.bSimple = false;
	this->Camera.fFar = 1000.0f;
	this->Camera.fRoll = 0.0f;
	if(this->iMode == MODE_RACE && this->Game.iState != RACE_OVER)
	{
		this->FollowCar(&this->Game.Cars[PLAYER], fSeconds);
		return;
	}
	//Another car now and then, for the title.
	this->fWatchTime += fSeconds;
	if(this->iMode == MODE_RACE)
	{
		this->iWatchedCar = PLAYER;
	}
	else if(this->fWatchTime > 14.0f)
	{
		this->fWatchTime = 0.0f;
		this->iWatchedCar = this->Game.iOrder[(this->iWatchedCar + 1) % this->Game.iCars];
		this->bCameraJump = true;
	}
	this->WatchCar(&this->Game.Cars[this->iWatchedCar], fSeconds);
}

void RacerView::FollowCar(const RacerCar *pCar, float fSeconds)
{
	const float fSpeed = pCar->Speed();
	const float fFast = GameMath::Clamp(fSpeed / 80.0f, 0.0f, 1.0f);
	//On rough ground and at high speed, it shakes.
	const float fShake = (pCar->bOnRoad ? fFast * fFast * 0.010f : GameMath::Min(fSpeed * 0.003f, 0.05f)) * (pCar->bFlying ? 0.0f : 1.0f);
	const float fShakeX = GameMath::Sin(this->fClock * 47.0f) * fShake;
	const float fShakeY = GameMath::Sin(this->fClock * 61.0f + 1.0f) * fShake;
	const Vector3 vFront = pCar->Turned(Vector3(0.0f, 0.0f, 1.0f));
	const float fClimb = GameMath::Atan2(vFront.fY, GameMath::Sqrt(vFront.fX * vFront.fX + vFront.fZ * vFront.fZ));
	if(this->iCamera >= 2)
	{
		const bool bHood = this->iCamera == 2;
		this->Camera.iHiddenCar = bHood ? -1 : PLAYER;
		this->Camera.vPlace = pCar->ToWorld(bHood ? Vector3(0.0f, 1.30f, 0.10f) : Vector3(0.0f, 0.62f, 1.9f)) + Vector3(0.0f, fShakeY, 0.0f);
		this->Camera.fYaw = pCar->fYaw + fShakeX * 0.2f + pCar->fSteer * 0.03f;
		this->Camera.fPitch = fClimb - pCar->fDive - (bHood ? 0.07f : 0.0f);
		const Vector3 vRight = pCar->Turned(Vector3(1.0f, 0.0f, 0.0f));
		this->Camera.fRoll = -GameMath::Atan2(vRight.fY, 1.0f) - pCar->fLean * 0.6f;
		this->Camera.fFieldOfView = 1.35f + fFast * 0.20f;
		return;
	}
	//Behind it, looking where it goes: it shows how the car slides.
	const bool bFar = this->iCamera == 1;
	const float fGoal = (fSpeed > 4.0f && !pCar->bReverse) ? GameMath::Atan2(pCar->vSpeed.fX, pCar->vSpeed.fY) : pCar->fYaw;
	const float fTo = GameMath::WrapAngle(pCar->fYaw + GameMath::WrapAngle(fGoal - pCar->fYaw) * 0.55f);
	this->fCameraYaw = this->bCameraJump ? pCar->fYaw : GameMath::WrapAngle(this->fCameraYaw + GameMath::WrapAngle(fTo - this->fCameraYaw) * GameMath::Min(fSeconds * 7.0f, 1.0f));
	const float fBack = bFar ? 8.6f : 5.3f + fFast * 0.7f;
	const float fHigh = bFar ? 3.2f : 1.95f;
	Vector3 vGoal = pCar->vPlace - Vector3(GameMath::Sin(this->fCameraYaw) * fBack, 0.0f, GameMath::Cos(this->fCameraYaw) * fBack);
	TRACKPLACE Ground;
	this->Scene.Track()->Locate(vGoal.fX, vGoal.fZ, pCar->Where.iPoint, &Ground);
	const float fHeight = GameMath::Max(Ground.fHeight + fHigh, pCar->vPlace.fY + fHigh * 0.72f);
	const float fLastHeight = this->Camera.vPlace.fY;
	vGoal.fY = this->bCameraJump ? fHeight : fLastHeight + (fHeight - fLastHeight) * GameMath::Min(fSeconds * 12.0f, 1.0f);
	this->Camera.vPlace = vGoal + Vector3(fShakeX, fShakeY, 0.0f);
	const Vector3 vLook = pCar->vPlace + Vector3(0.0f, bFar ? 0.9f : 1.05f, 0.0f) - vGoal;
	this->Camera.fYaw = this->fCameraYaw;
	this->Camera.fPitch = GameMath::Atan2(vLook.fY, fBack) * 0.72f + fClimb * 0.35f;
	this->Camera.fRoll = -pCar->fSteer * fFast * 0.035f;
	this->Camera.fFieldOfView = 1.12f + fFast * 0.34f;
	this->bCameraJump = false;
}

//From beside the road, like on television. When the car is past, the next camera takes over. Every third one flies with the car.
void RacerView::WatchCar(const RacerCar *pCar, float fSeconds)
{
	const RacerTrack *pTrack = this->Scene.Track();
	const int iStation = 26;			//Points between two cameras.
	int iStand = (pCar->Where.iPoint + iStation / 2 + 4) / iStation;
	if(iStand != this->iWatchPoint)
	{
		this->iWatchPoint = iStand;
		this->bCameraJump = true;
	}
	if(iStand % 4 == 3 || pTrack->Point(iStand * iStation)->bTunnel || pCar->Where.iPoint < 4)
	{
		const float fAngle = pCar->fYaw + PI + GameMath::Sin(this->fClock * 0.35f) * 0.9f;
		this->fCameraYaw = this->bCameraJump ? fAngle : GameMath::WrapAngle(this->fCameraYaw + GameMath::WrapAngle(fAngle - this->fCameraYaw) * GameMath::Min(fSeconds * 2.0f, 1.0f));
		const float fAway = pTrack->Point(pCar->Where.iPoint)->bTunnel ? 5.0f : 7.5f;
		this->Camera.vPlace = pCar->vPlace + Vector3(GameMath::Sin(this->fCameraYaw) * fAway, 1.9f, GameMath::Cos(this->fCameraYaw) * fAway);
		TRACKPLACE Ground;
		pTrack->Locate(this->Camera.vPlace.fX, this->Camera.vPlace.fZ, pCar->Where.iPoint, &Ground);
		this->Camera.vPlace.fY = GameMath::Max(this->Camera.vPlace.fY, Ground.fHeight + 0.8f);
		this->Camera.fFieldOfView = 1.15f;
	}
	else{
		const TRACKPOINT *pPoint = pTrack->Point(iStand * iStation);
		const float fSide = (pPoint->fCurve > 0.0f) ? -1.0f : 1.0f;		//The outside of a curve.
		const float fHigh = 1.2f + (float)(iStand * 7 % 5) * 0.9f;
		this->Camera.vPlace = pPoint->vPlace + pPoint->vRight * (fSide * (pPoint->fWidth + TRACK_VERGE - 1.0f)) + Vector3(0.0f, fHigh, 0.0f);
		const float fAway = (pCar->vPlace - this->Camera.vPlace).Length();
		this->Camera.fFieldOfView = GameMath::Clamp(26.0f / (fAway + 4.0f), 0.32f, 1.25f);
	}
	const Vector3 vLook = pCar->vPlace + Vector3(0.0f, 0.6f, 0.0f) - this->Camera.vPlace;
	this->Camera.fYaw = GameMath::Atan2(vLook.fX, vLook.fZ);
	this->Camera.fPitch = GameMath::Atan2(vLook.fY, GameMath::Sqrt(vLook.fX * vLook.fX + vLook.fZ * vLook.fZ));
	this->bCameraJump = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

__attribute__((force_align_arg_pointer)) void RacerView::OnRender(Painter *pPainter)
{
	const int iWidth = this->ViewWidth();
	const int iHeight = this->ViewHeight();
	if(!this->bReady)
	{
		pPainter->FillRect(0, 0, iWidth, iHeight, RGB(12, 16, 28));
		this->DrawCentered(pPainter, iHeight / 2 - 40, "TediOS Grand Prix", COLOR_LIGHT, iWidth / 240);
		this->DrawCentered(pPainter, iHeight / 2 + 30, this->sError ? this->sError : "Building the track...", COLOR_DIM, 1);
		return;
	}
	const uint uStart = GetTickCount();
	this->Scene.Draw(&this->Picture, &this->Pool, this->Pixels(), iWidth, iHeight, &this->Camera, &this->Game, this->fClock);
	this->DrawFlare();
	const bool bDriving = this->iMode == MODE_RACE && this->Game.iState != RACE_OVER;
	if(bDriving && this->bMirror)
	{
		this->DrawMirror(pPainter);
	}
	this->fSceneTime += ((float)(int)(GetTickCount() - uStart) - this->fSceneTime) * 0.05f;

	if(this->iMode == MODE_TITLE)
	{
		this->DrawTitle(pPainter);
	}
	else if(bDriving)
	{
		this->DrawInstruments(pPainter);
	}
	else{
		this->DrawResults(pPainter);
	}
	if(this->bPaused)
	{
		this->DrawMessage(pPainter, "Pause", "Enter goes on, Q ends the race");
	}
	if(this->iLoadedTrack != this->iTrack)
	{
		this->DrawCentered(pPainter, iHeight - 30, "Building the track...", COLOR_GOLD, 1);
	}
	if(this->bDetails)
	{
		this->DrawDetails(pPainter);
	}
}

//A round light over the picture, or only its edge.
void RacerView::AddDisk(int iX, int iY, int iRadius, uint uColor, float fStrength, bool bRing)
{
	const int iTop = GameMath::Max(iY - iRadius, 0);
	const int iBottom = GameMath::Min(iY + iRadius, this->ViewHeight());
	const int iLeft = GameMath::Max(iX - iRadius, 0);
	const int iRight = GameMath::Min(iX + iRadius, this->ViewWidth());
	const float fScale = 1.0f / (float)(iRadius * iRadius);
	for(int iLine = iTop; iLine < iBottom; iLine++)
	{
		uint *pPixel = this->Pixels() + iLine * this->ViewWidth() + iLeft;
		for(int iColumn = iLeft; iColumn < iRight; iColumn++, pPixel++)
		{
			const float fOut = (float)((iColumn - iX) * (iColumn - iX) + (iLine - iY) * (iLine - iY)) * fScale;
			if(fOut < 1.0f)
			{
				const float fEdge = fOut * fOut * fOut * fOut;
				const uint uPart = (uint)(fStrength * (bRing ? fEdge * (1.0f - fOut) * 5.0f + 0.10f : (1.0f - fOut)) * 256.0f);
				const uint uLight = GameMath::Shade(uColor, uPart);
				const uint uRed = GameMath::Min((int)((*pPixel >> 16) & 255) + (int)((uLight >> 16) & 255), 255);
				const uint uGreen = GameMath::Min((int)((*pPixel >> 8) & 255) + (int)((uLight >> 8) & 255), 255);
				const uint uBlue = GameMath::Min((int)(*pPixel & 255) + (int)(uLight & 255), 255);
				*pPixel = (uRed << 16) | (uGreen << 8) | uBlue;
			}
		}
	}
}

//Darker inside of a circle. uLeft is what stays of the picture, of 256.
void RacerView::DimDisk(int iX, int iY, int iRadius, uint uLeft)
{
	for(int iLine = GameMath::Max(iY - iRadius, 0); iLine < GameMath::Min(iY + iRadius + 1, this->ViewHeight()); iLine++)
	{
		const int iHalf = (int)GameMath::Sqrt((float)(iRadius * iRadius - (iLine - iY) * (iLine - iY)));
		uint *pLine = this->Pixels() + iLine * this->ViewWidth();
		for(int iColumn = GameMath::Max(iX - iHalf, 0); iColumn <= GameMath::Min(iX + iHalf, this->ViewWidth() - 1); iColumn++)
		{
			pLine[iColumn] = GameMath::Shade(pLine[iColumn], uLeft);
		}
	}
}

//The sun in the glass of the camera: round lights on a line through the middle of the picture. Only when nothing is in front of it.
void RacerView::DrawFlare(void)
{
	static const struct {
		float fPlace;			//0 is the sun, 1 the middle, 2 the other side.
		float fSize;
		uint uColor;
		float fStrength;
		bool bRing;
	} gLights[6] = { { 0.0f, 0.16f, RGB(255, 236, 200), 0.55f, false }, { 0.55f, 0.022f, RGB(120, 220, 160), 0.30f, false }, { 0.85f, 0.045f, RGB(255, 170, 90), 0.16f, false },
		{ 1.35f, 0.030f, RGB(130, 160, 255), 0.26f, false }, { 1.62f, 0.085f, RGB(255, 190, 130), 0.30f, true }, { 2.05f, 0.14f, RGB(150, 200, 255), 0.22f, true } };
	const THEME *pTheme = this->Scene.Track()->Look();
	int iX, iY;
	const bool bSeen = !pTheme->bNight && this->Picture.Project(this->Camera.vPlace + this->Scene.Track()->SunDirection() * 3000.0f, &iX, &iY)
		&& this->Picture.DepthAt(iX, iY) < 0.0004f;
	this->fFlare += ((bSeen ? 1.0f : 0.0f) - this->fFlare) * 0.2f;
	if(!bSeen || this->fFlare < 0.02f)
	{
		return;
	}
	for(int iLight = 0; iLight < 6; iLight++)
	{
		const float fX = (float)iX + ((float)this->ViewWidth() * 0.5f - (float)iX) * gLights[iLight].fPlace;
		const float fY = (float)iY + ((float)this->ViewHeight() * 0.5f - (float)iY) * gLights[iLight].fPlace;
		this->AddDisk((int)fX, (int)fY, GameMath::Max((int)(gLights[iLight].fSize * (float)this->ViewWidth()), 3), gLights[iLight].uColor,
			gLights[iLight].fStrength * this->fFlare, gLights[iLight].bRing);
	}
}

//What is behind the car: the whole scene a second time, and turned around like in a mirror.
void RacerView::DrawMirror(Painter *pPainter)
{
	const RacerCar *pCar = &this->Game.Cars[PLAYER];
	RACECAMERA Back;
	Back.vPlace = pCar->ToWorld(Vector3(0.0f, 1.25f, -0.9f));
	Back.fYaw = pCar->fYaw + PI;
	const Vector3 vBack = pCar->Turned(Vector3(0.0f, 0.0f, -1.0f));
	Back.fPitch = GameMath::Atan2(vBack.fY, 1.0f) - 0.04f;
	Back.fRoll = 0.0f;
	Back.fFieldOfView = 1.0f;
	Back.iHiddenCar = PLAYER;
	Back.fFar = 380.0f;
	Back.bSimple = true;
	const int iWidth = this->iMirrorWidth;
	const int iHeight = this->iMirrorHeight;
	this->Scene.Draw(&this->MirrorPicture, &this->Pool, this->pMirror, iWidth, iHeight, &Back, &this->Game, this->fClock);
	const int iLeft = (this->ViewWidth() - iWidth) / 2;
	const int iTop = this->ViewHeight() / 60;
	pPainter->FillRoundRect(Rect(iLeft - 4, iTop - 4, iWidth + 8, iHeight + 8), 5, RGB(18, 18, 22));
	for(int iY = 0; iY < iHeight; iY++)
	{
		const uint *pFrom = this->pMirror + iY * iWidth + iWidth - 1;
		uint *pTo = this->Pixels() + (iTop + iY) * this->ViewWidth() + iLeft;
		for(int iX = 0; iX < iWidth; iX++)
		{
			*pTo++ = *pFrom--;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int RacerView::DrawShadowed(Painter *pPainter, int iX, int iY, const char *sText, uint uColor, int iScale)
{
	pPainter->DrawTextScaled(iX + iScale, iY + iScale, sText, RGB(0, 0, 0), iScale);
	return pPainter->DrawTextScaled(iX, iY, sText, uColor, iScale);
}

void RacerView::DrawCentered(Painter *pPainter, int iY, const char *sText, uint uColor, int iScale)
{
	iScale = GameMath::Max(iScale, 1);
	this->DrawShadowed(pPainter, (this->ViewWidth() - Painter::TextWidth(sText) * iScale) / 2, iY, sText, uColor, iScale);
}

Rect RacerView::ChoiceRect(int iChoice)
{
	const int iLine = (this->ViewHeight() >= 600) ? 34 : 22;
	const int iWidth = this->ViewWidth() * 46 / 100;
	return Rect((this->ViewWidth() - iWidth) / 2, this->ViewHeight() * 47 / 100 + iChoice * iLine, iWidth, iLine - 3);
}

void RacerView::DrawTitle(Painter *pPainter)
{
	const int iWidth = this->ViewWidth();
	const int iScale = GameMath::Max(iWidth / 190, 2);
	this->DrawCentered(pPainter, this->ViewHeight() / 9, "TediOS", COLOR_GOLD, iScale);
	this->DrawCentered(pPainter, this->ViewHeight() / 9 + LINE_HEIGHT * iScale, "Grand Prix", COLOR_LIGHT, iScale);

	char sText[80];
	const int iText = (this->ViewHeight() >= 600) ? 2 : 1;
	for(int iAt = 0; iAt < CHOICE_COUNT; iAt++)
	{
		const Rect rChoice = this->ChoiceRect(iAt);
		const bool bActive = iAt == this->iChoice;
		pPainter->BlendRect(rChoice, bActive ? RGB(200, 40, 30) : RGB(0, 0, 0), bActive ? 190 : 120);
		const char *sName = "";
		sText[0] = '\0';
		switch(iAt)
		{
			case CHOICE_TRACK: sName = "Track"; snprintf(sText, sizeof(sText), "%s", RacerArt::Theme(this->iTrack)->sName); break;
			case CHOICE_LEVEL: sName = "Opponents"; snprintf(sText, sizeof(sText), "%s", gLevels[this->iLevel]); break;
			case CHOICE_LAPS: sName = "Laps"; snprintf(sText, sizeof(sText), "%d", gLapChoices[this->iLaps]); break;
			case CHOICE_CARS: sName = "Cars"; snprintf(sText, sizeof(sText), (this->iCars == 1) ? "Alone" : "%d", this->iCars); break;
		}
		const int iTextY = rChoice.iY + (rChoice.iHeight - LINE_HEIGHT * iText) / 2;
		if(iAt == CHOICE_START)
		{
			this->DrawCentered(pPainter, iTextY, "Race!", COLOR_LIGHT, iText);
			continue;
		}
		pPainter->DrawTextScaled(rChoice.iX + 12, iTextY, sName, bActive ? COLOR_LIGHT : COLOR_DIM, iText);
		pPainter->DrawTextScaled(rChoice.Right() - 12 - Painter::TextWidth(sText) * iText, iTextY, sText, COLOR_LIGHT, iText);
	}
	const Rect rLast = this->ChoiceRect(CHOICE_COUNT - 1);
	char sName[16];
	char sTime[16];
	snprintf(sName, sizeof(sName), "best_%d", this->iTrack);
	TimeText(sTime, sizeof(sTime), (float)this->Saved.Get(sName, 0) / 1000.0f);
	snprintf(sText, sizeof(sText), "%s. Best lap: %s", RacerArt::Theme(this->iTrack)->sText, sTime);
	this->DrawCentered(pPainter, rLast.Bottom() + 10, sText, COLOR_LIGHT, 1);
	this->DrawCentered(pPainter, rLast.Bottom() + 10 + LINE_HEIGHT + 4, "Arrows choose, Enter starts. In the race: arrows or W A S D, Space is the hand brake", COLOR_DIM, 1);
}

//The map turns with nothing: north is up.
void RacerView::DrawMap(Painter *pPainter, const Rect &rArea)
{
	const RacerTrack *pTrack = this->Scene.Track();
	const float fScale = (float)rArea.iWidth / 1000.0f;
	const int iX = rArea.iX + rArea.iWidth / 2;
	const int iY = rArea.iY + rArea.iHeight / 2;
	int iLastX = 0, iLastY = 0;
	for(int iPass = 0; iPass < 2; iPass++)
	{
		for(int iPoint = 0; iPoint <= pTrack->Points(); iPoint += 5)
		{
			const Vector3 &vPlace = pTrack->Point(iPoint)->vPlace;
			const int iToX = iX + (int)(vPlace.fX * fScale);
			const int iToY = iY - (int)(vPlace.fZ * fScale);
			if(iPoint)
			{
				pPainter->DrawLine(iLastX, iLastY, iToX, iToY, iPass ? pTrack->Look()->uMap : RGB(0, 0, 0));
				pPainter->DrawLine(iLastX + 1, iLastY + (iPass ? 0 : 1), iToX + 1, iToY + (iPass ? 0 : 1), iPass ? pTrack->Look()->uMap : RGB(0, 0, 0));
			}
			iLastX = iToX;
			iLastY = iToY;
		}
	}
	for(int iCar = this->Game.iCars - 1; iCar >= 0; iCar--)
	{
		const Vector3 &vPlace = this->Game.Cars[iCar].vPlace;
		const int iCarX = iX + (int)(vPlace.fX * fScale);
		const int iCarY = iY - (int)(vPlace.fZ * fScale);
		pPainter->FillCircle(iCarX, iCarY, (iCar == PLAYER) ? 4 : 3, (iCar == PLAYER) ? COLOR_LIGHT : RGB(0, 0, 0));
		pPainter->FillCircle(iCarX, iCarY, (iCar == PLAYER) ? 3 : 2, RacerScene::PaintColor(iCar));
	}
}

//The revs of the engine as a dial, the speed and the gear in it.
void RacerView::DrawDial(Painter *pPainter, int iX, int iY, int iRadius)
{
	const RacerCar *pCar = &this->Game.Cars[PLAYER];
	const int iScale = GameMath::Max(iRadius / 34, 1);
	this->DimDisk(iX, iY, iRadius, 90);
	//From the lower left over the top to the right.
	const float fFrom = -2.25f;
	const float fAll = 3.6f;
	for(int iStep = 0; iStep <= 40; iStep++)
	{
		const float fPart = (float)iStep / 40.0f;
		const float fAngle = fFrom + fPart * fAll;
		const float fSin = GameMath::Sin(fAngle), fCos = GameMath::Cos(fAngle);
		const bool bLong = iStep % 5 == 0;
		const bool bLit = fPart <= pCar->fRevs;
		const uint uColor = (fPart > 0.84f) ? (bLit ? RGB(255, 60, 50) : RGB(130, 40, 36)) : bLit ? RGB(255, 255, 255) : RGB(96, 104, 116);
		const float fInner = (float)iRadius * (bLong ? 0.78f : 0.86f);
		const float fOuter = (float)iRadius * 0.95f;
		for(int iThick = 0; iThick < iScale; iThick++)
		{
			pPainter->DrawLine(iX + (int)(fSin * fInner) + iThick, iY - (int)(fCos * fInner), iX + (int)(fSin * fOuter) + iThick, iY - (int)(fCos * fOuter), uColor);
		}
	}
	const float fAngle = fFrom + GameMath::Clamp(pCar->fRevs, 0.0f, 1.02f) * fAll;
	const float fSin = GameMath::Sin(fAngle), fCos = GameMath::Cos(fAngle);
	for(int iThick = -1; iThick <= 1; iThick++)
	{
		pPainter->DrawLine(iX + (int)(fSin * (float)iRadius * 0.48f) + iThick, iY - (int)(fCos * (float)iRadius * 0.48f), iX + (int)(fSin * (float)iRadius * 0.92f),
			iY - (int)(fCos * (float)iRadius * 0.92f), RGB(255, 70, 50));
	}
	char sText[16];
	snprintf(sText, sizeof(sText), "%d", (int)(pCar->Speed() * 3.6f + 0.5f));
	pPainter->DrawTextScaled(iX - Painter::TextWidth(sText) * iScale / 2, iY - LINE_HEIGHT * iScale / 2, sText, COLOR_LIGHT, iScale);
	pPainter->DrawText(iX - Painter::TextWidth("km/h") / 2, iY + LINE_HEIGHT * iScale / 2 - 2, "km/h", COLOR_DIM);
	snprintf(sText, sizeof(sText), (pCar->iGear == 0) ? "R" : "%d", pCar->iGear);
	this->DrawShadowed(pPainter, iX + iRadius * 50 / 100, iY + iRadius * 42 / 100, sText, COLOR_GOLD, iScale);
}

void RacerView::DrawInstruments(Painter *pPainter)
{
	const int iWidth = this->ViewWidth();
	const int iHeight = this->ViewHeight();
	const int iScale = (iWidth >= 900) ? 2 : 1;
	const int iEdge = iWidth / 60;
	const RacerCar *pCar = &this->Game.Cars[PLAYER];
	char sText[64];
	char sTime[16];

	//At the left: the place, the lap and the times.
	int iY = iEdge;
	if(this->Game.iCars > 1)
	{
		snprintf(sText, sizeof(sText), "%d", pCar->iRank);
		const int iWide = this->DrawShadowed(pPainter, iEdge, iY, sText, COLOR_LIGHT, iScale * 3);
		snprintf(sText, sizeof(sText), "/%d", this->Game.iCars);
		this->DrawShadowed(pPainter, iEdge + iWide + 4, iY + LINE_HEIGHT * iScale * 2, sText, COLOR_DIM, iScale);
		iY += LINE_HEIGHT * iScale * 3 + 2;
	}
	snprintf(sText, sizeof(sText), "Lap %d of %d", GameMath::Max(pCar->iLap, 1), this->Game.iLaps);
	this->DrawShadowed(pPainter, iEdge, iY, sText, COLOR_LIGHT, iScale);
	iY += LINE_HEIGHT * iScale;
	TimeText(sTime, sizeof(sTime), pCar->fLapTime);
	this->DrawShadowed(pPainter, iEdge, iY, sTime, COLOR_LIGHT, iScale);
	iY += LINE_HEIGHT * iScale;
	if(pCar->fBestLap > 0.0f)
	{
		TimeText(sTime, sizeof(sTime), pCar->fBestLap);
		snprintf(sText, sizeof(sText), "Best %s", sTime);
		this->DrawShadowed(pPainter, iEdge, iY, sText, COLOR_GOOD, iScale);
	}

	//At the right: the order.
	for(int iPlace = 0; iPlace < this->Game.iCars && this->Game.iCars > 1; iPlace++)
	{
		const int iCar = this->Game.iOrder[iPlace];
		const int iLineY = iEdge + iPlace * (LINE_HEIGHT + 2);
		const Rect rLine(iWidth - iEdge - 148, iLineY, 148, LINE_HEIGHT + 1);
		pPainter->BlendRect(rLine, (iCar == PLAYER) ? RGB(255, 255, 255) : RGB(0, 0, 0), (iCar == PLAYER) ? 70 : 110);
		pPainter->FillRect(rLine.iX, rLine.iY, 5, rLine.iHeight, RacerScene::PaintColor(iCar));
		snprintf(sText, sizeof(sText), "%d %s", iPlace + 1, Race::DriverName(iCar));
		pPainter->DrawText(rLine.iX + 10, rLine.iY, sText, COLOR_LIGHT);
		if(iCar != PLAYER)
		{
			//How far away, in seconds at the speed of the one behind.
			const float fMeters = this->Game.Cars[iCar].fTotal - pCar->fTotal;
			const float fSpeed = GameMath::Max((fMeters > 0.0f) ? pCar->Speed() : this->Game.Cars[iCar].Speed(), 12.0f);
			const int iTenths = GameMath::Min((int)(GameMath::Abs(fMeters) / fSpeed * 10.0f), 999);
			snprintf(sText, sizeof(sText), "%s%d.%d", (fMeters > 0.0f) ? "-" : "+", iTenths / 10, iTenths % 10);
			pPainter->DrawText(rLine.Right() - 6 - Painter::TextWidth(sText), rLine.iY, sText, (fMeters > 0.0f) ? COLOR_BAD : COLOR_GOOD);
		}
	}

	const int iDial = iWidth / 13;
	this->DrawDial(pPainter, iWidth - iEdge - iDial, iHeight - iEdge - iDial, iDial);
	const int iMap = iWidth / 5;
	this->DrawMap(pPainter, Rect(iEdge, iHeight - iEdge - iMap, iMap, iMap));

	if(pCar->fSlipStream > 0.35f && pCar->Speed() > 25.0f)
	{
		this->DrawCentered(pPainter, iHeight * 84 / 100, "Slipstream", RGB(130, 210, 255), iScale);
	}
	const TRACKPOINT *pPoint = this->Scene.Track()->Point(pCar->Where.iPoint);
	if(pCar->vSpeed.fX * pPoint->vForward.fX + pCar->vSpeed.fY * pPoint->vForward.fZ < -6.0f && !pCar->bReverse)
	{
		this->DrawCentered(pPainter, iHeight * 30 / 100, "Wrong way!", COLOR_BAD, iScale * 2);
	}
	else if(this->fMessage > 0.0f)
	{
		this->DrawCentered(pPainter, iHeight * 30 / 100, this->sMessage, this->bBestLap ? COLOR_GOLD : COLOR_LIGHT, iScale * 2);
	}
	if(this->Game.fTime < 1.2f)
	{
		this->DrawStartLights(pPainter);
	}
}

//Three red lights, then all green.
void RacerView::DrawStartLights(Painter *pPainter)
{
	const float fTime = this->Game.fTime;
	const int iRadius = this->ViewWidth() / 50;
	const int iY = this->ViewHeight() * 33 / 100;
	const int iLeft = this->ViewWidth() / 2 - iRadius * 5 / 2;
	pPainter->FillRoundRect(Rect(iLeft - iRadius * 2, iY - iRadius * 3 / 2, iRadius * 9, iRadius * 3), 8, RGB(20, 20, 24));
	for(int iLight = 0; iLight < 3; iLight++)
	{
		const bool bGo = fTime >= 0.0f;
		const bool bRed = !bGo && fTime > -3.0f + (float)iLight;
		const int iX = iLeft + iLight * iRadius * 5 / 2;
		pPainter->FillCircle(iX, iY, iRadius, bGo ? RGB(50, 235, 80) : bRed ? RGB(255, 40, 30) : RGB(60, 24, 24));
		if(bGo || bRed)
		{
			this->AddDisk(iX, iY, iRadius * 3, bGo ? RGB(60, 255, 90) : RGB(255, 60, 40), 0.5f, false);
		}
	}
	if(fTime >= 0.0f)
	{
		this->DrawCentered(pPainter, iY + iRadius * 2, "Go!", COLOR_GOOD, this->ViewWidth() / 190);
	}
}

//After the race: who came in where. The others are still driving.
void RacerView::DrawResults(Painter *pPainter)
{
	const int iScale = (this->ViewWidth() >= 900) ? 2 : 1;
	const int iLine = LINE_HEIGHT * iScale + 4;
	const int iWidth = 290 * iScale;
	const int iLeft = (this->ViewWidth() - iWidth) / 2;
	int iY = this->ViewHeight() / 12;
	static const char *gPlaces[3] = { "You win!", "Second place", "Third place" };
	const RacerCar *pPlayer = &this->Game.Cars[PLAYER];
	char sText[64];
	char sTime[16];
	snprintf(sText, sizeof(sText), "Place %d", pPlayer->iRank);
	this->DrawCentered(pPainter, iY, (this->Game.iCars == 1) ? "Finished" : (pPlayer->iRank <= 3) ? gPlaces[pPlayer->iRank - 1] : sText, COLOR_GOLD, iScale * 2);
	iY += LINE_HEIGHT * iScale * 2 + 12;
	pPainter->BlendRect(Rect(iLeft - 10, iY - 6, iWidth + 20, this->Game.iCars * iLine + 12), RGB(0, 0, 0), 150);
	for(int iPlace = 0; iPlace < this->Game.iCars; iPlace++, iY += iLine)
	{
		const int iCar = this->Game.iOrder[iPlace];
		const RacerCar *pCar = &this->Game.Cars[iCar];
		const uint uColor = (iCar == PLAYER) ? COLOR_GOLD : COLOR_LIGHT;
		pPainter->FillRect(iLeft, iY, 6, LINE_HEIGHT * iScale, RacerScene::PaintColor(iCar));
		snprintf(sText, sizeof(sText), "%d %s", iPlace + 1, Race::DriverName(iCar));
		pPainter->DrawTextScaled(iLeft + 14, iY, sText, uColor, iScale);
		TimeText(sTime, sizeof(sTime), pCar->fFinishTime);
		pPainter->DrawTextScaled(iLeft + iWidth * 62 / 100 - Painter::TextWidth(sTime) * iScale, iY, pCar->bFinished ? sTime : "...", uColor, iScale);
		TimeText(sTime, sizeof(sTime), pCar->fBestLap);
		pPainter->DrawTextScaled(iLeft + iWidth - Painter::TextWidth(sTime) * iScale, iY, sTime, COLOR_GOOD, iScale);
	}
	this->DrawCentered(pPainter, this->ViewHeight() - 40, "Enter: race again   Esc: back to the title", COLOR_LIGHT, iScale);
}

void RacerView::DrawDetails(Painter *pPainter)
{
	for(int i = 0; i < 9; i++) this->DrawShadowed(pPainter, 8, 100 + i * 18, gLog[i], COLOR_GOOD, 1);	//TEMP
	char sText[96];
	const int iTenths = (int)(this->fSceneTime * 10.0f);
	snprintf(sText, sizeof(sText), "%d fps, %d.%d ms, %d triangles, %d CPUs", this->FramesPerSecond(), iTenths / 10, iTenths % 10, this->Picture.Triangles(), this->Pool.Threads());
	this->DrawShadowed(pPainter, (this->ViewWidth() - Painter::TextWidth(sText)) / 2, this->ViewHeight() - LINE_HEIGHT - 4, sText, COLOR_GOOD, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

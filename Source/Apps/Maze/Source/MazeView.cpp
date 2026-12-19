////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZEVIEW_CPP_
#define _MAZE_MAZEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of MazeView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "MazeView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TURN_SPEED			2.6f		//Radians for each second, with the arrow keys.
#define MOUSE_SPEED			0.004f		//Radians for each step of the mouse.
#define MAX_LOOK_UP			150.0f

#define COLOR_DISPLAY			RGB(240, 240, 230)
#define COLOR_DIM			RGB(160, 165, 170)
#define COLOR_WARNING		RGB(255, 90, 80)

#define MAP_CELL			5			//Pixels.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MazeView::MazeView(void)
{
	this->fTime = 0.0f;
	this->bMap = true;
	this->SetResolution(MAZE_VIEW_WIDTH, MAZE_VIEW_HEIGHT);
	this->NewGame(1);
}

void MazeView::NewGame(uint uSeed)
{
	this->Game.Start(uSeed);
	this->bPaused = true;
	this->bButton = false;
	this->bButtonPressed = false;
	this->fLookUp = 0.0f;
	this->fFlash = 0.0f;
	this->fHurt = 0.0f;
	this->fMessage = 0.0f;
	this->sMessage = "";
}

void MazeView::Pause(void)
{
	this->bPaused = true;
	this->ReleaseMouse();
}

//On from a pause, or to the next level. Nothing after the end of the game: only a new one goes on then.
void MazeView::Continue(void)
{
	if(this->Game.State() == MAZE_LEVEL_DONE)
	{
		this->Game.NextLevel();
		this->fLookUp = 0.0f;
	}
	if(this->Game.State() == MAZE_PLAYING)
	{
		this->bPaused = false;
		this->CaptureMouse();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool MazeView::OnKeyDown(const KEYPRESS *pKey)
{
	const bool bWaits = this->bPaused || this->Game.State() != MAZE_PLAYING;
	switch(pKey->uKey)
	{
		case KEY_ESCAPE:
		case KEY_P:
			this->Pause();
			return true;
		case KEY_M:
			this->ToggleMap();
			return true;
		case KEY_RETURN:
		case KEY_SPACE:
			if(bWaits)
			{
				this->Continue();
			}
			return true;
	}
	return GameView::OnKeyDown(pKey);
}

void MazeView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseDown(pMouse);
	if(this->bPaused || this->Game.State() != MAZE_PLAYING)
	{
		this->Continue();
	}
	else if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bButton = true;
		this->bButtonPressed = true;
	}
}

void MazeView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseUp(pMouse);
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->bButton = false;
	}
}

//What the keys and the mouse say now.
void MazeView::ReadInput(float fSeconds, MAZEINPUT *pInput)
{
	pInput->fForward = (float)((this->IsKeyDown(KEY_W) || this->IsKeyDown(KEY_ARROWUP)) - (this->IsKeyDown(KEY_S) || this->IsKeyDown(KEY_ARROWDOWN)));
	pInput->fRight = (float)(this->IsKeyDown(KEY_D) - this->IsKeyDown(KEY_A));
	pInput->fTurn = (float)(this->IsKeyDown(KEY_ARROWRIGHT) - this->IsKeyDown(KEY_ARROWLEFT)) * TURN_SPEED * fSeconds
		+ (float)this->MouseMoveX() * MOUSE_SPEED;
	pInput->bFire = this->bButton || this->bButtonPressed || this->IsKeyDown(KEY_SPACE);
	this->bButtonPressed = false;
	this->fLookUp = GameMath::Clamp(this->fLookUp - (float)this->MouseMoveY(), -MAX_LOOK_UP, MAX_LOOK_UP);
}

//The effects and the messages for what happened.
void MazeView::ShowEvents(uint uEvents)
{
	this->fFlash = (uEvents & EVENT_SHOT) ? 0.08f : this->fFlash;
	this->fHurt = (uEvents & EVENT_HURT) ? 0.35f : this->fHurt;
	const char *sNew = (uEvents & EVENT_KEY) ? "You have the key. Find the exit!"
		: (uEvents & EVENT_LOCKED) ? "The exit is locked. Find the key!"
		: (uEvents & EVENT_NO_AMMO) ? "No ammunition left!"
		: (uEvents & EVENT_MEDKIT) ? "You feel better"
		: (uEvents & EVENT_AMMO) ? "Ten more shots" : NULL;
	if(sNew)
	{
		this->sMessage = sNew;
		this->fMessage = 2.5f;
	}
}

void MazeView::OnUpdate(float fSeconds)
{
	this->fTime += fSeconds;
	this->fFlash = GameMath::Max(this->fFlash - fSeconds, 0.0f);
	this->fHurt = GameMath::Max(this->fHurt - fSeconds, 0.0f);
	this->fMessage = GameMath::Max(this->fMessage - fSeconds, 0.0f);
	if(!this->HasKeyboard())
	{
		this->bPaused = true; //Another window is active.
		this->bButton = false;
	}
	if(this->bPaused || this->Game.State() != MAZE_PLAYING)
	{
		return;
	}

	MAZEINPUT Input;
	this->ReadInput(fSeconds, &Input);
	this->ShowEvents(this->Game.Update(fSeconds, &Input));
	if(this->Game.State() != MAZE_PLAYING)
	{
		this->bButton = false;
		this->ReleaseMouse();
		if(this->Game.State() == MAZE_DEAD)
		{
			this->GameOver.Raise(this);
		}
		else{
			this->LevelDone.Raise(this);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//It moves with the steps, and back when it fires.
void MazeView::DrawWeapon(Painter *pPainter)
{
	const bool bFires = this->fFlash > 0.0f;
	const int iSize = 192;
	const int iSwayX = GameMath::Round(GameMath::Sin(this->Game.Walked() * 3.0f) * 10.0f);
	const int iSwayY = GameMath::Round(GameMath::Abs(GameMath::Cos(this->Game.Walked() * 3.0f)) * 8.0f);
	this->Renderer.Sprites()->Draw(pPainter, SPRITE_PISTOL + bFires,
		Rect((MAZE_VIEW_WIDTH - iSize) / 2 + iSwayX, MAZE_VIEW_HEIGHT - iSize + iSwayY, iSize, iSize));

	const int iX = MAZE_VIEW_WIDTH / 2;
	const int iY = MAZE_VIEW_HEIGHT / 2 + (int)this->fLookUp;
	pPainter->BlendRect(Rect(iX - 5, iY, 11, 1), COLOR_DISPLAY, 170);
	pPainter->BlendRect(Rect(iX, iY - 5, 1, 11), COLOR_DISPLAY, 170);
}

//The numbers at the top left, and the message.
void MazeView::DrawDisplay(Painter *pPainter)
{
	const struct {
		const char *sName;
		int iValue;
		bool bWarning;
	} Lines[4] = {
		{ "Health", this->Game.Health(), this->Game.Health() <= 25 },
		{ "Shots", this->Game.Ammo(), this->Game.Ammo() <= 3 },
		{ "Score", this->Game.Score(), false },
		{ "Level", this->Game.Level(), false }
	};
	char sText[16];
	pPainter->BlendRect(Rect(8, 8, 132, 4 * 32 + 8), RGB(0, 0, 0), 120);
	for(int iLine = 0; iLine < 4; iLine++)
	{
		const int iY = 12 + iLine * 32;
		pPainter->DrawText(16, iY + 8, Lines[iLine].sName, COLOR_DIM);
		snprintf(sText, sizeof(sText), "%d", Lines[iLine].iValue);
		pPainter->DrawTextScaled(72, iY, sText, Lines[iLine].bWarning ? COLOR_WARNING : COLOR_DISPLAY, 2);
	}
	if(this->Game.HasKey())
	{
		this->Renderer.Sprites()->Draw(pPainter, SPRITE_KEY, 12, 128);
	}
	if(this->fMessage > 0.0f)
	{
		const int iWidth = Painter::TextWidth(this->sMessage) + 24;
		const Rect rBox((MAZE_VIEW_WIDTH - iWidth) / 2, 60, iWidth, 28);
		pPainter->BlendRect(rBox, RGB(0, 0, 0), 150);
		pPainter->DrawTextAligned(rBox, this->sMessage, COLOR_DISPLAY, TEXTALIGN_CENTER);
	}
}

//What was seen of this level. Monsters are not on it.
void MazeView::DrawMap(Painter *pPainter)
{
	MazeMap *pMap = this->Game.Map();
	const int iSize = pMap->Size();
	const int iLeft = MAZE_VIEW_WIDTH - iSize * MAP_CELL - 8;
	const int iTop = 8;
	pPainter->BlendRect(Rect(iLeft, iTop, iSize * MAP_CELL, iSize * MAP_CELL), RGB(0, 0, 0), 130);
	for(int iY = 0; iY < iSize; iY++)
	{
		for(int iX = 0; iX < iSize; iX++)
		{
			const int iCell = pMap->Cell(iX, iY);
			if(this->Game.uSeen[iY][iX] && iCell != CELL_FREE)
			{
				const uint uColor = (iCell == CELL_EXIT) ? RGB(80, 255, 110) : (iCell == CELL_DOOR) ? RGB(110, 150, 210) : RGB(150, 145, 135);
				pPainter->BlendRect(Rect(iLeft + iX * MAP_CELL, iTop + iY * MAP_CELL, MAP_CELL, MAP_CELL), uColor, 200);
			}
		}
	}
	//An arrow for the player.
	const Vector2 vPlace(this->Game.PlayerX() * MAP_CELL + (float)iLeft, this->Game.PlayerY() * MAP_CELL + (float)iTop);
	const Vector2 vForward = Vector2::FromAngle(this->Game.PlayerAngle());
	const Vector2 vTip = vPlace + vForward * 6.0f;
	const Vector2 vLeft = vPlace - vForward * 3.0f + Vector2(vForward.fY, -vForward.fX) * 4.0f;
	const Vector2 vRight = vPlace - vForward * 3.0f - Vector2(vForward.fY, -vForward.fX) * 4.0f;
	pPainter->FillTriangle(GameMath::Round(vTip.fX), GameMath::Round(vTip.fY), GameMath::Round(vLeft.fX), GameMath::Round(vLeft.fY),
		GameMath::Round(vRight.fX), GameMath::Round(vRight.fY), RGB(255, 220, 60));
}

//A large line and a small one, over a darker picture.
void MazeView::DrawMessage(Painter *pPainter, const char *sTitle, const char *sText)
{
	const int iScale = 4;
	pPainter->BlendRect(Rect(0, 0, MAZE_VIEW_WIDTH, MAZE_VIEW_HEIGHT), RGB(0, 0, 0), 130);
	const int iX = (MAZE_VIEW_WIDTH - Painter::TextWidth(sTitle) * iScale) / 2;
	pPainter->DrawTextScaled(iX + 3, 143, sTitle, RGB(0, 0, 0), iScale);
	pPainter->DrawTextScaled(iX, 140, sTitle, COLOR_DISPLAY, iScale);
	pPainter->DrawTextAligned(Rect(0, 220, MAZE_VIEW_WIDTH, LINE_HEIGHT), sText, COLOR_DISPLAY, TEXTALIGN_CENTER);
	pPainter->DrawTextAligned(Rect(0, 250, MAZE_VIEW_WIDTH, LINE_HEIGHT), "W A S D walk, mouse or arrows turn, click or Space shoots, M map, Esc pause",
		COLOR_DIM, TEXTALIGN_CENTER);
}

void MazeView::OnRender(Painter *pPainter)
{
	this->Renderer.Draw(this->Pixels(), &this->Game, (int)this->fLookUp, this->fTime, this->fFlash > 0.0f);
	const bool bDead = this->Game.State() == MAZE_DEAD;
	if(this->fHurt > 0.0f || bDead)
	{
		pPainter->BlendRect(Rect(0, 0, MAZE_VIEW_WIDTH, MAZE_VIEW_HEIGHT), RGB(200, 0, 0), bDead ? 110 : (uint)(this->fHurt * 350.0f));
	}
	if(!bDead)
	{
		this->DrawWeapon(pPainter);
	}
	this->DrawDisplay(pPainter);
	if(this->bMap)
	{
		this->DrawMap(pPainter);
	}

	char sText[80];
	if(bDead)
	{
		snprintf(sText, sizeof(sText), "%d points, level %d - F2 starts a new game", this->Game.Score(), this->Game.Level());
		this->DrawMessage(pPainter, "You died", sText);
	}
	else if(this->Game.State() == MAZE_LEVEL_DONE)
	{
		snprintf(sText, sizeof(sText), "Level %d done, %d points - click or press Enter for the next one", this->Game.Level(), this->Game.Score());
		this->DrawMessage(pPainter, "You are out!", sText);
	}
	else if(this->bPaused)
	{
		this->DrawMessage(pPainter, "Maze", "Find the key, then the exit - click or press Enter to play");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

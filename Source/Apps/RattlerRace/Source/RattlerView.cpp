////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RATTLERRACE_RATTLERVIEW_CPP_
#define _RATTLERRACE_RATTLERVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RattlerView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "RattlerView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_SAND			RGB(222, 200, 150)
#define COLOR_SAND_LIGHT	RGB(228, 207, 160)
#define COLOR_BRICK			RGB(168, 84, 60)
#define COLOR_BRICK_LIGHT	RGB(204, 118, 88)
#define COLOR_BRICK_DARK	RGB(112, 52, 38)
#define COLOR_RED_APPLE		RGB(225, 45, 40)
#define COLOR_GOLD_APPLE	RGB(245, 185, 30)

#define DYING_TIME			1.3f

static const float gStepTimes[RATTLER_SKILLS] = { 0.16f, 0.125f, 0.095f, 0.075f };	//Seconds.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RattlerView::RattlerView(void) : PlayerArt(RGB(70, 165, 70), RGB(30, 95, 45)), ComputerArt(RGB(150, 100, 190), RGB(90, 55, 130))
{
	this->bRelative = false;
	this->fTime = 0.0f;
	this->AppleSound.Load("RattlerRace", "Apple.wav");
	this->DoorSound.Load("RattlerRace", "Door.wav");
	this->CrashSound.Load("RattlerRace", "Crash.wav");
	this->RoomSound.Load("RattlerRace", "Room.wav");
	this->SetResolution(RATTLER_VIEW_WIDTH, RATTLER_VIEW_HEIGHT);
	this->NewGame(1, 0, 0, 0);
}

void RattlerView::NewGame(int iRoom, int iSkill, int iSnakes, int iBalls)
{
	this->Rules.SetUp(iSkill, iSnakes, iBalls);
	this->Rules.ClearScore();
	this->Rules.StartRoom(iRoom, false);
	this->iLives = RATTLER_LIVES;
	this->uState = RACE_READY;
	this->fStep = 1.0f;
	this->fDead = 0.0f;
	this->iShownSeconds = -1;
	this->Changed.Raise(this);
}

void RattlerView::Pause(void)
{
	if(this->uState == RACE_PLAYING || this->uState == RACE_PAUSED)
	{
		this->uState = (this->uState == RACE_PLAYING) ? RACE_PAUSED : RACE_PLAYING;
	}
}

void RattlerView::Go(void)
{
	if(this->uState == RACE_READY || this->uState == RACE_PAUSED)
	{
		this->uState = RACE_PLAYING;
	}
}

bool RattlerView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return GameView::OnKeyDown(pKey);
	}
	int iX = 0;
	int iY = 0;
	switch(pKey->uKey)
	{
		case KEY_ARROWLEFT:
		case KEY_A: iX = -1; break;
		case KEY_ARROWRIGHT:
		case KEY_D: iX = 1; break;
		case KEY_ARROWUP:
		case KEY_W: iY = -1; break;
		case KEY_ARROWDOWN:
		case KEY_S: iY = 1; break;
		case KEY_SPACE:
			if(this->uState == RACE_READY)
			{
				this->Go();
			}
			else{
				this->Pause();
			}
			return true;
		default: return GameView::OnKeyDown(pKey);
	}
	this->Go();
	if(this->uState == RACE_PLAYING && !this->bRelative)
	{
		this->Rules.Turn(iX, iY);
	}
	else if(this->uState == RACE_PLAYING && iX)
	{
		this->Rules.TurnSide(iX);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RattlerView::OnUpdate(float fSeconds)
{
	this->fTime += fSeconds;
	if(this->uState == RACE_DYING)
	{
		this->fDead += fSeconds;
		if(this->fDead > DYING_TIME)
		{
			this->uState = this->iLives ? RACE_READY : RACE_OVER;
			if(this->iLives)
			{
				this->Rules.StartRoom(this->Rules.Room(), true);
			}
			this->Changed.Raise(this);
		}
		return;
	}
	if(this->uState == RACE_PLAYING && !this->HasKeyboard())
	{
		this->uState = RACE_PAUSED; //Another window is active.
	}
	if(this->uState != RACE_PLAYING)
	{
		return;
	}

	this->Rules.AddTime(fSeconds);
	if(this->Rules.SecondsLeft() != this->iShownSeconds)
	{
		this->iShownSeconds = this->Rules.SecondsLeft();
		this->Changed.Raise(this);
	}
	this->fStep += fSeconds / gStepTimes[this->Rules.Skill()];
	while(this->fStep >= 1.0f && this->uState == RACE_PLAYING)
	{
		this->fStep -= 1.0f;
		const int iScore = this->Rules.Score();
		const int iApples = this->Rules.ApplesLeft();
		const uint uResult = this->Rules.Step();
		if(uResult == RATTLER_DIED)
		{
			this->fStep = 1.0f;
			this->fDead = 0.0f;
			this->iLives--;
			this->uState = RACE_DYING;
			this->CrashSound.Play();
		}
		else if(uResult == RATTLER_LEFT)
		{
			const bool bLast = this->Rules.Room() == RATTLER_ROOMS;
			this->fStep = 1.0f;
			this->uState = bLast ? RACE_WON : RACE_READY;
			this->RoomSound.Play();
			if(!bLast)
			{
				this->Rules.StartRoom(this->Rules.Room() + 1, false);
			}
		}
		else if(this->Rules.ApplesLeft() < iApples)
		{
			(this->Rules.IsOpen() ? &this->DoorSound : &this->AppleSound)->Play();
		}
		if(uResult != RATTLER_PLAYING || iScore != this->Rules.Score())
		{
			this->Changed.Raise(this);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//An open door is dark, a closed one has planks.
void RattlerView::DrawDoor(Painter *pPainter, int iY, bool bOpen)
{
	const int iX = RATTLER_DOOR_X * SNAKE_CELL_SIZE;
	pPainter->FillRect(iX - 2, iY * SNAKE_CELL_SIZE, SNAKE_CELL_SIZE + 4, SNAKE_CELL_SIZE, COLOR_BRICK_DARK);
	pPainter->FillRect(iX, iY * SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, bOpen ? RGB(35, 28, 24) : RGB(140, 100, 60));
	for(int iLine = 4; iLine < SNAKE_CELL_SIZE && !bOpen; iLine += 5)
	{
		pPainter->FillRect(iX + iLine, iY * SNAKE_CELL_SIZE, 1, SNAKE_CELL_SIZE, RGB(95, 65, 38));
	}
}

void RattlerView::DrawRoom(Painter *pPainter)
{
	for(int iY = 0; iY < RATTLER_ROWS; iY++)
	{
		for(int iX = 0; iX < RATTLER_COLUMNS; iX++)
		{
			const int iLeft = iX * SNAKE_CELL_SIZE;
			const int iTop = iY * SNAKE_CELL_SIZE;
			if(!this->Rules.IsWall(iX, iY))
			{
				pPainter->FillRect(iLeft, iTop, SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, ((iX + iY) & 1) ? COLOR_SAND_LIGHT : COLOR_SAND);
				continue;
			}
			//Two rows of bricks, the second one shifted by a half.
			pPainter->FillRect(iLeft, iTop, SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, COLOR_BRICK_DARK);
			pPainter->FillRect(iLeft, iTop, SNAKE_CELL_SIZE - 1, 9, COLOR_BRICK);
			pPainter->FillRect(iLeft, iTop, SNAKE_CELL_SIZE - 1, 2, COLOR_BRICK_LIGHT);
			pPainter->FillRect(iLeft, iTop + 10, 9, 9, COLOR_BRICK);
			pPainter->FillRect(iLeft, iTop + 10, 9, 2, COLOR_BRICK_LIGHT);
			pPainter->FillRect(iLeft + 10, iTop + 10, 10, 9, COLOR_BRICK);
			pPainter->FillRect(iLeft + 10, iTop + 10, 10, 2, COLOR_BRICK_LIGHT);
		}
	}
	this->DrawDoor(pPainter, 0, this->Rules.IsOpen());
	this->DrawDoor(pPainter, RATTLER_ROWS - 1, this->Rules.Snake(0)->iLength < 3);
	for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN; iApple++)
	{
		const RATTLERAPPLE *pApple = this->Rules.Apple(iApple);
		if(pApple->uKind)
		{
			SnakeArt::DrawApple(pPainter, &pApple->Cell, (pApple->uKind == APPLE_GOLD) ? COLOR_GOLD_APPLE : COLOR_RED_APPLE);
		}
	}
}

void RattlerView::DrawBalls(Painter *pPainter)
{
	const float fPart = GameMath::Min(this->Rules.BallPart(GameMath::Clamp(this->fStep, 0.0f, 1.0f)), 1.0f);
	for(int iBall = 0; iBall < this->Rules.Balls(); iBall++)
	{
		const RATTLERBALL *pBall = this->Rules.Ball(iBall);
		const int iX = GameMath::Round(GameMath::Lerp(SnakeArt::Middle(pBall->Before.iX), SnakeArt::Middle(pBall->Cell.iX), fPart));
		const int iY = GameMath::Round(GameMath::Lerp(SnakeArt::Middle(pBall->Before.iY), SnakeArt::Middle(pBall->Cell.iY), fPart));
		pPainter->FillCircle(iX, iY, 9, RGB(40, 45, 70));
		pPainter->FillCircle(iX, iY, 8, RGB(70, 90, 160));
		pPainter->FillCircle(iX - 3, iY - 3, 2, RGB(210, 220, 250));
	}
}

void RattlerView::OnRender(Painter *pPainter)
{
	this->DrawRoom(pPainter);
	for(int iSnake = this->Rules.Snakes() - 1; iSnake >= 0; iSnake--)
	{
		const RATTLER *pSnake = this->Rules.Snake(iSnake);
		const bool bDying = !iSnake && (this->uState == RACE_DYING || this->uState == RACE_OVER);
		const bool bBlink = bDying && ((int)(this->fDead * 8.0f) & 1);
		if(pSnake->bAlive)
		{
			(iSnake ? this->ComputerArt : this->PlayerArt).Draw(pPainter, pSnake->Cells, pSnake->iLength, &pSnake->OldTail, &pSnake->Going, this->fStep,
				this->fTime, !bDying ? SNAKELOOK_ALIVE : bBlink ? SNAKELOOK_BLINK : SNAKELOOK_DEAD);
		}
	}
	this->DrawBalls(pPainter);

	char sTitle[24];
	char sText[80];
	switch(this->uState)
	{
		case RACE_READY:
			snprintf(sTitle, sizeof(sTitle), "Room %d", this->Rules.Room());
			snprintf(sText, sizeof(sText), "Eat %d apples, then leave at the top - an arrow key or Space starts", this->Rules.ApplesLeft());
			this->DrawMessage(pPainter, sTitle, sText);
			break;
		case RACE_PAUSED:
			this->DrawMessage(pPainter, "Pause", "Space or an arrow key goes on");
			break;
		case RACE_OVER:
			snprintf(sText, sizeof(sText), "%d points, room %d - F2 starts a new game", this->Rules.Score(), this->Rules.Room());
			this->DrawMessage(pPainter, "Game over", sText);
			break;
		case RACE_WON:
			snprintf(sText, sizeof(sText), "All %d rooms, with %d points - F2 starts a new game", RATTLER_ROOMS, this->Rules.Score());
			this->DrawMessage(pPainter, "You won!", sText);
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

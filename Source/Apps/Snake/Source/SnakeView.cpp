////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SNAKE_SNAKEVIEW_CPP_
#define _SNAKE_SNAKEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SnakeView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "SnakeView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_GRASS			RGB(38, 60, 38)
#define COLOR_GRASS_LIGHT	RGB(44, 68, 44)
#define COLOR_SNAKE			RGB(120, 210, 70)
#define COLOR_SNAKE_DARK	RGB(60, 140, 60)
#define COLOR_APPLE			RGB(225, 45, 40)
#define COLOR_BONUS			RGB(255, 200, 40)

#define POINTS_APPLE		10	//Times the speed, 1 to 3.
#define POINTS_BONUS		50
#define FASTEST				0.55f	//The game gets faster with every apple, down to this part of the time for a step.

static const float gStepTimes[3] = { 0.16f, 0.11f, 0.075f };	//Seconds for a step at the start.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SnakeView::SnakeView(void) : Art(COLOR_SNAKE, COLOR_SNAKE_DARK)
{
	this->fTime = 0.0f;
	this->AppleSound.Load("Snake", "Apple.wav");
	this->BonusSound.Load("Snake", "Bonus.wav");
	this->CrashSound.Load("Snake", "Crash.wav");
	this->SetResolution(SNAKE_VIEW_WIDTH, SNAKE_VIEW_HEIGHT);
	this->NewGame(1, true);
}

void SnakeView::NewGame(int iSpeed, bool bWalls)
{
	this->iSpeed = iSpeed;
	this->iScore = 0;
	this->fStep = 1.0f;
	this->fDead = 0.0f;
	this->uState = SNAKE_READY;
	this->Rules.Start(bWalls);
	this->ScoreChanged.Raise(this);
}

void SnakeView::Pause(void)
{
	if(this->uState == SNAKE_PLAYING)
	{
		this->uState = SNAKE_PAUSED;
	}
	else if(this->uState == SNAKE_PAUSED)
	{
		this->uState = SNAKE_PLAYING;
	}
}

//The first turn also starts the game, or goes on after a pause.
void SnakeView::Turn(int iX, int iY)
{
	if(this->uState != SNAKE_OVER)
	{
		this->uState = SNAKE_PLAYING;
		this->Rules.Turn(iX, iY);
	}
}

bool SnakeView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return GameView::OnKeyDown(pKey);
	}
	switch(pKey->uKey)
	{
		case KEY_ARROWLEFT:
		case KEY_A: this->Turn(-1, 0); return true;
		case KEY_ARROWRIGHT:
		case KEY_D: this->Turn(1, 0); return true;
		case KEY_ARROWUP:
		case KEY_W: this->Turn(0, -1); return true;
		case KEY_ARROWDOWN:
		case KEY_S: this->Turn(0, 1); return true;
		case KEY_SPACE:
		case KEY_P: this->Pause(); return true;
	}
	return GameView::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Seconds for a step: shorter with every apple.
float SnakeView::StepTime(void)
{
	return gStepTimes[this->iSpeed] * GameMath::Max(1.0f - 0.01f * (float)this->Rules.Eaten(), FASTEST);
}

void SnakeView::OnUpdate(float fSeconds)
{
	this->fTime += fSeconds;
	if(this->uState == SNAKE_OVER)
	{
		this->fDead += fSeconds;
		return;
	}
	if(this->uState == SNAKE_PLAYING && !this->HasKeyboard())
	{
		this->uState = SNAKE_PAUSED; //Another window is active.
	}
	if(this->uState != SNAKE_PLAYING)
	{
		return;
	}

	this->fStep += fSeconds / this->StepTime();
	while(this->fStep >= 1.0f && this->uState == SNAKE_PLAYING)
	{
		this->fStep -= 1.0f;
		if(!this->Rules.Step() || this->Rules.IsFull())
		{
			this->fStep = 1.0f;
			this->uState = SNAKE_OVER;
			(this->Rules.IsFull() ? &this->BonusSound : &this->CrashSound)->Play();
			this->GameOver.Raise(this);
		}
		else if(this->Rules.AteApple() || this->Rules.AteBonus())
		{
			(this->Rules.AteBonus() ? &this->BonusSound : &this->AppleSound)->Play();
			this->iScore += (this->iSpeed + 1) * (this->Rules.AteBonus() ? POINTS_BONUS : POINTS_APPLE);
			this->ScoreChanged.Raise(this);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

void SnakeView::DrawBoard(Painter *pPainter)
{
	for(int iY = 0; iY < SNAKE_ROWS; iY++)
	{
		for(int iX = 0; iX < SNAKE_COLUMNS; iX++)
		{
			pPainter->FillRect(iX * SNAKE_CELL_SIZE, iY * SNAKE_CELL_SIZE, SNAKE_CELL_SIZE, SNAKE_CELL_SIZE,
				((iX + iY) & 1) ? COLOR_GRASS_LIGHT : COLOR_GRASS);
		}
	}
}

void SnakeView::DrawFood(Painter *pPainter)
{
	const SNAKECELL *pApple = this->Rules.Apple();
	if(pApple->iX >= 0)
	{
		SnakeArt::DrawApple(pPainter, pApple, COLOR_APPLE);
	}
	const int iLeft = this->Rules.BonusSteps();
	//It blinks before it goes away.
	if(iLeft && (iLeft > 15 || (iLeft & 1)))
	{
		const int iX = GameMath::Round(SnakeArt::Middle(this->Rules.Bonus()->iX));
		const int iY = GameMath::Round(SnakeArt::Middle(this->Rules.Bonus()->iY));
		const float fSize = 10.0f + 2.0f * GameMath::Sin(this->fTime * 8.0f);
		//A star: five triangles from the middle to the points.
		for(int iPoint = 0; iPoint < 5; iPoint++)
		{
			const Vector2 vPoint = Vector2::FromAngle(TWO_PI * (float)iPoint / 5.0f - PI / 2.0f) * fSize;
			const Vector2 vSide(-vPoint.fY * 0.42f, vPoint.fX * 0.42f);
			pPainter->FillTriangle(iX + GameMath::Round(vPoint.fX), iY + GameMath::Round(vPoint.fY),
				iX + GameMath::Round(vSide.fX), iY + GameMath::Round(vSide.fY),
				iX - GameMath::Round(vSide.fX), iY - GameMath::Round(vSide.fY), COLOR_BONUS);
		}
	}
}

void SnakeView::OnRender(Painter *pPainter)
{
	this->DrawBoard(pPainter);
	this->DrawFood(pPainter);
	const bool bDead = this->uState == SNAKE_OVER;
	const bool bBlink = bDead && this->fDead < 1.2f && ((int)(this->fDead * 8.0f) & 1);
	this->Art.Draw(pPainter, this->Rules.Body(0), this->Rules.Length(), this->Rules.OldTail(), this->Rules.Direction(), this->fStep, this->fTime,
		!bDead ? SNAKELOOK_ALIVE : bBlink ? SNAKELOOK_BLINK : SNAKELOOK_DEAD);
	char sText[64];
	switch(this->uState)
	{
		case SNAKE_READY:
			this->DrawMessage(pPainter, "Snake", "The arrow keys or W A S D start");
			break;
		case SNAKE_PAUSED:
			this->DrawMessage(pPainter, "Pause", "Space or an arrow key goes on");
			break;
		case SNAKE_OVER:
			if(this->fDead > 0.8f)
			{
				snprintf(sText, sizeof(sText), "%d points with %d apples - F2 starts a new game", this->iScore, this->Rules.Eaten());
				this->DrawMessage(pPainter, this->Rules.IsFull() ? "You won!" : "Game over", sText);
			}
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

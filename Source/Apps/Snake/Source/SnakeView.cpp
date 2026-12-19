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
#define COLOR_SNAKE_DEAD	RGB(150, 150, 140)
#define COLOR_APPLE			RGB(225, 45, 40)
#define COLOR_BONUS			RGB(255, 200, 40)

#define BODY_RADIUS			8
#define HEAD_RADIUS			10
#define POINTS_APPLE		10	//Times the speed, 1 to 3.
#define POINTS_BONUS		50
#define FASTEST				0.55f	//The game gets faster with every apple, down to this part of the time for a step.

static const float gStepTimes[3] = { 0.16f, 0.11f, 0.075f };	//Seconds for a step at the start.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The middle of a cell in the picture.
static float Middle(int iCell)
{
	return ((float)iCell + 0.5f) * SNAKE_CELL_SIZE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SnakeView::SnakeView(void)
{
	this->fTime = 0.0f;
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
			this->GameOver.Raise(this);
		}
		else if(this->Rules.AteApple() || this->Rules.AteBonus())
		{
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

//A piece of the snake with round ends, straight across or down.
void SnakeView::DrawLink(Painter *pPainter, float fX1, float fY1, float fX2, float fY2, int iRadius, uint uColor)
{
	const int iX1 = GameMath::Round(GameMath::Min(fX1, fX2));
	const int iY1 = GameMath::Round(GameMath::Min(fY1, fY2));
	const int iX2 = GameMath::Round(GameMath::Max(fX1, fX2));
	const int iY2 = GameMath::Round(GameMath::Max(fY1, fY2));
	pPainter->FillCircle(iX1, iY1, iRadius, uColor);
	pPainter->FillCircle(iX2, iY2, iRadius, uColor);
	if(iX1 == iX2)
	{
		pPainter->FillRect(iX1 - iRadius, iY1, 2 * iRadius + 1, iY2 - iY1 + 1, uColor);
	}
	else{
		pPainter->FillRect(iX1, iY1 - iRadius, iX2 - iX1 + 1, 2 * iRadius + 1, uColor);
	}
}

//From the end to the head, each piece from its cell to the one before it.
void SnakeView::DrawSnake(Painter *pPainter)
{
	const int iLength = this->Rules.Length();
	const float fPart = GameMath::Clamp(this->fStep, 0.0f, 1.0f);
	const bool bBlink = this->uState == SNAKE_OVER && this->fDead < 1.2f && ((int)(this->fDead * 8.0f) & 1);
	for(int iCell = iLength - 1; iCell >= 0; iCell--)
	{
		const SNAKECELL *pTo = this->Rules.Body(iCell);
		const SNAKECELL *pFrom = (iCell == iLength - 1) ? this->Rules.OldTail() : this->Rules.Body(iCell + 1);
		int iStepX = pTo->iX - pFrom->iX;
		int iStepY = pTo->iY - pFrom->iY;
		//Through the edge: the direction is the other way, and the distance one cell.
		const bool bWrapped = GameMath::Abs(iStepX) > 1 || GameMath::Abs(iStepY) > 1;
		if(bWrapped)
		{
			iStepX = (iStepX > 1) ? -1 : (iStepX < -1) ? 1 : 0;
			iStepY = (iStepY > 1) ? -1 : (iStepY < -1) ? 1 : 0;
		}

		//The first piece grows towards the head, the last one shrinks away from where the end was.
		const float fStart = (iCell == iLength - 1) ? fPart : 0.0f;
		const float fEnd = (iCell == 0) ? fPart : 1.0f;
		const uint uColor = (this->uState == SNAKE_OVER) ? (bBlink ? COLOR_APPLE : COLOR_SNAKE_DEAD)
			: GameMath::MixColors(COLOR_SNAKE, COLOR_SNAKE_DARK, (uint)(iCell * 256 / iLength));
		const float fMoveX = (float)(iStepX * SNAKE_CELL_SIZE);
		const float fMoveY = (float)(iStepY * SNAKE_CELL_SIZE);
		const float fFromX = Middle(pFrom->iX);
		const float fFromY = Middle(pFrom->iY);
		this->DrawLink(pPainter, fFromX + fMoveX * fStart, fFromY + fMoveY * fStart, fFromX + fMoveX * fEnd, fFromY + fMoveY * fEnd,
			BODY_RADIUS, uColor);
		if(bWrapped)
		{
			//The same piece on the other side, where it comes in.
			const float fToX = Middle(pTo->iX) - fMoveX;
			const float fToY = Middle(pTo->iY) - fMoveY;
			this->DrawLink(pPainter, fToX + fMoveX * fStart, fToY + fMoveY * fStart, fToX + fMoveX * fEnd, fToY + fMoveY * fEnd,
				BODY_RADIUS, uColor);
		}
		if(iCell == 0)
		{
			this->DrawHead(pPainter, Middle(pTo->iX) - fMoveX * (1.0f - fPart), Middle(pTo->iY) - fMoveY * (1.0f - fPart));
			if(bWrapped)
			{
				this->DrawHead(pPainter, fFromX + fMoveX * fPart, fFromY + fMoveY * fPart);
			}
		}
	}
}

void SnakeView::DrawHead(Painter *pPainter, float fX, float fY)
{
	const int iX = GameMath::Round(fX);
	const int iY = GameMath::Round(fY);
	const SNAKECELL *pTo = this->Rules.Direction();
	const bool bDead = this->uState == SNAKE_OVER;

	//A tongue now and then.
	if(!bDead && (int)(this->fTime * 3.0f) % 5 == 0)
	{
		pPainter->FillRect(iX + pTo->iX * 13 - (pTo->iX ? 4 : 1), iY + pTo->iY * 13 - (pTo->iY ? 4 : 1), pTo->iX ? 9 : 2, pTo->iY ? 9 : 2, COLOR_APPLE);
	}
	pPainter->FillCircle(iX, iY, HEAD_RADIUS, bDead ? COLOR_SNAKE_DEAD : COLOR_SNAKE);
	for(int iSide = -1; iSide <= 1; iSide += 2)
	{
		const int iEyeX = iX + pTo->iX * 3 + pTo->iY * iSide * 5;
		const int iEyeY = iY + pTo->iY * 3 + pTo->iX * iSide * 5;
		if(bDead)
		{
			pPainter->DrawLine(iEyeX - 2, iEyeY - 2, iEyeX + 2, iEyeY + 2, RGB(0, 0, 0));
			pPainter->DrawLine(iEyeX - 2, iEyeY + 2, iEyeX + 2, iEyeY - 2, RGB(0, 0, 0));
		}
		else{
			pPainter->FillCircle(iEyeX, iEyeY, 3, RGB(255, 255, 255));
			pPainter->FillRect(iEyeX + pTo->iX - 1, iEyeY + pTo->iY - 1, 3, 3, RGB(0, 0, 0));
		}
	}
}

void SnakeView::DrawFood(Painter *pPainter)
{
	const SNAKECELL *pApple = this->Rules.Apple();
	if(pApple->iX >= 0)
	{
		const int iX = GameMath::Round(Middle(pApple->iX));
		const int iY = GameMath::Round(Middle(pApple->iY)) + 1;
		pPainter->FillCircle(iX - 2, iY, 6, COLOR_APPLE);
		pPainter->FillCircle(iX + 2, iY, 6, COLOR_APPLE);
		pPainter->FillRect(iX - 5, iY - 4, 3, 2, RGB(255, 160, 150));
		pPainter->FillRect(iX, iY - 9, 2, 5, RGB(110, 70, 30));
		pPainter->FillTriangle(iX + 2, iY - 6, iX + 7, iY - 10, iX + 7, iY - 6, RGB(90, 190, 60));
	}
	const int iLeft = this->Rules.BonusSteps();
	//It blinks before it goes away.
	if(iLeft && (iLeft > 15 || (iLeft & 1)))
	{
		const int iX = GameMath::Round(Middle(this->Rules.Bonus()->iX));
		const int iY = GameMath::Round(Middle(this->Rules.Bonus()->iY));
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

//A large line and a small one, over a darker board.
void SnakeView::DrawMessage(Painter *pPainter, const char *sTitle, const char *sText)
{
	const int iScale = 4;
	const Rect rBox(0, SNAKE_VIEW_HEIGHT / 2 - 80, SNAKE_VIEW_WIDTH, 130);
	pPainter->BlendRect(rBox, RGB(0, 0, 0), 150);
	const int iX = (SNAKE_VIEW_WIDTH - Painter::TextWidth(sTitle) * iScale) / 2;
	pPainter->DrawTextScaled(iX + 3, rBox.iY + 17, sTitle, RGB(0, 0, 0), iScale);
	pPainter->DrawTextScaled(iX, rBox.iY + 14, sTitle, RGB(255, 255, 255), iScale);
	pPainter->DrawTextAligned(Rect(0, rBox.iY + 92, SNAKE_VIEW_WIDTH, LINE_HEIGHT), sText, RGB(220, 230, 210), TEXTALIGN_CENTER);
}

void SnakeView::OnRender(Painter *pPainter)
{
	this->DrawBoard(pPainter);
	this->DrawFood(pPainter);
	this->DrawSnake(pPainter);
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

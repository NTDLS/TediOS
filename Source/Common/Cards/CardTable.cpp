////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CARDS_CARDTABLE_CPP_
#define _CARDS_CARDTABLE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of CardTable.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "CardTable.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_TARGET		RGB(255, 225, 90)
#define COLOR_CHOSEN		RGB(90, 200, 255)

#define STEP_HIDDEN			8	//How much of a card in a column is visible below the next one.
#define STEP_FACE_UP		30
#define FAN_STEP			18
#define FAN_CARDS			3
#define DRAG_START			4	//Pixels. Less is a click.

#define STEP_INTERVAL		0.08f	//Seconds for each card.
#define JUMP_GRAVITY		1500.0f
#define JUMP_BOUNCE			0.82f	//The part of its speed that a card keeps.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CardTable::CardTable(CardGame *pRules, int iWidth, int iHeight)
{
	this->pRules = pRules;
	this->bStarted = false;
	this->uStarted = 0;
	this->iSeconds = 0;
	this->iDragPile = this->iChosenPile = -1;
	this->iDragIndex = this->iChosenIndex = 0;
	this->bDragged = false;
	this->iMouseX = this->iMouseY = this->iGrabX = this->iGrabY = 0;
	this->bJumping = false;
	this->fUntilNext = 0.0f;
	for(int iPile = 0; iPile < CARDGAME_MAX_PILES; iPile++)
	{
		this->SetPlace(iPile, 0, 0, FRAME_NONE);
	}
	this->SetResolution(iWidth, iHeight);
}

bool CardTable::LoadCards(const char *sGame)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(sGame, "Cards.png", sPath);
	return this->Pictures.Load(sPath, CARD_WIDTH, CARD_HEIGHT);
}

void CardTable::SetPlace(int iPile, int iX, int iY, int iEmptyFrame)
{
	PLACE *pPlace = &this->Places[iPile];
	pPlace->iX = iX;
	pPlace->iY = iY;
	pPlace->iEmptyFrame = iEmptyFrame;
	pPlace->iBottom = 0;
	pPlace->bFan = pPlace->bGoal = false;
}

void CardTable::SetColumn(int iPile, int iBottom)
{
	this->Places[iPile].iBottom = iBottom;
}

void CardTable::Deal(uint uSeed)
{
	this->Stop(); //The end of the last game could still be running.
	this->bJumping = false;
	this->iDragPile = this->iChosenPile = -1;
	this->bStarted = false;
	this->iSeconds = 0;
	this->pRules->Deal(uSeed);
	this->RenderNow();
	this->Changed.Raise(this);
}

int CardTable::Seconds(void)
{
	return this->bStarted ? (int)((GetTickCount() - this->uStarted) / 1000) : this->iSeconds;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where things are.

//How far the next card is below one that is face up. Smaller when the column would not fit on the table.
int CardTable::ColumnStep(int iPile)
{
	int iHidden = 0;
	while(iHidden < this->pRules->Count(iPile) && !this->pRules->IsFaceUp(iPile, iHidden))
	{
		iHidden++;
	}
	const int iSteps = this->pRules->Count(iPile) - iHidden - 1;
	const int iRoom = this->Places[iPile].iBottom - this->Places[iPile].iY - CARD_HEIGHT - iHidden * STEP_HIDDEN;
	return (iSteps > 0 && iRoom / iSteps < STEP_FACE_UP) ? iRoom / iSteps : STEP_FACE_UP;
}

//The place of a card, or the one that a card with this index would get.
Rect CardTable::CardRect(int iPile, int iIndex)
{
	const PLACE *pPlace = &this->Places[iPile];
	Rect rCard(pPlace->iX, pPlace->iY, CARD_WIDTH, CARD_HEIGHT);
	if(pPlace->iBottom)
	{
		const int iFaceUpStep = this->ColumnStep(iPile);
		for(int iCard = 0; iCard < iIndex; iCard++)
		{
			rCard.iY += this->pRules->IsFaceUp(iPile, iCard) ? iFaceUpStep : STEP_HIDDEN;
		}
	}
	else if(pPlace->bFan)
	{
		const int iFirst = GameMath::Max(this->pRules->Count(iPile) - FAN_CARDS, 0);
		rCard.iX += GameMath::Max(iIndex - iFirst, 0) * FAN_STEP;
	}
	return rCard;
}

//The card that can be seen at this place. For an empty pile, the index is -1. False if there is no pile. A pile with a higher
//	number is drawn over the others, so it comes first here.
bool CardTable::CardAt(int iX, int iY, int *pPile, int *pIndex)
{
	for(int iPile = this->pRules->Piles() - 1; iPile >= 0; iPile--)
	{
		const int iCount = this->pRules->Count(iPile);
		if(!iCount && this->Places[iPile].iEmptyFrame == FRAME_NONE)
		{
			continue;
		}
		for(int iIndex = iCount - 1; iIndex >= (iCount ? 0 : -1); iIndex--)
		{
			if(this->CardRect(iPile, GameMath::Max(iIndex, 0)).Contains(iX, iY))
			{
				*pPile = iPile;
				*pIndex = iIndex;
				return true;
			}
		}
	}
	return false;
}

//The pile that the cards would go to when they were dropped now, -1 for none: the one that the first card covers most, of those
//	that the rules allow. So it does not have to be exactly on it.
int CardTable::DropTarget(void)
{
	const Rect rCard(this->iMouseX - this->iGrabX, this->iMouseY - this->iGrabY, CARD_WIDTH, CARD_HEIGHT);
	int iBest = -1;
	int iBestSize = 0;
	for(int iPile = 0; iPile < this->pRules->Piles(); iPile++)
	{
		const Rect rCovered = rCard.Intersect(this->CardRect(iPile, GameMath::Max(this->pRules->Count(iPile) - 1, 0)));
		const int iSize = rCovered.iWidth * rCovered.iHeight;
		if(iSize > iBestSize && iPile != this->iDragPile && this->pRules->CanMove(this->iDragPile, this->iDragIndex, iPile))
		{
			iBest = iPile;
			iBestSize = iSize;
		}
	}
	return iBest;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Playing.

//After every move: starts the clock with the first one, and notices the end of the game.
void CardTable::AfterMove(void)
{
	if(!this->bStarted)
	{
		this->bStarted = true;
		this->uStarted = GetTickCount();
	}
	if(this->pRules->IsWon())
	{
		this->iSeconds = this->Seconds();
		this->bStarted = false;
		this->StartJumping();
		this->Changed.Raise(this);
		this->Won.Raise(this);
		return;
	}
	int iFrom;
	int iTo;
	if(!this->IsRunning() && this->pRules->FindStep(&iFrom, &iTo))
	{
		this->fUntilNext = STEP_INTERVAL;
		this->Start(); //OnUpdate() moves the rest.
	}
	this->RenderNow();
	this->Changed.Raise(this);
}

bool CardTable::TryMove(int iFrom, int iIndex, int iTo)
{
	if(!this->pRules->Move(iFrom, iIndex, iTo))
	{
		return false;
	}
	this->AfterMove();
	return true;
}

void CardTable::ClickPile(int iPile)
{
	if(this->iDragPile < 0 && !this->IsRunning() && !this->pRules->IsWon() && this->pRules->Click(iPile))
	{
		this->iChosenPile = -1;
		this->AfterMove();
	}
}

void CardTable::Undo(void)
{
	if(this->iDragPile < 0 && !this->pRules->IsWon() && this->pRules->Undo())
	{
		this->Stop(); //Else the game would go on with its own moves.
		this->iChosenPile = -1;
		this->RenderNow();
		this->Changed.Raise(this);
	}
}

void CardTable::MoveAllUp(void)
{
	if(this->iDragPile >= 0 || this->IsRunning() || this->pRules->IsWon())
	{
		return;
	}
	bool bMoved = false;
	for(int iPile = 0; iPile < this->pRules->Piles(); iPile++)
	{
		if(this->pRules->MoveUp(iPile))
		{
			bMoved = true;
			iPile = -1; //It can make room for one of an earlier pile.
		}
	}
	if(bMoved)
	{
		this->iChosenPile = -1;
		this->AfterMove();
	}
}

//A card that was chosen goes to where the second click is. Else the click belongs to the pile, or it starts to drag.
void CardTable::OnMouseDown(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseDown(pMouse);
	this->iMouseX = this->ToViewX(pMouse->iX);
	this->iMouseY = this->ToViewY(pMouse->iY);
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || this->IsRunning() || this->pRules->IsWon())
	{
		return;
	}
	int iPile;
	int iIndex;
	if(!this->CardAt(this->iMouseX, this->iMouseY, &iPile, &iIndex))
	{
		this->iChosenPile = -1;
		this->RenderNow();
		return;
	}
	if(this->iChosenPile >= 0 && this->iChosenPile != iPile)
	{
		const int iFrom = this->iChosenPile;
		this->iChosenPile = -1;
		if(this->TryMove(iFrom, this->iChosenIndex, iPile))
		{
			return;
		}
	}
	if(iIndex == this->pRules->Count(iPile) - 1 && this->pRules->CanClick(iPile))
	{
		this->ClickPile(iPile);
		return;
	}
	if(iIndex >= 0 && this->pRules->CanTake(iPile, iIndex))
	{
		const Rect rCard = this->CardRect(iPile, iIndex);
		this->iDragPile = iPile;
		this->iDragIndex = iIndex;
		this->bDragged = false;
		this->iGrabX = this->iMouseX - rCard.iX;
		this->iGrabY = this->iMouseY - rCard.iY;
	}
	this->RenderNow();
}

void CardTable::OnMouseMove(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseMove(pMouse);
	const int iX = this->ToViewX(pMouse->iX);
	const int iY = this->ToViewY(pMouse->iY);
	if(this->iDragPile >= 0)
	{
		if(!this->bDragged && GameMath::Abs(iX - this->iMouseX) < DRAG_START && GameMath::Abs(iY - this->iMouseY) < DRAG_START)
		{
			return; //iMouseX stays where the button was pressed.
		}
		this->bDragged = true;
		this->iChosenPile = -1;
	}
	this->iMouseX = iX;
	this->iMouseY = iY;
	if(this->iDragPile >= 0)
	{
		this->RenderNow();
	}
}

void CardTable::OnMouseUp(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseUp(pMouse);
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || this->iDragPile < 0)
	{
		return;
	}
	const int iFrom = this->iDragPile;
	const int iTarget = this->bDragged ? this->DropTarget() : -1;
	this->iDragPile = -1;
	if(!this->bDragged)
	{
		//The same card again lets go of it.
		this->iChosenPile = (this->iChosenPile == iFrom && this->iChosenIndex == this->iDragIndex) ? -1 : iFrom;
		this->iChosenIndex = this->iDragIndex;
	}
	if(iTarget < 0 || !this->TryMove(iFrom, this->iDragIndex, iTarget))
	{
		this->RenderNow(); //Back where they came from.
	}
}

void CardTable::OnDoubleClick(void)
{
	int iPile;
	int iIndex;
	if(!this->IsRunning() && !this->pRules->IsWon() && this->CardAt(this->iMouseX, this->iMouseY, &iPile, &iIndex)
		&& iIndex >= 0 && iIndex == this->pRules->Count(iPile) - 1 && this->pRules->MoveUp(iPile))
	{
		this->iDragPile = this->iChosenPile = -1;
		this->AfterMove();
	}
	GameView::OnDoubleClick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The end of the game.

void CardTable::StartJumping(void)
{
	this->iDragPile = this->iChosenPile = -1;
	this->RenderNow(); //The last picture of the table, that the cards are drawn over.
	memset(this->iJumped, 0, sizeof(this->iJumped));
	this->iJumpCard = -1;
	this->iJumpPile = -1;
	this->bJumping = true;
	this->Start();
}

//The next card, from each goal in turn and from the top down. False when all of them are gone.
bool CardTable::NextJumper(void)
{
	const int iPiles = this->pRules->Piles();
	for(int iTry = 0; iTry < iPiles; iTry++)
	{
		this->iJumpPile = (this->iJumpPile + 1) % iPiles;
		const int iIndex = this->pRules->Count(this->iJumpPile) - 1 - this->iJumped[this->iJumpPile];
		if(this->Places[this->iJumpPile].bGoal && iIndex >= 0)
		{
			this->iJumped[this->iJumpPile]++;
			this->iJumpCard = this->pRules->Card(this->iJumpPile, iIndex);
			this->fJumpX = (float)this->Places[this->iJumpPile].iX;
			this->fJumpY = (float)this->Places[this->iJumpPile].iY;
			this->fJumpSpeedX = (float)this->Dice.Range(120, 420) * (this->Dice.Chance(65) ? -1.0f : 1.0f);
			this->fJumpSpeedY = (float)this->Dice.Range(-300, 60);
			return true;
		}
	}
	return false;
}

//Only runs while the game makes its own moves, and while the cards jump. Otherwise the table is drawn after each change.
void CardTable::OnUpdate(float fSeconds)
{
	if(!this->bJumping)
	{
		this->fUntilNext -= fSeconds;
		if(this->fUntilNext <= 0.0f)
		{
			this->fUntilNext = STEP_INTERVAL;
			if(this->pRules->Step())
			{
				this->AfterMove();
			}
			else{
				this->Stop();
			}
		}
		return;
	}

	if(this->iJumpCard < 0 || this->fJumpX < (float)-CARD_WIDTH || this->fJumpX > (float)this->ViewWidth())
	{
		if(!this->NextJumper())
		{
			this->Stop();
		}
		return;
	}
	const float fFloor = (float)(this->ViewHeight() - CARD_HEIGHT);
	this->fJumpSpeedY += JUMP_GRAVITY * fSeconds;
	this->fJumpX += this->fJumpSpeedX * fSeconds;
	this->fJumpY += this->fJumpSpeedY * fSeconds;
	if(this->fJumpY > fFloor)
	{
		this->fJumpY = fFloor;
		this->fJumpSpeedY = -this->fJumpSpeedY * JUMP_BOUNCE;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//A line around a card, or around the place of one.
void CardTable::DrawFrame(Painter *pPainter, int iPile, int iIndex)
{
	const uint uColor = (iPile == this->iChosenPile) ? COLOR_CHOSEN : COLOR_TARGET;
	const Rect rCard = this->CardRect(iPile, iIndex);
	pPainter->DrawRoundRect(rCard, 6, uColor);
	pPainter->DrawRoundRect(Rect(rCard.iX + 1, rCard.iY + 1, rCard.iWidth - 2, rCard.iHeight - 2), 5, uColor);
}

//Without the cards that are being dragged.
void CardTable::DrawPile(Painter *pPainter, int iPile)
{
	const PLACE *pPlace = &this->Places[iPile];
	const bool bDragged = iPile == this->iDragPile && this->bDragged;
	const int iCount = bDragged ? this->iDragIndex : this->pRules->Count(iPile);
	if(iCount == 0)
	{
		if(pPlace->iEmptyFrame != FRAME_NONE)
		{
			this->Pictures.Draw(pPainter, this->pRules->CanClick(iPile) ? FRAME_AGAIN : pPlace->iEmptyFrame, pPlace->iX, pPlace->iY);
		}
		return;
	}
	//Of a pile with everything in one place, only the cards on top can be seen.
	const int iFirst = pPlace->iBottom ? 0 : GameMath::Max(iCount - (pPlace->bFan ? FAN_CARDS + 1 : 1), 0);
	for(int iIndex = iFirst; iIndex < iCount; iIndex++)
	{
		const Rect rCard = this->CardRect(iPile, iIndex);
		this->Pictures.Draw(pPainter, this->pRules->IsFaceUp(iPile, iIndex) ? this->pRules->Card(iPile, iIndex) : FRAME_BACK, rCard.iX, rCard.iY);
		if(iPile == this->iChosenPile && iIndex >= this->iChosenIndex)
		{
			this->DrawFrame(pPainter, iPile, iIndex);
		}
	}
}

void CardTable::OnRender(Painter *pPainter)
{
	if(this->bJumping)
	{
		//Over what is there: each card leaves a trail.
		if(this->iJumpCard >= 0)
		{
			this->Pictures.Draw(pPainter, this->iJumpCard, GameMath::Round(this->fJumpX), GameMath::Round(this->fJumpY));
		}
		return;
	}

	pPainter->FillRect(0, 0, this->ViewWidth(), this->ViewHeight(), COLOR_TABLE);
	for(int iPile = 0; iPile < this->pRules->Piles(); iPile++)
	{
		this->DrawPile(pPainter, iPile);
	}
	if(this->iDragPile < 0 || !this->bDragged)
	{
		return;
	}

	const int iTarget = this->DropTarget();
	if(iTarget >= 0)
	{
		this->DrawFrame(pPainter, iTarget, GameMath::Max(this->pRules->Count(iTarget) - 1, 0));
	}
	const int iStep = this->ColumnStep(this->iDragPile);
	for(int iIndex = this->iDragIndex; iIndex < this->pRules->Count(this->iDragPile); iIndex++)
	{
		this->Pictures.Draw(pPainter, this->pRules->Card(this->iDragPile, iIndex), this->iMouseX - this->iGrabX,
			this->iMouseY - this->iGrabY + (iIndex - this->iDragIndex) * iStep);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

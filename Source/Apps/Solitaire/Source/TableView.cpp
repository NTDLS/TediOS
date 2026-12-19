////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOLITAIRE_TABLEVIEW_CPP_
#define _SOLITAIRE_TABLEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TableView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "TableView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_TABLE			RGB(20, 110, 60)
#define COLOR_TARGET		RGB(255, 225, 90)

//The frames of Cards.png after the cards themselves: spades, hearts, diamonds and clubs, from the ace to the king.
#define FRAME_BACK			52
#define FRAME_EMPTY			53
#define FRAME_FOUNDATION	54	//One for each suit.
#define FRAME_AGAIN			58	//The stock is empty, a click brings the waste back.

#define COLUMN_TOP			(2 * TABLE_GAP + CARD_HEIGHT)
#define STEP_HIDDEN			8	//How much of a card in a column is visible below the next one.
#define STEP_FACE_UP		30
#define WASTE_STEP			18	//The last three cards of the waste are next to each other.

#define FINISH_INTERVAL		0.08f	//Seconds for each card.
#define JUMP_GRAVITY		1500.0f
#define JUMP_BOUNCE			0.82f	//The part of its speed that a card keeps.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TableView::TableView(void)
{
	this->bStarted = false;
	this->uStarted = 0;
	this->iSeconds = 0;
	this->iDragPile = -1;
	this->iDragIndex = 0;
	this->bJumping = false;
	this->fUntilNext = 0.0f;
	this->SetResolution(TABLE_WIDTH, TABLE_HEIGHT);
}

bool TableView::LoadCards(void)
{
	char sPath[PROGRAM_MAX_PATH];
	GameData::GetPath("Solitaire", "Cards.png", sPath);
	return this->Pictures.Load(sPath, CARD_WIDTH, CARD_HEIGHT);
}

void TableView::Deal(uint uSeed, int iDrawCount)
{
	this->Stop(); //The end of the last game could still be running.
	this->bJumping = false;
	this->iDragPile = -1;
	this->bStarted = false;
	this->iSeconds = 0;
	this->Rules.Deal(uSeed, iDrawCount);
	this->RenderNow();
	this->Changed.Raise(this);
}

int TableView::Seconds(void)
{
	return this->bStarted ? (int)((GetTickCount() - this->uStarted) / 1000) : this->iSeconds;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where things are.

//How far the next card is below this one. The steps get smaller when the column would not fit on the table.
int TableView::ColumnStep(int iPile, bool bFaceUp)
{
	if(!bFaceUp)
	{
		return STEP_HIDDEN;
	}
	int iHidden = 0;
	while(iHidden < this->Rules.Count(iPile) && !this->Rules.IsFaceUp(iPile, iHidden))
	{
		iHidden++;
	}
	const int iSteps = this->Rules.Count(iPile) - iHidden - 1;
	const int iRoom = TABLE_HEIGHT - TABLE_GAP - COLUMN_TOP - CARD_HEIGHT - iHidden * STEP_HIDDEN;
	return (iSteps > 0 && iRoom / iSteps < STEP_FACE_UP) ? iRoom / iSteps : STEP_FACE_UP;
}

//The place of a card, or the one that a card with this index would get.
Rect TableView::CardRect(int iPile, int iIndex)
{
	const int iFullStep = CARD_WIDTH + TABLE_GAP;
	if(iPile >= PILE_COLUMN)
	{
		int iY = COLUMN_TOP;
		const int iFaceUpStep = this->ColumnStep(iPile, true);
		for(int iCard = 0; iCard < iIndex; iCard++)
		{
			iY += this->Rules.IsFaceUp(iPile, iCard) ? iFaceUpStep : STEP_HIDDEN;
		}
		return Rect(TABLE_GAP + (iPile - PILE_COLUMN) * iFullStep, iY, CARD_WIDTH, CARD_HEIGHT);
	}
	if(iPile >= PILE_FOUNDATION)
	{
		return Rect(TABLE_GAP + (3 + iPile - PILE_FOUNDATION) * iFullStep, TABLE_GAP, CARD_WIDTH, CARD_HEIGHT);
	}
	if(iPile == PILE_WASTE)
	{
		//Only the last three are next to each other.
		const int iFirst = GameMath::Max(this->Rules.Count(PILE_WASTE) - 3, 0);
		return Rect(TABLE_GAP + iFullStep + GameMath::Max(iIndex - iFirst, 0) * WASTE_STEP, TABLE_GAP, CARD_WIDTH, CARD_HEIGHT);
	}
	return Rect(TABLE_GAP, TABLE_GAP, CARD_WIDTH, CARD_HEIGHT);
}

//The card that can be seen at this place. For an empty pile, the index is -1. False if there is no pile.
bool TableView::CardAt(int iX, int iY, int *pPile, int *pIndex)
{
	for(int iPile = 0; iPile < PILE_COUNT; iPile++)
	{
		for(int iIndex = this->Rules.Count(iPile) - 1; iIndex >= -1; iIndex--)
		{
			if((iIndex >= 0 || !this->Rules.Count(iPile)) && this->CardRect(iPile, GameMath::Max(iIndex, 0)).Contains(iX, iY))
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
int TableView::DropTarget(void)
{
	const Rect rCard(this->iMouseX - this->iGrabX, this->iMouseY - this->iGrabY, CARD_WIDTH, CARD_HEIGHT);
	int iBest = -1;
	int iBestSize = 0;
	for(int iPile = PILE_FOUNDATION; iPile < PILE_COUNT; iPile++)
	{
		const Rect rCovered = rCard.Intersect(this->CardRect(iPile, GameMath::Max(this->Rules.Count(iPile) - 1, 0)));
		const int iSize = rCovered.iWidth * rCovered.iHeight;
		if(iSize > iBestSize && this->Rules.CanMove(this->iDragPile, this->iDragIndex, iPile))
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
void TableView::AfterMove(void)
{
	if(!this->bStarted)
	{
		this->bStarted = true;
		this->uStarted = GetTickCount();
	}
	if(this->Rules.IsWon())
	{
		this->iSeconds = this->Seconds();
		this->bStarted = false;
		this->StartJumping();
		this->Changed.Raise(this);
		this->Won.Raise(this);
		return;
	}
	if(this->Rules.CanFinish() && !this->IsRunning())
	{
		this->fUntilNext = FINISH_INTERVAL;
		this->Start(); //OnUpdate() moves the rest.
	}
	this->RenderNow();
	this->Changed.Raise(this);
}

void TableView::Draw(void)
{
	if(this->iDragPile < 0 && !this->Rules.IsWon() && this->Rules.Draw())
	{
		this->AfterMove();
	}
}

void TableView::Undo(void)
{
	if(this->iDragPile < 0 && !this->Rules.IsWon() && this->Rules.Undo())
	{
		this->Stop(); //Else the game would finish itself again at once.
		this->RenderNow();
		this->Changed.Raise(this);
	}
}

void TableView::MoveAllUp(void)
{
	if(this->iDragPile >= 0 || this->Rules.IsWon())
	{
		return;
	}
	bool bMoved = false;
	while(this->Rules.MoveAnyToFoundation())
	{
		bMoved = true;
	}
	if(bMoved)
	{
		this->AfterMove();
	}
}

void TableView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseDown(pMouse);
	this->iMouseX = this->ToViewX(pMouse->iX);
	this->iMouseY = this->ToViewY(pMouse->iY);
	int iPile;
	int iIndex;
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || this->IsRunning() || this->Rules.IsWon()
		|| !this->CardAt(this->iMouseX, this->iMouseY, &iPile, &iIndex))
	{
		return;
	}
	if(iPile == PILE_STOCK)
	{
		this->Draw();
	}
	else if(this->Rules.CanTake(iPile, iIndex))
	{
		const Rect rCard = this->CardRect(iPile, iIndex);
		this->iDragPile = iPile;
		this->iDragIndex = iIndex;
		this->iGrabX = this->iMouseX - rCard.iX;
		this->iGrabY = this->iMouseY - rCard.iY;
	}
}

void TableView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseMove(pMouse);
	this->iMouseX = this->ToViewX(pMouse->iX);
	this->iMouseY = this->ToViewY(pMouse->iY);
	if(this->iDragPile >= 0)
	{
		this->RenderNow();
	}
}

void TableView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseUp(pMouse);
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || this->iDragPile < 0)
	{
		return;
	}
	const int iFrom = this->iDragPile;
	const int iTarget = this->DropTarget();
	this->iDragPile = -1;
	if(iTarget >= 0 && this->Rules.Move(iFrom, this->iDragIndex, iTarget))
	{
		this->AfterMove();
	}
	else{
		this->RenderNow(); //Back where they came from.
	}
}

void TableView::OnDoubleClick(void)
{
	int iPile;
	int iIndex;
	if(!this->IsRunning() && !this->Rules.IsWon() && this->CardAt(this->iMouseX, this->iMouseY, &iPile, &iIndex)
		&& iIndex == this->Rules.Count(iPile) - 1 && this->Rules.MoveToFoundation(iPile))
	{
		this->iDragPile = -1;
		this->AfterMove();
	}
	GameView::OnDoubleClick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The end of the game.

void TableView::StartJumping(void)
{
	this->RenderNow(); //The last picture of the table, that the cards are drawn over.
	memset(this->iJumped, 0, sizeof(this->iJumped));
	this->iJumpCard = -1;
	this->iJumpPile = 3;
	this->bJumping = true;
	this->Start();
}

//The next card, from each foundation in turn and from the king down. False when all of them are gone.
bool TableView::NextJumper(void)
{
	this->iJumpPile = (this->iJumpPile + 1) % 4;
	if(this->iJumped[this->iJumpPile] == 13)
	{
		return false;
	}
	this->iJumpCard = this->iJumpPile * 13 + 12 - this->iJumped[this->iJumpPile]++;
	const Rect rFrom = this->CardRect(PILE_FOUNDATION + this->iJumpPile, 0);
	this->fJumpX = (float)rFrom.iX;
	this->fJumpY = (float)rFrom.iY;
	this->fJumpSpeedX = (float)this->Dice.Range(120, 420) * (this->Dice.Chance(65) ? -1.0f : 1.0f);
	this->fJumpSpeedY = (float)this->Dice.Range(-300, 60);
	return true;
}

//Only runs while the game finishes itself, and while the cards jump. Otherwise the table is drawn after each change.
void TableView::OnUpdate(float fSeconds)
{
	if(!this->bJumping)
	{
		this->fUntilNext -= fSeconds;
		if(this->fUntilNext <= 0.0f)
		{
			this->fUntilNext = FINISH_INTERVAL;
			if(this->Rules.MoveAnyToFoundation())
			{
				this->AfterMove();
			}
		}
		return;
	}

	if(this->iJumpCard < 0 || this->fJumpX < (float)-CARD_WIDTH || this->fJumpX > (float)TABLE_WIDTH)
	{
		if(!this->NextJumper())
		{
			this->Stop();
		}
		return;
	}
	this->fJumpSpeedY += JUMP_GRAVITY * fSeconds;
	this->fJumpX += this->fJumpSpeedX * fSeconds;
	this->fJumpY += this->fJumpSpeedY * fSeconds;
	if(this->fJumpY > (float)(TABLE_HEIGHT - CARD_HEIGHT))
	{
		this->fJumpY = (float)(TABLE_HEIGHT - CARD_HEIGHT);
		this->fJumpSpeedY = -this->fJumpSpeedY * JUMP_BOUNCE;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//Without the cards that are being dragged.
void TableView::DrawPile(Painter *pPainter, int iPile)
{
	const int iCount = (iPile == this->iDragPile) ? this->iDragIndex : this->Rules.Count(iPile);
	const Rect rPlace = this->CardRect(iPile, 0);
	if(iCount == 0)
	{
		const int iFrame = (iPile == PILE_STOCK) ? (this->Rules.Count(PILE_WASTE) ? FRAME_AGAIN : FRAME_EMPTY)
			: (iPile >= PILE_FOUNDATION && iPile < PILE_COLUMN) ? FRAME_FOUNDATION + iPile - PILE_FOUNDATION : FRAME_EMPTY;
		this->Pictures.Draw(pPainter, iFrame, rPlace.iX, rPlace.iY);
		return;
	}
	//Of a pile with everything in one place, only the cards on top can be seen.
	int iFirst = 0;
	if(iPile < PILE_COLUMN)
	{
		iFirst = GameMath::Max(iCount - ((iPile == PILE_WASTE) ? 4 : 1), 0);
	}
	for(int iIndex = iFirst; iIndex < iCount; iIndex++)
	{
		const Rect rCard = this->CardRect(iPile, iIndex);
		this->Pictures.Draw(pPainter, this->Rules.IsFaceUp(iPile, iIndex) ? this->Rules.Card(iPile, iIndex) : FRAME_BACK, rCard.iX, rCard.iY);
	}
}

void TableView::OnRender(Painter *pPainter)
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

	pPainter->FillRect(0, 0, TABLE_WIDTH, TABLE_HEIGHT, COLOR_TABLE);
	for(int iPile = 0; iPile < PILE_COUNT; iPile++)
	{
		this->DrawPile(pPainter, iPile);
	}
	if(this->iDragPile < 0)
	{
		return;
	}

	const int iTarget = this->DropTarget();
	if(iTarget >= 0)
	{
		const Rect rTarget = this->CardRect(iTarget, GameMath::Max(this->Rules.Count(iTarget) - 1, 0));
		pPainter->DrawRoundRect(rTarget, 6, COLOR_TARGET);
		pPainter->DrawRoundRect(Rect(rTarget.iX + 1, rTarget.iY + 1, rTarget.iWidth - 2, rTarget.iHeight - 2), 5, COLOR_TARGET);
	}
	const int iStep = this->ColumnStep(this->iDragPile, true);
	for(int iIndex = this->iDragIndex; iIndex < this->Rules.Count(this->iDragPile); iIndex++)
	{
		this->Pictures.Draw(pPainter, this->Rules.Card(this->iDragPile, iIndex), this->iMouseX - this->iGrabX,
			this->iMouseY - this->iGrabY + (iIndex - this->iDragIndex) * iStep);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

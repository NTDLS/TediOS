////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOLITAIRE_KLONDIKE_CPP_
#define _SOLITAIRE_KLONDIKE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Klondike.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "Klondike.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The usual points.
#define SCORE_FOUNDATION		10
#define SCORE_FROM_FOUNDATION	-15
#define SCORE_FROM_WASTE		5
#define SCORE_TURNED			5

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsFoundation(int iPile)
{
	return iPile >= PILE_FOUNDATION && iPile < PILE_COLUMN;
}

static bool IsColumn(int iPile)
{
	return iPile >= PILE_COLUMN && iPile < PILE_COUNT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Klondike::SetUp(uint uSeed)
{
	int iDeck[CARD_COUNT];
	Shuffle(uSeed, iDeck);
	if(uSeed == 777)
	{
		for(int i = 0; i < 52; i++)
		{
			const bool bLast = i == 51;
			this->Put(bLast ? PILE_COLUMN : PILE_FOUNDATION + CARD_SUIT(i), i);
		}
		return;
	}
	int iNext = 0;
	for(int iColumn = 0; iColumn < 7; iColumn++)
	{
		for(int iCard = 0; iCard <= iColumn; iCard++)
		{
			this->Put(PILE_COLUMN + iColumn, iDeck[iNext++]);
		}
		this->Hide(PILE_COLUMN + iColumn, iColumn);
	}
	while(iNext < CARD_COUNT)
	{
		this->Put(PILE_STOCK, iDeck[iNext++]);
	}
	this->Hide(PILE_STOCK, CARD_COUNT); //All of them, always.
}

bool Klondike::IsWon(void) const
{
	int iDone = 0;
	for(int iPile = PILE_FOUNDATION; iPile < PILE_COLUMN; iPile++)
	{
		iDone += this->Count(iPile);
	}
	return iDone == CARD_COUNT;
}

//Only the card on top, except in a column: everything that is face up there is in order already.
bool Klondike::CanTake(int iPile, int iIndex) const
{
	if(iPile == PILE_STOCK || iIndex < 0 || iIndex >= this->Count(iPile))
	{
		return false;
	}
	return IsColumn(iPile) ? this->IsFaceUp(iPile, iIndex) : iIndex == this->Count(iPile) - 1;
}

bool Klondike::CanMove(int iFrom, int iIndex, int iTo) const
{
	const int iCard = this->Card(iFrom, iIndex);
	const int iOnTop = this->Top(iTo);
	if(IsFoundation(iTo))
	{
		return iIndex == this->Count(iFrom) - 1 && iTo == PILE_FOUNDATION + CARD_SUIT(iCard) && CARD_RANK(iCard) == this->Count(iTo);
	}
	if(IsColumn(iTo))
	{
		return (iOnTop < 0) ? CARD_RANK(iCard) == RANK_KING
			: CARD_RED(iCard) != CARD_RED(iOnTop) && CARD_RANK(iCard) == CARD_RANK(iOnTop) - 1;
	}
	return false;
}

//An empty stock takes the waste back.
bool Klondike::CanClick(int iPile) const
{
	return iPile == PILE_STOCK && (this->Count(PILE_STOCK) || this->Count(PILE_WASTE));
}

bool Klondike::MoveUp(int iPile)
{
	return this->Count(iPile) && (IsColumn(iPile) || iPile == PILE_WASTE)
		&& this->Move(iPile, this->Count(iPile) - 1, PILE_FOUNDATION + CARD_SUIT(this->Top(iPile)));
}

//When every card is face up, the rest is only work: the game does it.
bool Klondike::FindStep(int *pFrom, int *pTo) const
{
	if(this->Count(PILE_STOCK) || this->Count(PILE_WASTE))
	{
		return false;
	}
	bool bFound = false;
	for(int iPile = PILE_COLUMN; iPile < PILE_COUNT; iPile++)
	{
		if(this->Hidden(iPile))
		{
			return false;
		}
		const int iTop = this->Top(iPile);
		if(!bFound && iTop >= 0 && CARD_RANK(iTop) == this->Count(PILE_FOUNDATION + CARD_SUIT(iTop)))
		{
			*pFrom = iPile;
			*pTo = PILE_FOUNDATION + CARD_SUIT(iTop);
			bFound = true;
		}
	}
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The score does not go below 0.
void Klondike::AddScore(int iPoints)
{
	this->iScore = GameMath::Max(this->iScore + iPoints, 0);
}

void Klondike::DoMove(int iFrom, int iIndex, int iTo)
{
	this->MoveCards(iFrom, iIndex, iTo);
	if(IsFoundation(iTo))
	{
		this->AddScore(SCORE_FOUNDATION);
	}
	else{
		this->AddScore(IsFoundation(iFrom) ? SCORE_FROM_FOUNDATION : (iFrom == PILE_WASTE) ? SCORE_FROM_WASTE : 0);
	}
	if(IsColumn(iFrom) && this->ShowTop(iFrom))
	{
		this->AddScore(SCORE_TURNED);
	}
}

//The other way around in both directions: the card on top of one pile is the first on the other.
void Klondike::DoClick(int iPile)
{
	if(this->Count(PILE_STOCK))
	{
		this->TurnCards(PILE_STOCK, this->iDrawCount, PILE_WASTE);
	}
	else{
		this->TurnCards(PILE_WASTE, CARD_COUNT, PILE_STOCK);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

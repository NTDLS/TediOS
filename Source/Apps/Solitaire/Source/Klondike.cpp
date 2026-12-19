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

Klondike::Klondike(void)
{
	this->pUndo = new TABLE[KLONDIKE_MAX_UNDO];
	this->Deal(1, 1);
}

Klondike::~Klondike(void)
{
	delete [] this->pUndo;
}

void Klondike::Deal(uint uSeed, int iDrawCount)
{
	memset(&this->Now, 0, sizeof(this->Now));
	this->iUndos = 0;
	this->iDrawCount = iDrawCount;

	int iDeck[CARD_COUNT];
	for(int iCard = 0; iCard < CARD_COUNT; iCard++)
	{
		iDeck[iCard] = iCard;
	}
	Random Dice(uSeed);
	Dice.Shuffle(iDeck, CARD_COUNT);

	int iNext = 0;
	for(int iColumn = 0; iColumn < 7; iColumn++)
	{
		const int iPile = PILE_COLUMN + iColumn;
		for(int iCard = 0; iCard <= iColumn; iCard++)
		{
			this->Now.uCards[iPile][iCard] = (byte)iDeck[iNext++];
		}
		this->Now.uCount[iPile] = (byte)(iColumn + 1);
		this->Now.uHidden[iPile] = (byte)iColumn;
	}
	while(iNext < CARD_COUNT)
	{
		this->Now.uCards[PILE_STOCK][this->Now.uCount[PILE_STOCK]++] = (byte)iDeck[iNext++];
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Klondike::IsFaceUp(int iPile, int iIndex) const
{
	return iPile != PILE_STOCK && iIndex >= this->Now.uHidden[iPile];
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

bool Klondike::CanFinish(void) const
{
	for(int iPile = PILE_COLUMN; iPile < PILE_COUNT; iPile++)
	{
		if(this->Now.uHidden[iPile])
		{
			return false;
		}
	}
	return !this->Count(PILE_STOCK) && !this->Count(PILE_WASTE) && !this->IsWon();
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
	if(iFrom == iTo || !this->CanTake(iFrom, iIndex))
	{
		return false;
	}
	const int iCard = this->Card(iFrom, iIndex);
	const int iOnTop = this->Count(iTo) ? this->Card(iTo, this->Count(iTo) - 1) : -1;
	if(IsFoundation(iTo))
	{
		return iIndex == this->Count(iFrom) - 1 && iTo == PILE_FOUNDATION + CARD_SUIT(iCard) && CARD_RANK(iCard) == this->Count(iTo);
	}
	if(IsColumn(iTo))
	{
		return (iOnTop < 0) ? CARD_RANK(iCard) == 12 : CARD_RED(iCard) != CARD_RED(iOnTop) && CARD_RANK(iCard) == CARD_RANK(iOnTop) - 1;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Keeps the table as it is, for Undo(). The oldest one is forgotten when there are too many.
void Klondike::Remember(void)
{
	if(this->iUndos == KLONDIKE_MAX_UNDO)
	{
		memmove(&this->pUndo[0], &this->pUndo[1], (KLONDIKE_MAX_UNDO - 1) * sizeof(TABLE));
		this->iUndos--;
	}
	this->pUndo[this->iUndos++] = this->Now;
}

bool Klondike::Undo(void)
{
	if(!this->iUndos)
	{
		return false;
	}
	this->Now = this->pUndo[--this->iUndos];
	return true;
}

void Klondike::AddScore(int iPoints)
{
	this->Now.iScore = GameMath::Max(this->Now.iScore + iPoints, 0);
}

bool Klondike::Move(int iFrom, int iIndex, int iTo)
{
	if(!this->CanMove(iFrom, iIndex, iTo))
	{
		return false;
	}
	this->Remember();
	const int iCards = this->Count(iFrom) - iIndex;
	memcpy(&this->Now.uCards[iTo][this->Count(iTo)], &this->Now.uCards[iFrom][iIndex], iCards);
	this->Now.uCount[iTo] = (byte)(this->Now.uCount[iTo] + iCards);
	this->Now.uCount[iFrom] = (byte)iIndex;
	this->Now.iMoves++;

	if(IsFoundation(iTo))
	{
		this->AddScore(IsFoundation(iFrom) ? 0 : SCORE_FOUNDATION);
	}
	else{
		this->AddScore(IsFoundation(iFrom) ? SCORE_FROM_FOUNDATION : (iFrom == PILE_WASTE) ? SCORE_FROM_WASTE : 0);
	}
	if(IsColumn(iFrom) && iIndex > 0 && this->Now.uHidden[iFrom] == iIndex)
	{
		this->Now.uHidden[iFrom]--; //The last card face down turns over.
		this->AddScore(SCORE_TURNED);
	}
	return true;
}

bool Klondike::MoveToFoundation(int iFrom)
{
	const int iTop = this->Count(iFrom) - 1;
	return iFrom != PILE_STOCK && iTop >= 0 && !IsFoundation(iFrom)
		&& this->Move(iFrom, iTop, PILE_FOUNDATION + CARD_SUIT(this->Card(iFrom, iTop)));
}

bool Klondike::MoveAnyToFoundation(void)
{
	for(int iPile = PILE_COLUMN; iPile < PILE_COUNT; iPile++)
	{
		if(this->MoveToFoundation(iPile))
		{
			return true;
		}
	}
	return this->MoveToFoundation(PILE_WASTE);
}

bool Klondike::Draw(void)
{
	if(!this->Count(PILE_STOCK) && !this->Count(PILE_WASTE))
	{
		return false;
	}
	this->Remember();
	this->Now.iMoves++;
	//The other way around in both directions: the card on top of one pile is the first on the other.
	const bool bBack = !this->Count(PILE_STOCK);
	const int iFrom = bBack ? PILE_WASTE : PILE_STOCK;
	const int iTo = bBack ? PILE_STOCK : PILE_WASTE;
	for(int iCard = 0; this->Count(iFrom) && (bBack || iCard < this->iDrawCount); iCard++)
	{
		this->Now.uCards[iTo][this->Now.uCount[iTo]++] = this->Now.uCards[iFrom][--this->Now.uCount[iFrom]];
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

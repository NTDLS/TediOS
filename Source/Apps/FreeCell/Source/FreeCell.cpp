////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FREECELL_FREECELL_CPP_
#define _FREECELL_FREECELL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FreeCell.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "FreeCell.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsFoundation(int iPile)
{
	return iPile < PILE_CELL;
}

static bool IsCell(int iPile)
{
	return iPile >= PILE_CELL && iPile < PILE_COLUMN;
}

//Does this card go on the other one in a column?
static bool Fits(int iCard, int iOn)
{
	return CARD_RED(iCard) != CARD_RED(iOn) && CARD_RANK(iCard) == CARD_RANK(iOn) - 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The random numbers and the order of the cards of the game in Windows, so that its numbers have the same cards.
void FreeCell::SetUp(uint uSeed)
{
	int iDeck[CARD_COUNT];
	for(int iCard = 0; iCard < CARD_COUNT; iCard++)
	{
		iDeck[iCard] = (3 - iCard % 4) * 13 + iCard / 4; //Clubs, diamonds, hearts and spades of each rank.
	}
	for(int iCard = 0; iCard < CARD_COUNT; iCard++)
	{
		uSeed = uSeed * 214013 + 2531011;
		const int iLeft = CARD_COUNT - iCard;
		const int iPick = (int)((uSeed >> 16) & 0x7FFF) % iLeft;
		this->Put(PILE_COLUMN + iCard % 8, iDeck[iPick]);
		iDeck[iPick] = iDeck[iLeft - 1];
	}
}

int FreeCell::Done(void) const
{
	int iDone = 0;
	for(int iSuit = 0; iSuit < 4; iSuit++)
	{
		iDone += this->Count(PILE_FOUNDATION + iSuit);
	}
	return iDone;
}

int FreeCell::EmptyPiles(int iFirst, int iPiles, int iExcept) const
{
	int iEmpty = 0;
	for(int iPile = iFirst; iPile < iFirst + iPiles; iPile++)
	{
		iEmpty += (iPile != iExcept && !this->Count(iPile)) ? 1 : 0;
	}
	return iEmpty;
}

//The cards go one by one, with the empty cells and columns in between. Every empty column doubles how many that can be.
int FreeCell::MostCards(int iTo) const
{
	return (this->EmptyPiles(PILE_CELL, 4, -1) + 1) << this->EmptyPiles(PILE_COLUMN, 8, iTo);
}

//In a column, cards that are in order can go together.
bool FreeCell::CanTake(int iPile, int iIndex) const
{
	if(IsFoundation(iPile) || iIndex < 0 || iIndex >= this->Count(iPile))
	{
		return false;
	}
	for(int iCard = iIndex + 1; iCard < this->Count(iPile); iCard++)
	{
		if(!Fits(this->Card(iPile, iCard), this->Card(iPile, iCard - 1)))
		{
			return false;
		}
	}
	return true;
}

bool FreeCell::CanMove(int iFrom, int iIndex, int iTo) const
{
	const int iCard = this->Card(iFrom, iIndex);
	const int iCards = this->Count(iFrom) - iIndex;
	if(IsFoundation(iTo))
	{
		return iCards == 1 && iTo == PILE_FOUNDATION + CARD_SUIT(iCard) && CARD_RANK(iCard) == this->Count(iTo);
	}
	if(IsCell(iTo))
	{
		return iCards == 1 && !this->Count(iTo);
	}
	return (!this->Count(iTo) || Fits(iCard, this->Top(iTo))) && iCards <= this->MostCards(iTo);
}

//To its foundation, else to a free cell.
bool FreeCell::MoveUp(int iPile)
{
	if(IsFoundation(iPile) || !this->Count(iPile))
	{
		return false;
	}
	const int iTop = this->Count(iPile) - 1;
	if(this->Move(iPile, iTop, PILE_FOUNDATION + CARD_SUIT(this->Top(iPile))))
	{
		return true;
	}
	for(int iCell = PILE_CELL; iCell < PILE_COLUMN && !IsCell(iPile); iCell++)
	{
		if(this->Move(iPile, iTop, iCell))
		{
			return true;
		}
	}
	return false;
}

//A card that nothing needs any more: every lower card of the other color is on its foundation.
bool FreeCell::FindStep(int *pFrom, int *pTo) const
{
	for(int iPile = PILE_CELL; iPile < PILE_COUNT; iPile++)
	{
		const int iTop = this->Top(iPile);
		if(iTop < 0 || CARD_RANK(iTop) != this->Count(PILE_FOUNDATION + CARD_SUIT(iTop)))
		{
			continue;
		}
		bool bNeeded = false;
		for(int iSuit = 0; iSuit < 4; iSuit++)
		{
			bNeeded = bNeeded || (CARD_RED(iSuit * 13) != CARD_RED(iTop) && this->Count(PILE_FOUNDATION + iSuit) < CARD_RANK(iTop));
		}
		if(!bNeeded)
		{
			*pFrom = iPile;
			*pTo = PILE_FOUNDATION + CARD_SUIT(iTop);
			return true;
		}
	}
	return false;
}

void FreeCell::DoMove(int iFrom, int iIndex, int iTo)
{
	this->MoveCards(iFrom, iIndex, iTo);
	this->iScore = this->Done();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

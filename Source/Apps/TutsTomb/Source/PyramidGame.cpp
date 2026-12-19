////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TUTSTOMB_PYRAMIDGAME_CPP_
#define _TUTSTOMB_PYRAMIDGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PyramidGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "PyramidGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCORE_MATCH			13
#define SCORE_STOCK			-1	//For each card.
#define SCORE_AGAIN			-5	//To turn the waste over.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsPyramid(int iPile)
{
	return iPile >= PILE_PYRAMID && iPile < PILE_PYRAMID + PYRAMID_CARDS;
}

//The ranks start at 0 here, so 13 is 11.
static bool IsMatch(int iA, int iB)
{
	return CARD_RANK(iA) + CARD_RANK(iB) == 11;
}

void PyramidGame::Place(int iPile, int *pRow, int *pColumn)
{
	int iRow = 0;
	while((iRow + 1) * (iRow + 2) / 2 <= iPile)
	{
		iRow++;
	}
	*pRow = iRow;
	*pColumn = iPile - iRow * (iRow + 1) / 2;
}

void PyramidGame::SetUp(uint uSeed)
{
	int iDeck[CARD_COUNT];
	Shuffle(uSeed, iDeck);
	for(int iCard = 0; iCard < CARD_COUNT; iCard++)
	{
		this->Put((iCard < PYRAMID_CARDS) ? PILE_PYRAMID + iCard : PILE_STOCK, iDeck[iCard]);
	}
	this->Hide(PILE_STOCK, CARD_COUNT);
}

int PyramidGame::Left(void) const
{
	int iLeft = 0;
	for(int iPile = PILE_PYRAMID; iPile < PILE_PYRAMID + PYRAMID_CARDS; iPile++)
	{
		iLeft += this->Count(iPile);
	}
	return iLeft;
}

//The piles of the cards that lie on this one, 0 to 2 of them.
int PyramidGame::Covers(int iPile, int iCards[2]) const
{
	if(!IsPyramid(iPile))
	{
		return 0;
	}
	int iRow;
	int iColumn;
	Place(iPile, &iRow, &iColumn);
	int iFound = 0;
	for(int iSide = 0; iSide < 2 && iRow < 6; iSide++)
	{
		const int iOther = iPile + iRow + 1 + iSide;
		if(this->Count(iOther))
		{
			iCards[iFound++] = iOther;
		}
	}
	return iFound;
}

//Also a card that only one other card covers, when they go together.
bool PyramidGame::CanTake(int iPile, int iIndex) const
{
	if((!IsPyramid(iPile) && iPile != PILE_WASTE) || iIndex < 0 || iIndex != this->Count(iPile) - 1)
	{
		return false;
	}
	int iCovers[2];
	int iMore[2];
	const int iCount = this->Covers(iPile, iCovers);
	return !iCount || (iCount == 1 && !this->Covers(iCovers[0], iMore) && IsMatch(this->Top(iPile), this->Top(iCovers[0])));
}

bool PyramidGame::CanMove(int iFrom, int iIndex, int iTo) const
{
	if((!IsPyramid(iTo) && iTo != PILE_WASTE) || !this->Count(iTo) || !IsMatch(this->Top(iFrom), this->Top(iTo)))
	{
		return false;
	}
	int iOnFrom[2];
	int iOnTo[2];
	const int iFromCovers = this->Covers(iFrom, iOnFrom);
	const int iToCovers = this->Covers(iTo, iOnTo);
	return (!iFromCovers || (iFromCovers == 1 && iOnFrom[0] == iTo)) && (!iToCovers || (iToCovers == 1 && iOnTo[0] == iFrom));
}

//A king, or the stock. The waste only goes back when three cards are drawn at a time.
bool PyramidGame::CanClick(int iPile) const
{
	if(iPile == PILE_STOCK)
	{
		return this->Count(PILE_STOCK) || (this->iDrawCount > 1 && this->Count(PILE_WASTE));
	}
	int iCovers[2];
	return (IsPyramid(iPile) || iPile == PILE_WASTE) && this->Count(iPile) && CARD_RANK(this->Top(iPile)) == RANK_KING && !this->Covers(iPile, iCovers);
}

void PyramidGame::DoMove(int iFrom, int iIndex, int iTo)
{
	this->TurnCards(iFrom, 1, PILE_DONE);
	this->TurnCards(iTo, 1, PILE_DONE);
	this->iScore += SCORE_MATCH;
}

void PyramidGame::DoClick(int iPile)
{
	if(iPile != PILE_STOCK)
	{
		this->TurnCards(iPile, 1, PILE_DONE);
		this->iScore += SCORE_MATCH;
	}
	else if(this->Count(PILE_STOCK))
	{
		const int iCards = GameMath::Min(this->iDrawCount, this->Count(PILE_STOCK));
		this->TurnCards(PILE_STOCK, iCards, PILE_WASTE);
		this->iScore += iCards * SCORE_STOCK;
	}
	else{
		this->TurnCards(PILE_WASTE, CARD_COUNT, PILE_STOCK);
		this->iScore += SCORE_AGAIN;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

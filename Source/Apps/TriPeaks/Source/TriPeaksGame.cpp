////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TRIPEAKS_TRIPEAKSGAME_CPP_
#define _TRIPEAKS_TRIPEAKSGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TriPeaksGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "TriPeaksGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FIRST_HIDDEN_END	18	//The cards before this one start face down: all but the last row.

#define SCORE_STOCK			-5
#define SCORE_PEAK			15	//For the first two.
#define SCORE_LAST_PEAK		30

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TriPeaksGame::Place(int iPile, int *pRow, int *pHalves)
{
	if(iPile < 3)
	{
		*pRow = 0;
		*pHalves = iPile * 6 + 3;
	}
	else if(iPile < 9)
	{
		*pRow = 1;
		*pHalves = (iPile - 3) / 2 * 6 + (iPile - 3) % 2 * 2 + 2;
	}
	else if(iPile < 18)
	{
		*pRow = 2;
		*pHalves = (iPile - 9) * 2 + 1;
	}
	else{
		*pRow = 3;
		*pHalves = (iPile - 18) * 2;
	}
}

void TriPeaksGame::SetUp(uint uSeed)
{
	int iDeck[CARD_COUNT];
	Shuffle(uSeed, iDeck);
	for(int iCard = 0; iCard < PEAK_CARDS; iCard++)
	{
		this->Put(PILE_PEAK + iCard, iDeck[iCard]);
		this->Hide(PILE_PEAK + iCard, (iCard < FIRST_HIDDEN_END) ? 1 : 0);
	}
	for(int iCard = PEAK_CARDS; iCard < CARD_COUNT - 1; iCard++)
	{
		this->Put(PILE_STOCK, iDeck[iCard]);
	}
	this->Hide(PILE_STOCK, CARD_COUNT);
	this->Put(PILE_WASTE, iDeck[CARD_COUNT - 1]);
}

int TriPeaksGame::Left(void) const
{
	int iLeft = 0;
	for(int iPile = PILE_PEAK; iPile < PILE_PEAK + PEAK_CARDS; iPile++)
	{
		iLeft += this->Count(iPile);
	}
	return iLeft;
}

//Two cards of the next row cover it, half a card to the left and to the right.
bool TriPeaksGame::IsFree(int iPile) const
{
	int iRow;
	int iHalves;
	Place(iPile, &iRow, &iHalves);
	for(int iOther = iPile + 1; iOther < PILE_PEAK + PEAK_CARDS; iOther++)
	{
		int iOtherRow;
		int iOtherHalves;
		Place(iOther, &iOtherRow, &iOtherHalves);
		if(this->Count(iOther) && iOtherRow == iRow + 1 && GameMath::Abs(iOtherHalves - iHalves) == 1)
		{
			return false;
		}
	}
	return true;
}

bool TriPeaksGame::CanClick(int iPile) const
{
	if(iPile == PILE_STOCK)
	{
		return this->Count(PILE_STOCK) > 0;
	}
	if(iPile >= PILE_PEAK + PEAK_CARDS || !this->Count(iPile) || !this->IsFree(iPile))
	{
		return false;
	}
	const int iApart = GameMath::Abs(CARD_RANK(this->Top(iPile)) - CARD_RANK(this->Top(PILE_WASTE)));
	return iApart == 1 || iApart == RANK_KING;
}

//The longer the streak, the more a card is worth: 1, 2, 3 and so on.
void TriPeaksGame::DoClick(int iPile)
{
	this->TurnCards(iPile, 1, PILE_WASTE);
	if(iPile == PILE_STOCK)
	{
		this->iExtra[0] = 0;
		this->iScore += SCORE_STOCK;
		return;
	}
	this->iExtra[0]++;
	this->iScore += this->iExtra[0];
	if(iPile < PILE_PEAK + 3)
	{
		this->iScore += this->Left() ? SCORE_PEAK : SCORE_LAST_PEAK;
	}
	for(int iCard = PILE_PEAK; iCard < FIRST_HIDDEN_END; iCard++)
	{
		if(this->Count(iCard) && this->IsFree(iCard))
		{
			this->ShowTop(iCard);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

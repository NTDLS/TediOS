////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SPIDER_SPIDERGAME_CPP_
#define _SPIDER_SPIDERGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SpiderGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "SpiderGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLUMN_COUNT		10
#define DECK_CARDS			(2 * CARD_COUNT)
#define STOCK_CARDS			50
#define SUIT_CARDS			13

#define SCORE_START			500		//One less for every move.
#define SCORE_SUIT			100

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsColumn(int iPile)
{
	return iPile < PILE_FOUNDATION;
}

//The first four columns get six cards and the others five, with only the last one face up.
void SpiderGame::SetUp(uint uSeed)
{
	int iDeck[DECK_CARDS];
	Shuffle(uSeed, iDeck, DECK_CARDS);
	for(int iCard = 0; iCard < DECK_CARDS; iCard++)
	{
		//Fewer suits: the same deal, with spades for clubs, and hearts for diamonds or spades for both.
		static const int gTwo[4] = { 0, 1, 1, 0 };
		const int iSuit = CARD_SUIT(iDeck[iCard]);
		iDeck[iCard] = CARD_RANK(iDeck[iCard]) + 13 * ((this->iSuits == 4) ? iSuit : (this->iSuits == 2) ? gTwo[iSuit] : 0);
	}
	for(int iCard = 0; iCard < DECK_CARDS; iCard++)
	{
		this->Put((iCard < STOCK_CARDS) ? PILE_STOCK : PILE_COLUMN + (iCard - STOCK_CARDS) % COLUMN_COUNT, iDeck[iCard]);
	}
	for(int iColumn = 0; iColumn < COLUMN_COUNT; iColumn++)
	{
		this->Hide(PILE_COLUMN + iColumn, this->Count(PILE_COLUMN + iColumn) - 1);
	}
	this->Hide(PILE_STOCK, STOCK_CARDS);
}

int SpiderGame::Score(void) const
{
	return SCORE_START - this->Moves() + SCORE_SUIT * this->Complete();
}

bool SpiderGame::CanTake(int iPile, int iIndex) const
{
	if(!IsColumn(iPile) || iIndex < 0 || iIndex >= this->Count(iPile) || !this->IsFaceUp(iPile, iIndex))
	{
		return false;
	}
	for(int iCard = iIndex + 1; iCard < this->Count(iPile); iCard++)
	{
		//The numbers of the cards of a suit follow each other, but the ace of one is not next to the king of another.
		if(this->Card(iPile, iCard) != this->Card(iPile, iCard - 1) - 1 || CARD_SUIT(this->Card(iPile, iCard)) != CARD_SUIT(this->Card(iPile, iIndex)))
		{
			return false;
		}
	}
	return true;
}

bool SpiderGame::CanMove(int iFrom, int iIndex, int iTo) const
{
	return IsColumn(iTo) && (!this->Count(iTo) || CARD_RANK(this->Card(iFrom, iIndex)) == CARD_RANK(this->Top(iTo)) - 1);
}

//Every column needs a card first.
bool SpiderGame::CanClick(int iPile) const
{
	if(iPile != PILE_STOCK || !this->Count(PILE_STOCK))
	{
		return false;
	}
	for(int iColumn = 0; iColumn < COLUMN_COUNT; iColumn++)
	{
		if(!this->Count(PILE_COLUMN + iColumn))
		{
			return false;
		}
	}
	return true;
}

//If there is a complete one at the end of the column.
void SpiderGame::RemoveSuit(int iPile)
{
	const int iKing = this->Count(iPile) - SUIT_CARDS;
	if(iKing >= 0 && CARD_RANK(this->Top(iPile)) == 0 && CARD_RANK(this->Card(iPile, iKing)) == RANK_KING && this->CanTake(iPile, iKing))
	{
		this->MoveCards(iPile, iKing, PILE_FOUNDATION + this->iExtra[0]);
		this->iExtra[0]++;
		this->ShowTop(iPile);
	}
}

void SpiderGame::DoMove(int iFrom, int iIndex, int iTo)
{
	this->MoveCards(iFrom, iIndex, iTo);
	this->ShowTop(iFrom);
	this->RemoveSuit(iTo);
}

void SpiderGame::DoClick(int iPile)
{
	for(int iColumn = 0; iColumn < COLUMN_COUNT; iColumn++)
	{
		this->TurnCards(PILE_STOCK, 1, PILE_COLUMN + iColumn);
		this->RemoveSuit(PILE_COLUMN + iColumn);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

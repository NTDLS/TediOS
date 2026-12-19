////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CRUEL_CRUEL_CPP_
#define _CRUEL_CRUEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Cruel.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "Cruel.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STACK_COUNT		12
#define STACK_CARDS		4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsStack(int iPile)
{
	return iPile >= PILE_STACK && iPile < PILE_STACK + STACK_COUNT;
}

void Cruel::SetUp(uint uSeed)
{
	int iDeck[CARD_COUNT];
	Shuffle(uSeed, iDeck);
	int iOthers = 0;
	for(int iCard = 0; iCard < CARD_COUNT; iCard++)
	{
		if(CARD_RANK(iDeck[iCard]) == 0)
		{
			this->Put(PILE_FOUNDATION + CARD_SUIT(iDeck[iCard]), iDeck[iCard]);
		}
		else{
			iDeck[iOthers++] = iDeck[iCard];
		}
	}
	this->DealStacks(iDeck, iOthers);
	this->iScore = 4;
}

void Cruel::DealStacks(const int *pCards, int iCards)
{
	for(int iCard = 0; iCard < iCards; iCard++)
	{
		this->Put(PILE_STACK + iCard / STACK_CARDS, pCards[iCard]);
	}
	this->iExtra[0] = 0;
	this->iExtra[1]++;
}

bool Cruel::CanTake(int iPile, int iIndex) const
{
	return IsStack(iPile) && iIndex >= 0 && iIndex == this->Count(iPile) - 1;
}

//Nothing goes on an empty stack.
bool Cruel::CanMove(int iFrom, int iIndex, int iTo) const
{
	const int iCard = this->Card(iFrom, iIndex);
	const int iOnTop = this->Top(iTo);
	if(iOnTop < 0 || CARD_SUIT(iCard) != CARD_SUIT(iOnTop))
	{
		return false;
	}
	return CARD_RANK(iCard) == CARD_RANK(iOnTop) + (IsStack(iTo) ? -1 : 1);
}

//Without a move since the last deal, the same cards would come again.
bool Cruel::CanClick(int iPile) const
{
	return iPile == PILE_DEAL && this->iExtra[0];
}

bool Cruel::MoveUp(int iPile)
{
	return IsStack(iPile) && this->Count(iPile) && this->Move(iPile, this->Count(iPile) - 1, PILE_FOUNDATION + CARD_SUIT(this->Top(iPile)));
}

void Cruel::DoMove(int iFrom, int iIndex, int iTo)
{
	this->MoveCards(iFrom, iIndex, iTo);
	this->iExtra[0] = 1;
	this->iScore += IsStack(iTo) ? 0 : 1;
}

void Cruel::DoClick(int iPile)
{
	int iCards[CARD_COUNT];
	int iCount = 0;
	for(int iStack = PILE_STACK; iStack < PILE_STACK + STACK_COUNT; iStack++)
	{
		for(int iIndex = 0; iIndex < this->Count(iStack); iIndex++)
		{
			iCards[iCount++] = this->Card(iStack, iIndex);
		}
		this->Clear(iStack);
	}
	this->DealStacks(iCards, iCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

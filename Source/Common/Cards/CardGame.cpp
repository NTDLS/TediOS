////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CARDS_CARDGAME_CPP_
#define _CARDS_CARDGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of CardGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CardGame::CardGame(int iPiles)
{
	this->iPiles = iPiles;
	this->iScore = this->iMoves = this->iUndos = 0;
	memset(this->iExtra, 0, sizeof(this->iExtra));
	memset(this->uCards, 0, sizeof(this->uCards));
	memset(this->uCount, 0, sizeof(this->uCount));
	memset(this->uHidden, 0, sizeof(this->uHidden));
	this->pUndo = new SAVEDTABLE[CARDGAME_MAX_UNDO];
}

CardGame::~CardGame(void)
{
	delete [] this->pUndo;
}

void CardGame::Deal(uint uSeed)
{
	this->iScore = this->iMoves = this->iUndos = 0;
	memset(this->iExtra, 0, sizeof(this->iExtra));
	memset(this->uCount, 0, sizeof(this->uCount));
	memset(this->uHidden, 0, sizeof(this->uHidden));
	this->SetUp(uSeed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For the games.

void CardGame::Shuffle(uint uSeed, int *pDeck, int iCards)
{
	for(int iCard = 0; iCard < iCards; iCard++)
	{
		pDeck[iCard] = iCard % CARD_COUNT;
	}
	Random Dice(uSeed);
	Dice.Shuffle(pDeck, iCards);
}

void CardGame::Put(int iPile, int iCard)
{
	this->uCards[iPile][this->uCount[iPile]++] = (byte)iCard;
}

void CardGame::MoveCards(int iFrom, int iIndex, int iTo)
{
	const int iCards = this->Count(iFrom) - iIndex;
	memcpy(&this->uCards[iTo][this->Count(iTo)], &this->uCards[iFrom][iIndex], iCards);
	this->uCount[iTo] = (byte)(this->uCount[iTo] + iCards);
	this->uCount[iFrom] = (byte)iIndex;
}

//Fewer if there are not that many.
void CardGame::TurnCards(int iFrom, int iCards, int iTo)
{
	for(int iCard = 0; iCard < iCards && this->Count(iFrom); iCard++)
	{
		this->MoveCards(iFrom, this->Count(iFrom) - 1, iTo);
	}
}

bool CardGame::ShowTop(int iPile)
{
	if(!this->uHidden[iPile] || this->uHidden[iPile] < this->uCount[iPile])
	{
		return false;
	}
	this->uHidden[iPile]--;
	return true;
}

bool CardGame::AnyMove(void) const
{
	for(int iFrom = 0; iFrom < this->iPiles; iFrom++)
	{
		if(this->CanClick(iFrom))
		{
			return true;
		}
		for(int iIndex = 0; iIndex < this->Count(iFrom); iIndex++)
		{
			for(int iTo = 0; iTo < this->iPiles && this->CanTake(iFrom, iIndex); iTo++)
			{
				if(this->CanMove(iFrom, iIndex, iTo))
				{
					return true;
				}
			}
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Moves and undo.

bool CardGame::Move(int iFrom, int iIndex, int iTo)
{
	if(iFrom == iTo || !this->CanTake(iFrom, iIndex) || !this->CanMove(iFrom, iIndex, iTo))
	{
		return false;
	}
	this->Remember();
	this->iMoves++;
	this->DoMove(iFrom, iIndex, iTo);
	return true;
}

bool CardGame::Click(int iPile)
{
	if(!this->CanClick(iPile))
	{
		return false;
	}
	this->Remember();
	this->iMoves++;
	this->DoClick(iPile);
	return true;
}

bool CardGame::Step(void)
{
	int iFrom;
	int iTo;
	if(!this->FindStep(&iFrom, &iTo))
	{
		return false;
	}
	this->DoMove(iFrom, this->Count(iFrom) - 1, iTo);
	return true;
}

//Keeps the table as it is, for Undo(). The oldest one is forgotten when there are too many.
void CardGame::Remember(void)
{
	if(this->iUndos == CARDGAME_MAX_UNDO)
	{
		memmove(&this->pUndo[0], &this->pUndo[1], (CARDGAME_MAX_UNDO - 1) * sizeof(SAVEDTABLE));
		this->iUndos--;
	}
	SAVEDTABLE *pTable = &this->pUndo[this->iUndos++];
	int iNext = 0;
	for(int iPile = 0; iPile < this->iPiles; iPile++)
	{
		memcpy(&pTable->uCards[iNext], this->uCards[iPile], this->uCount[iPile]);
		iNext += this->uCount[iPile];
	}
	memcpy(pTable->uCount, this->uCount, sizeof(this->uCount));
	memcpy(pTable->uHidden, this->uHidden, sizeof(this->uHidden));
	memcpy(pTable->iExtra, this->iExtra, sizeof(this->iExtra));
	pTable->iScore = this->iScore;
	pTable->iMoves = this->iMoves;
}

bool CardGame::Undo(void)
{
	if(!this->iUndos)
	{
		return false;
	}
	const SAVEDTABLE *pTable = &this->pUndo[--this->iUndos];
	int iNext = 0;
	for(int iPile = 0; iPile < this->iPiles; iPile++)
	{
		memcpy(this->uCards[iPile], &pTable->uCards[iNext], pTable->uCount[iPile]);
		iNext += pTable->uCount[iPile];
	}
	memcpy(this->uCount, pTable->uCount, sizeof(this->uCount));
	memcpy(this->uHidden, pTable->uHidden, sizeof(this->uHidden));
	memcpy(this->iExtra, pTable->iExtra, sizeof(this->iExtra));
	this->iScore = pTable->iScore;
	this->iMoves = pTable->iMoves;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

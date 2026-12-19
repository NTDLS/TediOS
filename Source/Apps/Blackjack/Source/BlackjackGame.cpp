////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLACKJACK_BLACKJACKGAME_CPP_
#define _BLACKJACK_BLACKJACKGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of BlackjackGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "BlackjackGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEALER_STAYS	17

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Add(BLACKJACKHAND *pHand, int iCard)
{
	pHand->iCards[pHand->iCount++] = iCard;
}

static bool IsBlackjack(const BLACKJACKHAND *pHand)
{
	return pHand->iCount == 2 && BlackjackGame::Total(pHand) == 21;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BlackjackGame::BlackjackGame(void)
{
	memset(&this->DealerHand, 0, sizeof(this->DealerHand));
	memset(this->Hands, 0, sizeof(this->Hands));
	this->iHands = this->iCurrent = this->iWon = 0;
	this->bHoleShown = false;
	this->bShuffled = false;
	this->iBet = BLACKJACK_BET_STEP;
	this->uPhase = PHASE_BET;
	this->SetDecks(6);
}

void BlackjackGame::SetDecks(int iDecks)
{
	this->iDecks = GameMath::Clamp(iDecks, 1, BLACKJACK_MAX_DECKS);
	this->Shuffle();
}

void BlackjackGame::ChangeBet(int iChange)
{
	if(this->uPhase == PHASE_BET)
	{
		this->iBet = GameMath::Clamp(this->iBet + iChange, BLACKJACK_BET_STEP, BLACKJACK_MAX_BET);
	}
}

void BlackjackGame::Shuffle(void)
{
	for(int iCard = 0; iCard < this->iDecks * CARD_COUNT; iCard++)
	{
		this->iShoe[iCard] = iCard % CARD_COUNT;
	}
	this->Dice.Shuffle(this->iShoe, this->iDecks * CARD_COUNT);
	this->iNext = 0;
	this->iCount = 0;
}

//Counts a card that the player can see.
void BlackjackGame::See(int iCard)
{
	const int iValue = Value(iCard);
	this->iCount += (iValue >= 2 && iValue <= 6) ? 1 : (iValue == 10 || iValue == 1) ? -1 : 0;
}

int BlackjackGame::NextCard(bool bSeen)
{
	const int iCard = this->iShoe[this->iNext++];
	if(bSeen)
	{
		this->See(iCard);
	}
	return iCard;
}

int BlackjackGame::TrueCount10(void) const
{
	return this->iCount * 10 * CARD_COUNT / GameMath::Max(this->CardsLeft(), 1);
}

int BlackjackGame::Total(const BLACKJACKHAND *pHand, bool *pSoft)
{
	int iTotal = 0;
	bool bAce = false;
	for(int iCard = 0; iCard < pHand->iCount; iCard++)
	{
		iTotal += Value(pHand->iCards[iCard]);
		bAce = bAce || CARD_RANK(pHand->iCards[iCard]) == 0;
	}
	const bool bSoft = bAce && iTotal <= 11;
	if(pSoft)
	{
		*pSoft = bSoft;
	}
	return iTotal + (bSoft ? 10 : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void BlackjackGame::Deal(void)
{
	if(this->uPhase != PHASE_BET)
	{
		return;
	}
	//A hand can take many cards when it is split, so a single deck is shuffled earlier.
	const int iCards = this->iDecks * CARD_COUNT;
	this->bShuffled = this->CardsLeft() < GameMath::Max(iCards / 4, CARD_COUNT / 2 + 8);
	if(this->bShuffled)
	{
		this->Shuffle();
	}

	memset(&this->DealerHand, 0, sizeof(this->DealerHand));
	memset(this->Hands, 0, sizeof(this->Hands));
	this->iHands = 1;
	this->iCurrent = 0;
	this->iWon = 0;
	this->bHoleShown = false;
	this->Hands[0].iBet = this->iBet;
	Add(&this->Hands[0], this->NextCard(true));
	Add(&this->DealerHand, this->NextCard(true));
	Add(&this->Hands[0], this->NextCard(true));
	Add(&this->DealerHand, this->NextCard(false));
	this->uPhase = PHASE_PLAYER;
	if(IsBlackjack(&this->Hands[0]) || IsBlackjack(&this->DealerHand))
	{
		this->Finish();
	}
}

bool BlackjackGame::Can(uint uAction) const
{
	if(this->uPhase != PHASE_PLAYER)
	{
		return false;
	}
	const BLACKJACKHAND *pHand = &this->Hands[this->iCurrent];
	switch(uAction)
	{
		case ACTION_DOUBLE: return pHand->iCount == 2;
		case ACTION_SPLIT: return pHand->iCount == 2 && this->iHands < BLACKJACK_MAX_HANDS && Value(pHand->iCards[0]) == Value(pHand->iCards[1]);
	}
	return true;
}

void BlackjackGame::Do(uint uAction)
{
	if(!this->Can(uAction))
	{
		return;
	}
	BLACKJACKHAND *pHand = &this->Hands[this->iCurrent];
	if(uAction == ACTION_STAY)
	{
		this->NextHand();
		return;
	}
	if(uAction == ACTION_SPLIT)
	{
		//The new hand comes right after this one.
		for(int iHand = this->iHands; iHand > this->iCurrent + 1; iHand--)
		{
			this->Hands[iHand] = this->Hands[iHand - 1];
		}
		this->iHands++;
		BLACKJACKHAND *pNew = &this->Hands[this->iCurrent + 1];
		memset(pNew, 0, sizeof(*pNew));
		pNew->iBet = pHand->iBet;
		Add(pNew, pHand->iCards[--pHand->iCount]);
		Add(pHand, this->NextCard(true));
		Add(pNew, this->NextCard(true));
		if(CARD_RANK(pHand->iCards[0]) == 0)
		{
			this->iCurrent++; //Aces get one card, and no more.
			this->NextHand();
		}
		else if(Total(pHand) == 21)
		{
			this->NextHand();
		}
		return;
	}

	if(uAction == ACTION_DOUBLE)
	{
		pHand->iBet *= 2;
	}
	Add(pHand, this->NextCard(true));
	const int iTotal = Total(pHand);
	if(iTotal > 21)
	{
		pHand->uResult = RESULT_BUST;
	}
	if(iTotal >= 21 || uAction == ACTION_DOUBLE)
	{
		this->NextHand();
	}
}

//After the last one it is the turn of the dealer, who does not play when every hand is lost already.
void BlackjackGame::NextHand(void)
{
	this->iCurrent++;
	while(this->iCurrent < this->iHands && Total(&this->Hands[this->iCurrent]) == 21)
	{
		this->iCurrent++;
	}
	if(this->iCurrent < this->iHands)
	{
		return;
	}
	bool bAnyLeft = false;
	for(int iHand = 0; iHand < this->iHands; iHand++)
	{
		bAnyLeft = bAnyLeft || this->Hands[iHand].uResult != RESULT_BUST;
	}
	if(bAnyLeft)
	{
		this->uPhase = PHASE_DEALER;
	}
	else{
		this->Finish();
	}
}

void BlackjackGame::DealerStep(void)
{
	if(this->uPhase != PHASE_DEALER)
	{
		return;
	}
	if(!this->bHoleShown)
	{
		this->bHoleShown = true;
		this->See(this->DealerHand.iCards[1]);
	}
	else if(Total(&this->DealerHand) < DEALER_STAYS)
	{
		Add(&this->DealerHand, this->NextCard(true));
	}
	else{
		this->Finish();
	}
}

void BlackjackGame::Finish(void)
{
	if(!this->bHoleShown)
	{
		this->bHoleShown = true;
		this->See(this->DealerHand.iCards[1]);
	}
	const int iDealer = Total(&this->DealerHand);
	const bool bDealerBlackjack = IsBlackjack(&this->DealerHand);
	this->iWon = 0;
	for(int iHand = 0; iHand < this->iHands; iHand++)
	{
		BLACKJACKHAND *pHand = &this->Hands[iHand];
		const int iTotal = Total(pHand);
		//21 with a split hand is not a blackjack.
		const bool bBlackjack = this->iHands == 1 && IsBlackjack(pHand);
		if(iTotal > 21)
		{
			pHand->uResult = RESULT_BUST;
		}
		else if(bBlackjack || bDealerBlackjack)
		{
			pHand->uResult = (bBlackjack && bDealerBlackjack) ? RESULT_PUSH : bBlackjack ? RESULT_BLACKJACK : RESULT_LOST;
		}
		else{
			pHand->uResult = (iDealer > 21 || iTotal > iDealer) ? RESULT_WON : (iTotal == iDealer) ? RESULT_PUSH : RESULT_LOST;
		}
		switch(pHand->uResult)
		{
			case RESULT_LOST:
			case RESULT_BUST: this->iWon -= pHand->iBet; break;
			case RESULT_WON: this->iWon += pHand->iBet; break;
			case RESULT_BLACKJACK: this->iWon += pHand->iBet * 3 / 2; break;
		}
	}
	this->iCurrent = -1;
	this->uPhase = PHASE_BET;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The basic strategy for several decks, when the dealer stays on every 17 and a split hand can be doubled.
uint BlackjackGame::Advice(void) const
{
	const BLACKJACKHAND *pHand = &this->Hands[GameMath::Max(this->iCurrent, 0)];
	const int iUp = Value(this->DealerHand.iCards[0]);
	const int iDealer = (iUp == 1) ? 11 : iUp;
	bool bSoft;
	const int iTotal = Total(pHand, &bSoft);

	if(this->Can(ACTION_SPLIT))
	{
		bool bSplit = false;
		switch(Value(pHand->iCards[0]))
		{
			case 1:
			case 8: bSplit = true; break;
			case 2:
			case 3:
			case 7: bSplit = iDealer <= 7; break;
			case 4: bSplit = iDealer == 5 || iDealer == 6; break;
			case 6: bSplit = iDealer <= 6; break;
			case 9: bSplit = iDealer <= 9 && iDealer != 7; break;
		}
		if(bSplit)
		{
			return ACTION_SPLIT;
		}
	}

	bool bDouble = false;
	bool bStay;
	if(bSoft)
	{
		switch(iTotal)
		{
			case 13:
			case 14: bDouble = iDealer == 5 || iDealer == 6; break;
			case 15:
			case 16: bDouble = iDealer >= 4 && iDealer <= 6; break;
			case 17:
			case 18: bDouble = iDealer >= 3 && iDealer <= 6; break;
		}
		bStay = iTotal >= 19 || (iTotal == 18 && iDealer <= 8);
	}
	else{
		bDouble = (iTotal == 9 && iDealer >= 3 && iDealer <= 6) || (iTotal == 10 && iDealer <= 9) || (iTotal == 11 && iDealer <= 10);
		bStay = iTotal >= 17 || (iTotal >= 13 && iDealer <= 6) || (iTotal == 12 && iDealer >= 4 && iDealer <= 6);
	}
	return (bDouble && this->Can(ACTION_DOUBLE)) ? ACTION_DOUBLE : bStay ? ACTION_STAY : ACTION_HIT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

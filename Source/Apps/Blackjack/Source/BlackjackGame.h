////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLACKJACK_BLACKJACKGAME_H_
#define _BLACKJACK_BLACKJACKGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    BlackjackGame: the rules, against a dealer who stays on every 17. A blackjack pays three to two, and the dealer looks for
        one before the hand is played. Two cards of the same value can be split, up to four hands. A split ace gets one card.
    It also knows the best decision for every hand (the basic strategy), and counts the cards: 2 to 6 are +1, and 10 to the
        ace -1. A high count is good for the player.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLACKJACK_MAX_DECKS		8
#define BLACKJACK_MAX_HANDS		4
#define BLACKJACK_MAX_CARDS		22		//21 aces are not too many with eight decks.
#define BLACKJACK_BET_STEP		10
#define BLACKJACK_MAX_BET		500

#define PHASE_BET				0		//Before a deal, also with the last hand still on the table.
#define PHASE_PLAYER			1
#define PHASE_DEALER			2		//DealerStep() goes on.

#define RESULT_NONE				0
#define RESULT_LOST				1
#define RESULT_BUST				2
#define RESULT_PUSH				3
#define RESULT_WON				4
#define RESULT_BLACKJACK		5

#define ACTION_HIT				0
#define ACTION_STAY				1
#define ACTION_DOUBLE			2
#define ACTION_SPLIT			3

typedef struct _tag_BlackjackHand {
	int iCards[BLACKJACK_MAX_CARDS];
	int iCount;
	int iBet;
	uint uResult;				//RESULT_*
} BLACKJACKHAND;

class BlackjackGame {
public:
	BlackjackGame(void);

	void SetDecks(int iDecks);				//1 to 8, shuffled. Only between two hands.
	int Decks(void) const { return this->iDecks; }
	void ChangeBet(int iChange);			//For the next deal.
	int Bet(void) const { return this->iBet; }

	uint Phase(void) const { return this->uPhase; }
	bool Can(uint uAction) const;			//ACTION_*
	void Deal(void);						//Shuffles first when three quarters of the cards are gone.
	void Do(uint uAction);
	void DealerStep(void);					//One card, or the end of the hand.

	const BLACKJACKHAND *Dealer(void) const { return &this->DealerHand; }
	bool IsHoleShown(void) const { return this->bHoleShown; }	//The second card of the dealer.
	const BLACKJACKHAND *Hand(int iHand) const { return &this->Hands[iHand]; }
	int HandCount(void) const { return this->iHands; }
	int Current(void) const { return this->iCurrent; }
	int Won(void) const { return this->iWon; }	//With the last deal, below 0 when it was lost.
	bool WasShuffled(void) const { return this->bShuffled; }	//Before this deal.

	uint Advice(void) const;				//ACTION_*, what the basic strategy says.
	int Count(void) const { return this->iCount; }
	int TrueCount10(void) const;			//For each deck that is left, times ten.
	int CardsLeft(void) const { return this->iDecks * CARD_COUNT - this->iNext; }

	static int Value(int iCard) { return GameMath::Min(CARD_RANK(iCard) + 1, 10); }	//An ace is 1.
	static int Total(const BLACKJACKHAND *pHand, bool *pSoft = NULL);	//An ace is 11 if that fits: it is soft then.

private:
	void Shuffle(void);
	int NextCard(bool bSeen);
	void See(int iCard);
	void NextHand(void);
	void Finish(void);

	int iShoe[BLACKJACK_MAX_DECKS * CARD_COUNT];
	int iDecks;
	int iNext;								//The next card in the shoe.
	int iCount;
	bool bShuffled;
	int iBet;
	uint uPhase;
	BLACKJACKHAND DealerHand;
	bool bHoleShown;
	BLACKJACKHAND Hands[BLACKJACK_MAX_HANDS];
	int iHands;
	int iCurrent;
	int iWon;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

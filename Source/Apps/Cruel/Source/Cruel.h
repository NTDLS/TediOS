////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CRUEL_CRUEL_H_
#define _CRUEL_CRUEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cruel: the rules. The aces are on their foundations, and the other cards in twelve stacks of four. Only the card on top of
        a stack moves: to its foundation, or on the next higher card of the same suit.
    When nothing goes any more, the stacks can be dealt again: they are picked up in order and put down in fours, so the cards
        stay in the same order but others are on top.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PILE_FOUNDATION		0	//And the next three. The one of a suit is PILE_FOUNDATION + CARD_SUIT().
#define PILE_STACK			4	//And the next eleven.
#define PILE_DEAL			16	//Always empty: a click deals again.
#define PILE_COUNT			17

class Cruel : public CardGame {
public:
	Cruel(void) : CardGame(PILE_COUNT) { }

	virtual bool IsWon(void) const { return this->iScore == CARD_COUNT; }
	virtual bool IsLost(void) const { return !this->AnyMove(); }
	virtual bool CanTake(int iPile, int iIndex) const;
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const;
	virtual bool CanClick(int iPile) const;
	virtual bool MoveUp(int iPile);

	int Deals(void) const { return this->iExtra[1]; }

protected:
	virtual void SetUp(uint uSeed);
	virtual void DoMove(int iFrom, int iIndex, int iTo);
	virtual void DoClick(int iPile);

private:
	void DealStacks(const int *pCards, int iCards);
	//iExtra[0] is 1 when a card has moved since the last deal, iExtra[1] counts the deals. The score is the cards on the
	//	foundations.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

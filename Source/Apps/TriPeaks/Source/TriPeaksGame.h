////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TRIPEAKS_TRIPEAKSGAME_H_
#define _TRIPEAKS_TRIPEAKSGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TriPeaksGame: the rules. Three peaks of cards that overlap, each card a pile of its own. One that no other card covers goes
        on the waste if it is one higher or lower than the card there. An ace is next to a two and to a king.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PILE_PEAK			0	//28 piles: rows of 3, 6, 9 and 10 cards, from the top.
#define PILE_STOCK			28
#define PILE_WASTE			29
#define PILE_COUNT			30
#define PEAK_CARDS			28

class TriPeaksGame : public CardGame {
public:
	TriPeaksGame(void) : CardGame(PILE_COUNT) { }

	virtual bool IsWon(void) const { return this->Left() == 0; }
	virtual bool IsLost(void) const { return !this->AnyMove(); }
	virtual bool CanTake(int iPile, int iIndex) const { return false; }	//Everything is done with one click.
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const { return false; }
	virtual bool CanClick(int iPile) const;

	int Left(void) const;								//Cards of the peaks.
	int Streak(void) const { return this->iExtra[0]; }	//Cards in a row without the stock.

	static void Place(int iPile, int *pRow, int *pHalves);	//Its row, and where it is in half cards from the left.

protected:
	virtual void SetUp(uint uSeed);
	virtual void DoClick(int iPile);

private:
	bool IsFree(int iPile) const;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

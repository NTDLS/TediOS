////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SPIDER_SPIDERGAME_H_
#define _SPIDER_SPIDERGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SpiderGame: the rules of Spider Solitaire, with two decks of one, two or four suits. The ten columns are built down
        without looking at the suit, but only cards of the same suit go together. A complete suit from the king to the ace
        leaves the table by itself. The stock puts one card on every column.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PILE_COLUMN			0	//And the next nine.
#define PILE_FOUNDATION		10	//And the next seven, from the left for each suit that is complete.
#define PILE_STOCK			18
#define PILE_COUNT			19

class SpiderGame : public CardGame {
public:
	SpiderGame(void) : CardGame(PILE_COUNT) { this->iSuits = 1; }

	void SetSuits(int iSuits) { this->iSuits = iSuits; }	//1, 2 or 4, before Deal().

	virtual int Score(void) const;
	virtual bool IsWon(void) const { return this->Complete() == 8; }
	virtual bool IsLost(void) const { return !this->Count(PILE_STOCK) && !this->AnyMove(); }
	virtual bool CanTake(int iPile, int iIndex) const;
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const;
	virtual bool CanClick(int iPile) const;

	int Complete(void) const { return this->iExtra[0]; }	//How many suits have left the table.

protected:
	virtual void SetUp(uint uSeed);
	virtual void DoMove(int iFrom, int iIndex, int iTo);
	virtual void DoClick(int iPile);

private:
	void RemoveSuit(int iPile);

	int iSuits;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

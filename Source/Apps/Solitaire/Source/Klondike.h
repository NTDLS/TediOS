////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOLITAIRE_KLONDIKE_H_
#define _SOLITAIRE_KLONDIKE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Klondike: the rules of the game that is usually called Solitaire.
    There are 13 piles. The stock is face down, its cards go to the waste. The foundations are built up from the ace,
        one for each suit. The columns are built down in alternating colors, and only a king goes on an empty one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PILE_STOCK			0
#define PILE_WASTE			1
#define PILE_FOUNDATION		2	//And the next three. The one of a suit is PILE_FOUNDATION + CARD_SUIT().
#define PILE_COLUMN			6	//And the next six.
#define PILE_COUNT			13

class Klondike : public CardGame {
public:
	Klondike(void) : CardGame(PILE_COUNT) { this->iDrawCount = 1; }

	void SetDrawCount(int iCards) { this->iDrawCount = iCards; }	//1 or 3, before Deal().

	virtual bool IsWon(void) const;
	virtual bool CanTake(int iPile, int iIndex) const;
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const;
	virtual bool CanClick(int iPile) const;
	virtual bool MoveUp(int iPile);
	virtual bool FindStep(int *pFrom, int *pTo) const;

protected:
	virtual void SetUp(uint uSeed);
	virtual void DoMove(int iFrom, int iIndex, int iTo);
	virtual void DoClick(int iPile);

private:
	void AddScore(int iPoints);

	int iDrawCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

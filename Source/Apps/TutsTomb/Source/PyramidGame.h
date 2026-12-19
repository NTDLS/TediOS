////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TUTSTOMB_PYRAMIDGAME_H_
#define _TUTSTOMB_PYRAMIDGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PyramidGame: the rules of Tut's Tomb. A pyramid of 28 cards that overlap, each one a pile of its own. Two cards that are
        13 together are removed, and a king alone. A card must be free: no other card covers it, or only the one that goes
        with it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PILE_PYRAMID		0	//28 piles: rows of 1 to 7 cards, from the top.
#define PILE_STOCK			28
#define PILE_WASTE			29
#define PILE_DONE			30
#define PILE_COUNT			31
#define PYRAMID_CARDS		28

class PyramidGame : public CardGame {
public:
	PyramidGame(void) : CardGame(PILE_COUNT) { this->iDrawCount = 1; }

	void SetDrawCount(int iCards) { this->iDrawCount = iCards; }	//1 or 3, before Deal().

	virtual bool IsWon(void) const { return this->Left() == 0; }
	virtual bool IsLost(void) const { return !this->AnyMove(); }
	virtual bool CanTake(int iPile, int iIndex) const;
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const;
	virtual bool CanClick(int iPile) const;

	int Left(void) const;								//Cards of the pyramid.

	static void Place(int iPile, int *pRow, int *pColumn);

protected:
	virtual void SetUp(uint uSeed);
	virtual void DoMove(int iFrom, int iIndex, int iTo);
	virtual void DoClick(int iPile);

private:
	int Covers(int iPile, int iCards[2]) const;

	int iDrawCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

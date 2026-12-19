////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FREECELL_FREECELL_H_
#define _FREECELL_FREECELL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FreeCell: the rules. All cards are face up in eight columns, which are built down in alternating colors. Each of the
        four free cells holds one card, and the foundations are built up from the ace.
    The games have the same numbers as the ones in Windows: number 1 to 32000 have the same cards there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Cards/CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PILE_FOUNDATION		0	//And the next three. The one of a suit is PILE_FOUNDATION + CARD_SUIT().
#define PILE_CELL			4	//And the next three.
#define PILE_COLUMN			8	//And the next seven.
#define PILE_COUNT			16

class FreeCell : public CardGame {
public:
	FreeCell(void) : CardGame(PILE_COUNT) { }

	virtual bool IsWon(void) const { return this->Done() == CARD_COUNT; }
	virtual bool IsLost(void) const { return !this->AnyMove(); }
	virtual bool CanTake(int iPile, int iIndex) const;
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const;
	virtual bool MoveUp(int iPile);
	virtual bool FindStep(int *pFrom, int *pTo) const;

	int MostCards(int iTo) const;		//That can go to this column at once.

protected:
	virtual void SetUp(uint uSeed);
	virtual void DoMove(int iFrom, int iIndex, int iTo);

private:
	int Done(void) const;				//The cards on the foundations.
	int EmptyPiles(int iFirst, int iPiles, int iExcept) const;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

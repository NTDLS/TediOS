////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOLITAIRE_KLONDIKE_H_
#define _SOLITAIRE_KLONDIKE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Klondike: the rules of the game that is usually called Solitaire, without any drawing.
    There are 13 piles. The stock is face down, its cards go to the waste. The foundations are built up from the ace,
        one for each suit. The columns are built down in alternating colors, and only a king goes on an empty one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CARD_COUNT			52
#define CARD_SUIT(iCard)	((iCard) / 13)	//0 spades, 1 hearts, 2 diamonds, 3 clubs.
#define CARD_RANK(iCard)	((iCard) % 13)	//0 is the ace, 12 the king.
#define CARD_RED(iCard)		(CARD_SUIT(iCard) == 1 || CARD_SUIT(iCard) == 2)

#define PILE_STOCK			0
#define PILE_WASTE			1
#define PILE_FOUNDATION		2	//And the next three. The one of a suit is PILE_FOUNDATION + CARD_SUIT().
#define PILE_COLUMN			6	//And the next six.
#define PILE_COUNT			13
#define PILE_MAX_CARDS		24	//The stock at the start. A column has at most 6 hidden cards and 13 others.

#define KLONDIKE_MAX_UNDO	1000

class Klondike {
public:
	Klondike(void);
	~Klondike(void);

	void Deal(uint uSeed, int iDrawCount);			//A new game. The same seed gives the same cards. iDrawCount is 1 or 3.

	int Count(int iPile) const { return this->Now.uCount[iPile]; }
	int Card(int iPile, int iIndex) const { return this->Now.uCards[iPile][iIndex]; }	//Index 0 is at the bottom.
	bool IsFaceUp(int iPile, int iIndex) const;
	int Score(void) const { return this->Now.iScore; }
	int Moves(void) const { return this->Now.iMoves; }
	bool IsWon(void) const;
	bool CanFinish(void) const;						//Every card is face up: the rest is only work.

	bool CanTake(int iPile, int iIndex) const;		//This card, with those on top of it.
	bool CanMove(int iFrom, int iIndex, int iTo) const;
	bool Move(int iFrom, int iIndex, int iTo);		//False if the rules do not allow it.
	bool MoveToFoundation(int iFrom);				//The card on top. False if it does not fit yet.
	bool MoveAnyToFoundation(void);					//One card, of any column or the waste.
	bool Draw(void);								//From the stock to the waste, or all of it back when the stock is empty.

	bool CanUndo(void) const { return this->iUndos > 0; }
	bool Undo(void);

private:
	//All that changes in a game. Undo keeps copies of it, so it is as small as it can be.
	typedef struct _tag_Table {
		byte uCards[PILE_COUNT][PILE_MAX_CARDS];
		byte uCount[PILE_COUNT];
		byte uHidden[PILE_COUNT];					//How many cards at the bottom are face down, for the columns.
		int iScore;
		int iMoves;
	} TABLE;

	Klondike(const Klondike &);
	Klondike &operator=(const Klondike &);

	void Remember(void);
	void AddScore(int iPoints);

	TABLE Now;
	TABLE *pUndo;									//The tables before each move, the last one is the newest.
	int iUndos;
	int iDrawCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

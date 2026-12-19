////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CARDS_CARDGAME_H_
#define _CARDS_CARDGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CardGame: the rules of a game for one player, without any drawing. The cards are in piles, numbered from 0. A game
        derives from it, deals the cards in SetUp(), and says which moves are right:

            class Cruel : public CardGame {
            public:
                Cruel(void) : CardGame(17) { }
                virtual bool IsWon(void) const;
                virtual bool CanTake(int iPile, int iIndex) const;
                virtual bool CanMove(int iFrom, int iIndex, int iTo) const;
            protected:
                virtual void SetUp(uint uSeed);
            };

    Undo works by itself for everything that is in the table: the cards, the score, and iExtra for what else a game has to
        remember.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CARD_COUNT			52
#define CARD_SUIT(iCard)	((iCard) / 13)	//0 spades, 1 hearts, 2 diamonds, 3 clubs.
#define CARD_RANK(iCard)	((iCard) % 13)	//0 is the ace, 12 the king.
#define CARD_RED(iCard)		(CARD_SUIT(iCard) == 1 || CARD_SUIT(iCard) == 2)
#define RANK_KING			12

#define CARDGAME_MAX_PILES	32
#define CARDGAME_MAX_CARDS	104		//Two decks.
#define CARDGAME_MAX_UNDO	1000
#define CARDGAME_EXTRA		2

class CardGame {
public:
	CardGame(int iPiles);
	virtual ~CardGame(void);

	void Deal(uint uSeed);							//A new game. The same seed gives the same cards.

	int Piles(void) const { return this->iPiles; }
	int Count(int iPile) const { return this->uCount[iPile]; }
	int Card(int iPile, int iIndex) const { return this->uCards[iPile][iIndex]; }	//Index 0 is at the bottom.
	int Top(int iPile) const { return this->uCount[iPile] ? this->uCards[iPile][this->uCount[iPile] - 1] : -1; }
	bool IsFaceUp(int iPile, int iIndex) const { return iIndex >= this->uHidden[iPile]; }
	virtual int Score(void) const { return this->iScore; }
	int Moves(void) const { return this->iMoves; }

	virtual bool IsWon(void) const = 0;
	virtual bool IsLost(void) const { return false; }	//Nothing can be done any more.

	virtual bool CanTake(int iPile, int iIndex) const = 0;	//This card, with those on top of it.
	virtual bool CanMove(int iFrom, int iIndex, int iTo) const = 0;
	virtual bool CanClick(int iPile) const { return false; }	//A pile that does something by itself, like the stock.
	bool Move(int iFrom, int iIndex, int iTo);		//False if the rules do not allow it.
	bool Click(int iPile);
	virtual bool MoveUp(int iPile) { return false; }	//For a double click: the card on top, to where it belongs.

	//Moves that the game makes itself after one of the player, like the last cards to the foundations.
	virtual bool FindStep(int *pFrom, int *pTo) const { return false; }
	bool Step(void);								//One card. Undo() takes it back with the move before it.

	bool CanUndo(void) const { return this->iUndos > 0; }
	bool Undo(void);

protected:
	virtual void SetUp(uint uSeed) = 0;				//Puts the cards on the empty piles.
	virtual void DoMove(int iFrom, int iIndex, int iTo) { this->MoveCards(iFrom, iIndex, iTo); }	//It is allowed.
	virtual void DoClick(int iPile) { }

	static void Shuffle(uint uSeed, int *pDeck, int iCards = CARD_COUNT);	//Fills it with the cards, 0 to 51 for each deck.
	void Put(int iPile, int iCard);					//On top.
	void MoveCards(int iFrom, int iIndex, int iTo);	//In the same order.
	void Clear(int iPile) { this->uCount[iPile] = 0; }	//Before its cards are dealt again.
	void TurnCards(int iFrom, int iCards, int iTo);	//One by one, so the first one is at the bottom.
	void Hide(int iPile, int iCards) { this->uHidden[iPile] = (byte)iCards; }	//The ones at the bottom are face down.
	int Hidden(int iPile) const { return this->uHidden[iPile]; }
	bool ShowTop(int iPile);						//Turns the card on top over if it is face down.
	bool AnyMove(void) const;						//Is there one at all? Also looks at CanClick().

	int iScore;
	int iExtra[CARDGAME_EXTRA];						//0 at the start.

private:
	//A table without the gaps between the piles: there can be many of them.
	typedef struct _tag_Saved_Table {
		byte uCards[CARDGAME_MAX_CARDS];			//One pile after another.
		byte uCount[CARDGAME_MAX_PILES];
		byte uHidden[CARDGAME_MAX_PILES];
		int iScore;
		int iMoves;
		int iExtra[CARDGAME_EXTRA];
	} SAVEDTABLE;

	CardGame(const CardGame &);
	CardGame &operator=(const CardGame &);

	void Remember(void);

	int iPiles;
	byte uCards[CARDGAME_MAX_PILES][CARDGAME_MAX_CARDS];
	byte uCount[CARDGAME_MAX_PILES];
	byte uHidden[CARDGAME_MAX_PILES];				//How many cards at the bottom are face down.
	int iMoves;
	SAVEDTABLE *pUndo;								//The tables before each move, the last one is the newest.
	int iUndos;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

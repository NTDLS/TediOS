////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_LIFEPLAYER_H_
#define _LIFEGENESIS_LIFEPLAYER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    LifePlayer: the computer player. For a turn it looks for the best new cell of its own color and the best one of the other
        color to take away, by trying what happens after them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "LifeGrid.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIFE_LEVELS			3		//0 to 2.

#define LIFE_OTHER(uColor)	((uColor) == LIFE_BLUE ? LIFE_RED : LIFE_BLUE)

typedef struct _tag_Life_Turn {
	int iAddX;						//-1 if there is nothing to add.
	int iAddY;
	int iTakeX;						//-1 if there is nothing to take.
	int iTakeY;
} LIFETURN;

class LifePlayer {
public:
	void Choose(const LifeGrid &Grid, uint uColor, int iLevel, LIFETURN *pTurn);
	static bool SeesTurn(int iLevel);	//It knows what the other player just did. Else it decides at the same time.
	static void Apply(LifeGrid *pGrid, uint uColor, const LIFETURN *pTurn);	//Leaves out what is not possible any more.

private:
	typedef struct _tag_Life_Choice {
		int iX;
		int iY;
		int iScore;
	} CHOICE;

	int Try(const LifeGrid &Grid, uint uColor, int iGenerations, const LIFETURN *pTurn);
	static void Keep(CHOICE *pBest, int *pCount, int iMost, const CHOICE *pNew);

	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

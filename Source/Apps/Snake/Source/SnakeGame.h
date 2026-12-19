////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SNAKE_SNAKEGAME_H_
#define _SNAKE_SNAKEGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SnakeGame: the rules of Snake, without any drawing. The board is made of cells, and Step() moves the snake by one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SNAKE_COLUMNS		32
#define SNAKE_ROWS			22
#define SNAKE_CELLS			(SNAKE_COLUMNS * SNAKE_ROWS)
#define SNAKE_START_LENGTH	4
#define SNAKE_BONUS_STEPS	45		//How long a bonus stays.

typedef struct _tag_Snake_Cell {
	int iX;
	int iY;
} SNAKECELL;

class SnakeGame {
public:
	SnakeGame(void);

	void Start(bool bWalls);			//Without walls, the snake comes back on the other side.
	void Turn(int iX, int iY);			//The direction, like (1, 0). It remembers two turns, for quick ones after each other.
	bool Step(void);					//False when the snake ran into something: it did not move then.

	int Length(void) const { return this->iLength; }
	const SNAKECELL *Body(int iIndex) const { return &this->Cells[iIndex]; }	//0 is the head.
	const SNAKECELL *OldTail(void) const { return &this->Tail; }	//Where the end was before the last step.
	const SNAKECELL *Direction(void) const { return &this->Going; }
	const SNAKECELL *Apple(void) const { return &this->Food; }
	const SNAKECELL *Bonus(void) const { return &this->Extra; }
	int BonusSteps(void) const { return this->iBonusSteps; }	//That are left to get it, 0 when there is none.
	int Eaten(void) const { return this->iEaten; }				//Apples.
	bool AteApple(void) const { return this->bAteApple; }		//With the last step.
	bool AteBonus(void) const { return this->bAteBonus; }
	bool IsFull(void) const { return this->iLength == SNAKE_CELLS; }

private:
	bool IsBody(int iX, int iY, int iCells) const;
	SNAKECELL FreeCell(void);

	SNAKECELL Cells[SNAKE_CELLS];
	int iLength;
	SNAKECELL Tail;
	SNAKECELL Going;
	SNAKECELL Turns[2];					//For the next steps.
	int iTurns;
	SNAKECELL Food;
	SNAKECELL Extra;
	int iBonusSteps;
	int iEaten;
	bool bAteApple;
	bool bAteBonus;
	bool bWalls;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

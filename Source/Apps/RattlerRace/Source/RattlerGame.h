////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RATTLERRACE_RATTLERGAME_H_
#define _RATTLERRACE_RATTLERGAME_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RattlerGame: the rules. The snake of the player eats all apples of a room, then a door opens at the top and it leaves for
        the next one. Walls, its own body, the other snakes and the balls end a life.
    When the time of a room is over, more apples come and everything is worth less.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/SnakeArt.h"
#include "RattlerRooms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RATTLER_MAX_LENGTH		400
#define RATTLER_MAX_SNAKES		4		//The player is the first one.
#define RATTLER_MAX_BALLS		3
#define RATTLER_APPLES_SHOWN	4		//At the same time.
#define RATTLER_SKILLS			4
#define RATTLER_LIVES			3

#define RATTLER_PLAYING			0
#define RATTLER_DIED			1
#define RATTLER_LEFT			2		//Out of the door.

#define APPLE_NONE				0
#define APPLE_RED				1
#define APPLE_GOLD				2

typedef struct _tag_Rattler {
	SNAKECELL Cells[RATTLER_MAX_LENGTH];	//0 is the head.
	int iLength;
	int iGrow;								//Cells that it still gets.
	SNAKECELL OldTail;
	SNAKECELL Going;
	bool bAlive;
} RATTLER;

typedef struct _tag_RattlerBall {
	SNAKECELL Cell;
	SNAKECELL Before;
	SNAKECELL Going;						//Diagonal.
} RATTLERBALL;

typedef struct _tag_RattlerApple {
	SNAKECELL Cell;
	uint uKind;								//APPLE_*
} RATTLERAPPLE;

class RattlerGame {
public:
	RattlerGame(void);

	void SetUp(int iSkill, int iSnakes, int iBalls);	//iSkill is 0 to 3, iSnakes are those of the computer.
	void StartRoom(int iRoom, bool bAgain);	//bAgain: after a life was lost. The apples that were eaten do not come back.
	void Turn(int iX, int iY);				//The direction, like (1, 0). It remembers two turns.
	void TurnSide(int iSide);				//-1 is left and 1 right, as the snake sees it.
	uint Step(void);						//RATTLER_*
	void AddTime(float fSeconds);

	int Room(void) const { return this->iRoom; }
	int Skill(void) const { return this->iSkill; }
	int Score(void) const { return this->iScore; }
	void ClearScore(void) { this->iScore = 0; }
	int ApplesLeft(void) const { return this->iApplesLeft; }
	int SecondsLeft(void) const { return GameMath::Max((int)this->fTime, 0); }
	bool IsLate(void) const { return this->bLate; }
	bool IsOpen(void) const { return this->iApplesLeft == 0; }	//The door.

	bool IsWall(int iX, int iY) const;		//The closed door is one too.
	int Snakes(void) const { return this->iSnakes + 1; }
	const RATTLER *Snake(int iSnake) const { return &this->Racers[iSnake]; }
	int Balls(void) const { return this->iBalls; }
	const RATTLERBALL *Ball(int iBall) const { return &this->Bouncers[iBall]; }
	float BallPart(float fStep) const { return ((float)(this->iStep & 1) + fStep) / 2.0f; }	//A ball needs two steps for a cell.
	const RATTLERAPPLE *Apple(int iApple) const { return &this->Food[iApple]; }	//RATTLER_APPLES_SHOWN

private:
	void FindReachable(void);
	bool IsSnake(int iX, int iY, bool bHeads) const;
	SNAKECELL FreeCell(int iDistance);
	void AddApples(void);
	void Put(RATTLER *pSnake, SNAKECELL Cell, int iLength);
	void Move(RATTLER *pSnake, SNAKECELL To);
	bool Eat(int iSnake);
	void MoveBalls(void);
	void Steer(RATTLER *pSnake);
	bool FindApple(const RATTLER *pSnake, SNAKECELL *pGoing);

	byte uWalls[RATTLER_ROWS][RATTLER_COLUMNS];
	byte uReachable[RATTLER_ROWS][RATTLER_COLUMNS];	//From the door.
	int iRoom;
	int iSkill;
	int iScore;
	int iApplesLeft;						//To eat in this room.
	float fTime;
	bool bLate;
	int iStep;
	RATTLER Racers[RATTLER_MAX_SNAKES];
	int iSnakes;							//Without the player.
	RATTLERBALL Bouncers[RATTLER_MAX_BALLS];
	int iBalls;
	RATTLERAPPLE Food[RATTLER_APPLES_SHOWN];
	SNAKECELL Turns[2];
	int iTurns;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

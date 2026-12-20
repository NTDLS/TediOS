////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZEWORLD_H_
#define _MAZE_MAZEWORLD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MazeWorld: the rules of the game, without any drawing: the player, the monsters, and what lies around.
    Every level has a key and an exit. The exit only opens with the key. Doors open by themselves.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "MazeMap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAZE_MAX_THINGS		160

#define THING_SLIME			0		//Slow, and takes two hits.
#define THING_BAT			1		//Quick.
#define THING_COIN			2
#define THING_KEY			3
#define THING_MEDKIT		4
#define THING_AMMO			5
#define THING_LAMP			6		//Only looks nice.

#define MAZE_PLAYING		0
#define MAZE_LEVEL_DONE		1		//NextLevel() goes on.
#define MAZE_DEAD			2

//What happened in an Update(), for the messages and the picture.
#define EVENT_SHOT			0x0001
#define EVENT_NO_AMMO		0x0002
#define EVENT_HURT			0x0004
#define EVENT_KILL			0x0008
#define EVENT_COIN			0x0010
#define EVENT_KEY			0x0020
#define EVENT_MEDKIT		0x0040
#define EVENT_AMMO			0x0080
#define EVENT_LOCKED		0x0100	//At the exit without the key.

typedef struct _tag_Maze_Thing {
	int iType;						//THING_*
	float fX;
	float fY;
	int iHealth;					//Of a monster, 0 when it is dead: it stays there.
	float fBite;					//Seconds until a monster can bite again.
	float fHurt;					//Seconds that it still displays that it was hit.
	bool bAwake;					//It has seen the player.
	bool bGone;						//Taken.
} MAZETHING;

typedef struct _tag_Maze_Input {
	float fForward;					//-1 to 1.
	float fRight;
	float fTurn;					//Radians, to the right.
	bool bFire;
} MAZEINPUT;

class MazeWorld {
public:
	MazeWorld(void);

	void Start(uint uSeed);			//A new game at level 1. The same seed gives the same mazes.
	void NextLevel(void);
	uint Update(float fSeconds, const MAZEINPUT *pInput);	//Returns EVENT_*.

	MazeMap *Map(void) { return &this->Walls; }
	int ThingCount(void) const { return this->iThings; }
	const MAZETHING *Thing(int iThing) const { return &this->Things[iThing]; }
	static bool IsMonster(int iType) { return iType <= THING_BAT; }

	float PlayerX(void) const { return this->fX; }
	float PlayerY(void) const { return this->fY; }
	float PlayerAngle(void) const { return this->fAngle; }
	float Walked(void) const { return this->fWalked; }		//Cells in this level, for the steps.
	int Health(void) const { return this->iHealth; }
	int Ammo(void) const { return this->iAmmo; }
	int Score(void) const { return this->iScore; }
	int Level(void) const { return this->iLevel; }
	bool HasKey(void) const { return this->bKey; }
	uint State(void) const { return this->uState; }			//MAZE_*

	//The cells that were on the screen. The renderer sets them, the map displays them.
	byte uSeen[MAZE_MAX_SIZE][MAZE_MAX_SIZE];

private:
	void CreateLevel(void);
	void Place(int iType, int iCount, int iMinDistance);
	void MoveBy(float *pX, float *pY, float fMoveX, float fMoveY, float fRadius);
	void MovePlayer(float fSeconds, const MAZEINPUT *pInput);
	void MoveDoors(float fSeconds);
	void MoveMonster(MAZETHING *pMonster, float fSeconds);
	void Fire(void);
	void Take(MAZETHING *pThing);

	MazeMap Walls;
	MAZETHING Things[MAZE_MAX_THINGS];
	int iThings;
	short iDistances[MAZE_MAX_SIZE * MAZE_MAX_SIZE];	//From the player: the monsters follow the numbers down.
	int iDistancesCell;									//The cell that they are from.

	float fX;
	float fY;
	float fAngle;
	float fWalked;
	float fFireWait;				//Seconds until the next shot.
	int iHealth;
	int iAmmo;
	int iScore;
	int iLevel;
	bool bKey;
	uint uState;
	uint uEvents;
	uint uSeed;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

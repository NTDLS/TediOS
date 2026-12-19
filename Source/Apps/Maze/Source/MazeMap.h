////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZEMAP_H_
#define _MAZE_MAZEMAP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MazeMap: the walls and the doors of one level. A level is a square of cells, each one is 1 x 1. Cells with two odd numbers
        are always free, the maze is made by opening walls between them. Then come a few rooms, and doors in their walls.
    X goes to the right on the map and Y down, and angles go from X to Y: 0 looks to the right, PI / 2 down.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAZE_MAX_SIZE		41		//Cells on a side, always odd.
#define MAZE_MAX_DOORS		48

#define CELL_FREE			0
#define CELL_STONE			1		//The walls. CELL_* - 1 is the number of the texture.
#define CELL_BRICK			2
#define CELL_MOSS			3
#define CELL_WOOD			4
#define CELL_DOOR			5
#define CELL_EXIT			6

typedef struct _tag_Maze_Door {
	int iX;
	int iY;
	bool bAcrossX;					//It blocks the way along X: the walls next to it are above and below.
	float fOpen;					//0 is closed, 1 is open. It slides into the wall.
} MAZEDOOR;

//What a ray hits.
typedef struct _tag_Ray_Hit {
	float fDistance;				//In lengths of the direction.
	float fAcross;					//Where on the wall, 0 to 1 from the left.
	int iCell;						//CELL_*
	bool bSideX;					//It hit a side that looks along X.
} RAYHIT;

class MazeMap {
public:
	MazeMap(void);

	void Create(int iSize, Random *pDice);

	int Size(void) const { return this->iSize; }
	GAME_INLINE int Cell(int iX, int iY) const { return this->uCells[iY][iX]; }
	int StartX(void) const { return 1; }
	int StartY(void) const { return 1; }
	int ExitX(void) const { return this->iExitX; }
	int ExitY(void) const { return this->iExitY; }
	int DoorCount(void) const { return this->iDoors; }
	MAZEDOOR *Door(int iDoor) { return &this->Doors[iDoor]; }

	bool CanStand(float fX, float fY, float fRadius) const;
	void Cast(float fX, float fY, float fDirectionX, float fDirectionY, RAYHIT *pHit) const;
	bool CanSee(float fX1, float fY1, float fX2, float fY2) const;

	//How many cells it is from here to every other one, through doors: pDistances[iY * MAZE_MAX_SIZE + iX]. -1 for walls.
	void FindDistances(int iX, int iY, short *pDistances) const;

private:
	void MakeMaze(Random *pDice);
	void MakeRoom(Random *pDice);
	void MakeDoors(Random *pDice);
	void MakeExit(void);

	byte uCells[MAZE_MAX_SIZE][MAZE_MAX_SIZE];
	byte uDoorAt[MAZE_MAX_SIZE][MAZE_MAX_SIZE];	//The number of the door in a cell.
	byte uRoomWall[MAZE_MAX_SIZE][MAZE_MAX_SIZE];	//Around a room: doors go here.
	MAZEDOOR Doors[MAZE_MAX_DOORS];
	int iDoors;
	int iSize;
	int iExitX;
	int iExitY;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZEMAP_CPP_
#define _MAZE_MAZEMAP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    True
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "MazeMap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DOOR_PASSABLE		0.8f	//So far open, and one can go through.
#define MAX_RAY_CELLS		(2 * MAZE_MAX_SIZE)

//The four neighbors of a cell.
static const int gStepX[4] = { 1, 0, -1, 0 };
static const int gStepY[4] = { 0, 1, 0, -1 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MazeMap::MazeMap(void)
{
	Random Dice(1);
	this->Create(11, &Dice);
}

void MazeMap::Create(int iSize, Random *pDice)
{
	this->iSize = GameMath::Clamp(iSize, 11, MAZE_MAX_SIZE) | 1;
	this->iDoors = 0;
	memset(this->uRoomWall, 0, sizeof(this->uRoomWall));
	memset(this->uDoorAt, 0, sizeof(this->uDoorAt));

	//All walls at first. Each part of the maze has its own kind, so that one can tell where one is.
	static const byte uKinds[4] = { CELL_STONE, CELL_BRICK, CELL_MOSS, CELL_STONE };
	const int iFirstKind = pDice->Range(0, 3);
	for(int iY = 0; iY < MAZE_MAX_SIZE; iY++)
	{
		for(int iX = 0; iX < MAZE_MAX_SIZE; iX++)
		{
			this->uCells[iY][iX] = uKinds[(iX / 8 + iY / 8 * 3 + iFirstKind) & 3];
		}
	}
	this->MakeMaze(pDice);
	const int iRooms = this->iSize / 5;
	for(int iRoom = 0; iRoom < iRooms; iRoom++)
	{
		this->MakeRoom(pDice);
	}
	this->MakeDoors(pDice);
	this->MakeExit();
}

//Goes from cell to cell in any direction where it has not been, and back when there is none: one way between any two cells.
void MazeMap::MakeMaze(Random *pDice)
{
	static const int iMaxPath = (MAZE_MAX_SIZE / 2) * (MAZE_MAX_SIZE / 2);
	short *pPath = new short[iMaxPath];		//The way back.
	int iLength = 1;
	pPath[0] = MAZE_MAX_SIZE + 1;
	this->uCells[1][1] = CELL_FREE;
	while(iLength)
	{
		const int iX = pPath[iLength - 1] % MAZE_MAX_SIZE;
		const int iY = pPath[iLength - 1] / MAZE_MAX_SIZE;
		int iPossible[4];
		int iCount = 0;
		for(int iSide = 0; iSide < 4; iSide++)
		{
			const int iNextX = iX + 2 * gStepX[iSide];
			const int iNextY = iY + 2 * gStepY[iSide];
			if(iNextX > 0 && iNextY > 0 && iNextX < this->iSize && iNextY < this->iSize && this->uCells[iNextY][iNextX] != CELL_FREE)
			{
				iPossible[iCount++] = iSide;
			}
		}
		if(!iCount)
		{
			iLength--;
			continue;
		}
		const int iSide = iPossible[pDice->Range(0, iCount - 1)];
		this->uCells[iY + gStepY[iSide]][iX + gStepX[iSide]] = CELL_FREE;
		this->uCells[iY + 2 * gStepY[iSide]][iX + 2 * gStepX[iSide]] = CELL_FREE;
		pPath[iLength++] = (short)((iY + 2 * gStepY[iSide]) * MAZE_MAX_SIZE + iX + 2 * gStepX[iSide]);
	}
	delete [] pPath;

	//A few more openings, so that there is more than one way.
	for(int iY = 1; iY < this->iSize - 1; iY++)
	{
		for(int iX = 1 + (iY & 1); iX < this->iSize - 1; iX += 2)
		{
			if(pDice->Chance(6))
			{
				this->uCells[iY][iX] = CELL_FREE;
			}
		}
	}
}

//Clears a rectangle. The ways of the maze that were cut become its entrances.
void MazeMap::MakeRoom(Random *pDice)
{
	const int iWidth = 3 + 2 * pDice->Range(0, 1);
	const int iHeight = 3 + 2 * pDice->Range(0, 1);
	const int iLeft = 1 + 2 * pDice->Range(0, (this->iSize - iWidth) / 2 - 1);
	const int iTop = 1 + 2 * pDice->Range(0, (this->iSize - iHeight) / 2 - 1);
	if(iLeft == 1 && iTop == 1)
	{
		return; //The player starts in a corridor.
	}
	for(int iY = iTop - 1; iY <= iTop + iHeight; iY++)
	{
		for(int iX = iLeft - 1; iX <= iLeft + iWidth; iX++)
		{
			const bool bInside = iX >= iLeft && iY >= iTop && iX < iLeft + iWidth && iY < iTop + iHeight;
			if(bInside)
			{
				this->uCells[iY][iX] = CELL_FREE;
			}
			else if(this->uCells[iY][iX] != CELL_FREE)
			{
				this->uCells[iY][iX] = CELL_WOOD;
			}
			this->uRoomWall[iY][iX] = !bInside;
		}
	}
}

//In the entrances of the rooms, where there is a wall on both sides and the way goes straight on.
void MazeMap::MakeDoors(Random *pDice)
{
	for(int iY = 1; iY < this->iSize - 1; iY++)
	{
		for(int iX = 1; iX < this->iSize - 1; iX++)
		{
			if(!this->uRoomWall[iY][iX] || this->uCells[iY][iX] != CELL_FREE || this->iDoors == MAZE_MAX_DOORS || !pDice->Chance(70))
			{
				continue;
			}
			const bool bLeft = this->uCells[iY][iX - 1] == CELL_FREE;
			const bool bRight = this->uCells[iY][iX + 1] == CELL_FREE;
			const bool bAbove = this->uCells[iY - 1][iX] == CELL_FREE;
			const bool bBelow = this->uCells[iY + 1][iX] == CELL_FREE;
			const bool bAcrossX = bLeft && bRight && this->uCells[iY - 1][iX] < CELL_DOOR && !bAbove && this->uCells[iY + 1][iX] < CELL_DOOR && !bBelow;
			const bool bAcrossY = bAbove && bBelow && this->uCells[iY][iX - 1] < CELL_DOOR && !bLeft && this->uCells[iY][iX + 1] < CELL_DOOR && !bRight;
			if(bAcrossX || bAcrossY)
			{
				MAZEDOOR *pDoor = &this->Doors[this->iDoors];
				pDoor->iX = iX;
				pDoor->iY = iY;
				pDoor->bAcrossX = bAcrossX;
				pDoor->fOpen = 0.0f;
				this->uCells[iY][iX] = CELL_DOOR;
				this->uDoorAt[iY][iX] = (byte)this->iDoors++;
			}
		}
	}
}

//In a wall of the cell that is the longest way from the start.
void MazeMap::MakeExit(void)
{
	short *pDistances = new short[MAZE_MAX_SIZE * MAZE_MAX_SIZE];
	this->FindDistances(this->StartX(), this->StartY(), pDistances);
	int iFarthest = -1;
	for(int iY = 1; iY < this->iSize - 1; iY++)
	{
		for(int iX = 1; iX < this->iSize - 1; iX++)
		{
			const int iDistance = pDistances[iY * MAZE_MAX_SIZE + iX];
			if(this->uCells[iY][iX] != CELL_FREE || iDistance <= iFarthest)
			{
				continue;
			}
			for(int iSide = 0; iSide < 4; iSide++)
			{
				const int iCell = this->uCells[iY + gStepY[iSide]][iX + gStepX[iSide]];
				if(iCell != CELL_FREE && iCell != CELL_DOOR)
				{
					iFarthest = iDistance;
					this->iExitX = iX + gStepX[iSide];
					this->iExitY = iY + gStepY[iSide];
				}
			}
		}
	}
	this->uCells[this->iExitY][this->iExitX] = CELL_EXIT;
	delete [] pDistances;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MazeMap::FindDistances(int iX, int iY, short *pDistances) const
{
	for(int iCell = 0; iCell < MAZE_MAX_SIZE * MAZE_MAX_SIZE; iCell++)
	{
		pDistances[iCell] = -1;
	}
	short *pQueue = new short[MAZE_MAX_SIZE * MAZE_MAX_SIZE];
	int iFirst = 0;
	int iEnd = 1;
	pQueue[0] = (short)(iY * MAZE_MAX_SIZE + iX);
	pDistances[pQueue[0]] = 0;
	while(iFirst < iEnd)
	{
		const int iCell = pQueue[iFirst++];
		for(int iSide = 0; iSide < 4; iSide++)
		{
			const int iNext = iCell + gStepY[iSide] * MAZE_MAX_SIZE + gStepX[iSide]; //There is always a wall at the edge.
			const int iKind = this->uCells[iNext / MAZE_MAX_SIZE][iNext % MAZE_MAX_SIZE];
			if((iKind == CELL_FREE || iKind == CELL_DOOR) && pDistances[iNext] < 0)
			{
				pDistances[iNext] = (short)(pDistances[iCell] + 1);
				pQueue[iEnd++] = (short)iNext;
			}
		}
	}
	delete [] pQueue;
}

//Is there room for something this large? It looks at the corners of a square, so fRadius has to be below 0.5.
bool MazeMap::CanStand(float fX, float fY, float fRadius) const
{
	for(int iCorner = 0; iCorner < 4; iCorner++)
	{
		const int iX = GameMath::Floor(fX + ((iCorner & 1) ? fRadius : -fRadius));
		const int iY = GameMath::Floor(fY + ((iCorner & 2) ? fRadius : -fRadius));
		if(iX < 0 || iY < 0 || iX >= this->iSize || iY >= this->iSize)
		{
			return false;
		}
		const int iCell = this->uCells[iY][iX];
		if(iCell != CELL_FREE && (iCell != CELL_DOOR || this->Doors[this->uDoorAt[iY][iX]].fOpen < DOOR_PASSABLE))
		{
			return false;
		}
	}
	return true;
}

//Follows a ray from cell to cell until there is a wall, or a door where it is not open.
void MazeMap::Cast(float fX, float fY, float fDirectionX, float fDirectionY, RAYHIT *pHit) const
{
	//A direction of 0 would never reach the next cell: a very long way instead.
	const float fPerX = (fDirectionX != 0.0f) ? GameMath::Abs(1.0f / fDirectionX) : 1.0e9f;	//From one cell to the next.
	const float fPerY = (fDirectionY != 0.0f) ? GameMath::Abs(1.0f / fDirectionY) : 1.0e9f;
	const int iStepX = (fDirectionX < 0.0f) ? -1 : 1;
	const int iStepY = (fDirectionY < 0.0f) ? -1 : 1;
	int iX = (int)fX;
	int iY = (int)fY;
	float fNextX = ((iStepX > 0) ? (float)(iX + 1) - fX : fX - (float)iX) * fPerX;	//Where the ray leaves this cell.
	float fNextY = ((iStepY > 0) ? (float)(iY + 1) - fY : fY - (float)iY) * fPerY;
	float fDistance = 0.0f;
	bool bSideX = false;

	for(int iCount = 0; iCount < MAX_RAY_CELLS; iCount++)
	{
		const int iCell = this->uCells[iY][iX];
		if(iCell == CELL_DOOR)
		{
			//The door is in the middle of its cell, so the ray can also go past it into the next one.
			const MAZEDOOR *pDoor = &this->Doors[this->uDoorAt[iY][iX]];
			const float fDoor = pDoor->bAcrossX ? ((float)iX + 0.5f - fX) * (float)iStepX * fPerX
				: ((float)iY + 0.5f - fY) * (float)iStepY * fPerY;
			const float fAlong = pDoor->bAcrossX ? fY + fDirectionY * fDoor - (float)iY : fX + fDirectionX * fDoor - (float)iX;
			if(fDoor > 0.0f && fAlong >= pDoor->fOpen && fAlong < 1.0f)
			{
				pHit->fDistance = fDoor;
				pHit->fAcross = fAlong - pDoor->fOpen;
				pHit->iCell = CELL_DOOR;
				pHit->bSideX = pDoor->bAcrossX;
				return;
			}
		}
		else if(iCell != CELL_FREE)
		{
			const float fAlong = bSideX ? fY + fDirectionY * fDistance - (float)iY : fX + fDirectionX * fDistance - (float)iX;
			//Turned around on the sides where it would be seen in a mirror.
			const bool bTurned = bSideX ? iStepX < 0 : iStepY > 0;
			pHit->fDistance = fDistance;
			pHit->fAcross = GameMath::Clamp(bTurned ? 1.0f - fAlong : fAlong, 0.0f, 0.9999f);
			pHit->iCell = iCell;
			pHit->bSideX = bSideX;
			return;
		}
		bSideX = fNextX < fNextY;
		if(bSideX)
		{
			fDistance = fNextX;
			fNextX += fPerX;
			iX += iStepX;
		}
		else{
			fDistance = fNextY;
			fNextY += fPerY;
			iY += iStepY;
		}
	}
	pHit->fDistance = (float)MAX_RAY_CELLS;
	pHit->fAcross = 0.0f;
	pHit->iCell = CELL_STONE;
	pHit->bSideX = false;
}

bool MazeMap::CanSee(float fX1, float fY1, float fX2, float fY2) const
{
	RAYHIT Hit;
	this->Cast(fX1, fY1, fX2 - fX1, fY2 - fY1, &Hit);
	return Hit.fDistance >= 1.0f; //The direction is as long as the way, so 1 is the other end.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

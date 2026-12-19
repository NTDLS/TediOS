////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_LIFEGRID_CPP_
#define _LIFEGENESIS_LIFEGRID_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LifeGrid.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //The computer tries thousands of generations for a turn.

#include "../../../Common/STDLib.H"
#include "LifeGrid.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void LifeGrid::SetSize(int iColumns, int iRows)
{
	this->iColumns = iColumns;
	this->iRows = iRows;
	memset(this->uCells, 0, sizeof(this->uCells));
}

int LifeGrid::Count(uint uColor) const
{
	int iCount = 0;
	for(int iY = 1; iY <= this->iRows; iY++)
	{
		for(int iX = 1; iX <= this->iColumns; iX++)
		{
			iCount += (this->uCells[iY][iX] == uColor) ? 1 : 0;
		}
	}
	return iCount;
}

//Of the eight around it: the blue ones in the low four bits, the red ones above them. With the edge, so from 1.
inline uint LifeGrid::Sum(int iX, int iY) const
{
	const byte *pAbove = &this->uCells[iY - 1][iX];
	const byte *pHere = &this->uCells[iY][iX];
	const byte *pBelow = &this->uCells[iY + 1][iX];
	return (uint)(pAbove[-1] + pAbove[0] + pAbove[1] + pHere[-1] + pHere[1] + pBelow[-1] + pBelow[0] + pBelow[1]);
}

int LifeGrid::Neighbors(int iX, int iY) const
{
	const uint uSum = this->Sum(iX + 1, iY + 1);
	return (int)((uSum & 15) + (uSum >> 4));
}

void LifeGrid::Next(void)
{
	byte uNext[LIFE_MAX_ROWS + 2][LIFE_MAX_COLUMNS + 2];
	for(int iY = 1; iY <= this->iRows; iY++)
	{
		for(int iX = 1; iX <= this->iColumns; iX++)
		{
			const uint uSum = this->Sum(iX, iY);
			const uint uAll = (uSum & 15) + (uSum >> 4);
			const byte uHere = this->uCells[iY][iX];
			uNext[iY][iX] = uHere ? ((uAll == 2 || uAll == 3) ? uHere : LIFE_EMPTY)
				: (uAll == 3) ? (((uSum & 15) >= 2) ? LIFE_BLUE : LIFE_RED) : LIFE_EMPTY;
		}
	}
	for(int iY = 1; iY <= this->iRows; iY++)
	{
		memcpy(&this->uCells[iY][1], &uNext[iY][1], this->iColumns);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RATTLERRACE_RATTLERROOMS_CPP_
#define _RATTLERRACE_RATTLERROOMS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RattlerRooms.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Game/GameMath.h"
#include "RattlerRooms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef byte WALLS[RATTLER_ROWS][RATTLER_COLUMNS];

static void Fill(WALLS uWalls, int iX, int iY, int iWidth, int iHeight, byte uWall)
{
	for(int iRow = GameMath::Max(iY, 0); iRow < GameMath::Min(iY + iHeight, RATTLER_ROWS); iRow++)
	{
		for(int iColumn = GameMath::Max(iX, 0); iColumn < GameMath::Min(iX + iWidth, RATTLER_COLUMNS); iColumn++)
		{
			uWalls[iRow][iColumn] = uWall;
		}
	}
}

//The same on all four sides: left, right, top and bottom.
static void FillFour(WALLS uWalls, int iX, int iY, int iWidth, int iHeight)
{
	const int iRight = RATTLER_COLUMNS - iX - iWidth;
	const int iBottom = RATTLER_ROWS - iY - iHeight;
	Fill(uWalls, iX, iY, iWidth, iHeight, 1);
	Fill(uWalls, iRight, iY, iWidth, iHeight, 1);
	Fill(uWalls, iX, iBottom, iWidth, iHeight, 1);
	Fill(uWalls, iRight, iBottom, iWidth, iHeight, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//iMore is 0 to 2: the second and the third time, a kind has more walls.
void RattlerRooms::Build(int iRoom, WALLS uWalls)
{
	const int iKind = (iRoom - 1) % 10;
	const int iMore = (iRoom - 1) / 10;
	memset(uWalls, 0, sizeof(WALLS));
	switch(iKind)
	{
		case 0: //Nothing, then some blocks.
			for(int iBlock = 0; iBlock < iMore * 2; iBlock++)
			{
				FillFour(uWalls, 5 + iBlock * 5, 5 + (iBlock & 1) * 4, 2, 2);
			}
			break;
		case 1: //Walls from top to bottom.
			for(int iWall = 0; iWall <= iMore; iWall++)
			{
				FillFour(uWalls, 5 + iWall * 4, 5 - iWall, 1, 8 + iWall);
			}
			break;
		case 2: //Walls from side to side, open in the middle.
			for(int iWall = 0; iWall <= iMore; iWall++)
			{
				FillFour(uWalls, 5 + iWall, 5 + iWall * 3, 10 - iWall, 1);
			}
			break;
		case 3: //A cross.
			FillFour(uWalls, 5, 12, 10, 1);
			FillFour(uWalls, 18, 5, 1, 5);
			for(int iWall = 0; iWall < iMore; iWall++)
			{
				FillFour(uWalls, 5 + iWall * 5, 5, 1, 5);
			}
			break;
		case 4: //A box with doors, and smaller ones in it.
			for(int iBox = 0; iBox <= iMore; iBox++)
			{
				const int iX = 5 + iBox * 4;
				const int iY = 4 + iBox * 3;
				FillFour(uWalls, iX, iY, 12 - iBox * 4, 1);
				FillFour(uWalls, iX, iY, 1, 7 - iBox * 3);
			}
			break;
		case 5: //Long walls, open at one end: left, then right.
			for(int iWall = 0; iWall < 3 + iMore; iWall++)
			{
				const int iY = 4 + iWall * 18 / (2 + iMore);
				Fill(uWalls, (iWall & 1) ? 5 : 1, iY, RATTLER_COLUMNS - 6, 1, 1);
			}
			break;
		case 6: //Pillars.
			for(int iY = 5; iY < RATTLER_ROWS - 4; iY += 5)
			{
				for(int iX = 4; iX < RATTLER_COLUMNS - 3; iX += 7 - iMore * 2)
				{
					Fill(uWalls, iX, iY, 1, 1 + iMore / 2, 1);
				}
			}
			break;
		case 7: //Stairs to the middle.
			for(int iStep = 0; iStep < 5 + iMore; iStep++)
			{
				FillFour(uWalls, 4 + iStep * 2, 4 + iStep, 2, 1);
				if(iMore == 2 && iStep < 5)
				{
					FillFour(uWalls, 14 - iStep, 2 + iStep, 1, 1);
				}
			}
			break;
		case 8: //Chambers with doors.
			for(int iWall = 1; iWall <= 2 + (iMore > 0 ? 1 : 0); iWall++)
			{
				const int iX = iWall * RATTLER_COLUMNS / (3 + (iMore > 0 ? 1 : 0));
				Fill(uWalls, iX, 1, 1, RATTLER_ROWS - 2, 1);
				Fill(uWalls, iX, 5, 1, 3, 0);
				Fill(uWalls, iX, 18, 1, 3, 0);
			}
			Fill(uWalls, 1, 12, RATTLER_COLUMNS - 2, 1, 1);
			for(int iX = 4; iX < RATTLER_COLUMNS - 2; iX += (iMore == 2) ? 9 : 7)
			{
				Fill(uWalls, iX, 12, 3, 1, 0);
			}
			break;
		case 9: //Combs from above and below.
			for(int iX = 4; iX < RATTLER_COLUMNS - 3; iX += 6 - iMore)
			{
				const bool bUp = ((iX - 4) / (6 - iMore)) & 1;
				Fill(uWalls, iX, bUp ? 1 : 7 - iMore, 1, RATTLER_ROWS - 8 + iMore, 1);
			}
			break;
	}

	//The edge, with room behind the doors.
	Fill(uWalls, 0, 0, RATTLER_COLUMNS, 1, 1);
	Fill(uWalls, 0, RATTLER_ROWS - 1, RATTLER_COLUMNS, 1, 1);
	Fill(uWalls, 0, 0, 1, RATTLER_ROWS, 1);
	Fill(uWalls, RATTLER_COLUMNS - 1, 0, 1, RATTLER_ROWS, 1);
	Fill(uWalls, RATTLER_DOOR_X - 2, 1, 5, 3, 0);
	Fill(uWalls, RATTLER_DOOR_X - 2, RATTLER_ROWS - 4, 5, 3, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

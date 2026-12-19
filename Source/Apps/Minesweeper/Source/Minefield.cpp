////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MINESWEEPER_MINEFIELD_CPP_
#define _MINESWEEPER_MINEFIELD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Minefield.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "Minefield.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Minefield::Minefield(void)
{
	this->Start(9, 9, 10, 1);
}

void Minefield::Start(int iWidth, int iHeight, int iMines, uint uSeed)
{
	memset(this->Cells, 0, sizeof(this->Cells));
	this->iWidth = iWidth;
	this->iHeight = iHeight;
	this->iMines = iMines;
	this->iFlags = 0;
	this->iClosed = iWidth * iHeight - iMines;
	this->uState = MINES_READY;
	this->Dice.SetSeed(uSeed);
}

//Puts the mines anywhere but on and around the cell that is opened first, and counts the numbers.
void Minefield::PlaceMines(int iSafeX, int iSafeY)
{
	int iPlaces[MINEFIELD_MAX_CELLS];
	int iCount = 0;
	for(int iCell = 0; iCell < this->iWidth * this->iHeight; iCell++)
	{
		const int iFromX = GameMath::Abs(iCell % this->iWidth - iSafeX);
		const int iFromY = GameMath::Abs(iCell / this->iWidth - iSafeY);
		if(iFromX > 1 || iFromY > 1)
		{
			iPlaces[iCount++] = iCell;
		}
	}
	this->Dice.Shuffle(iPlaces, iCount);
	for(int iMine = 0; iMine < this->iMines && iMine < iCount; iMine++)
	{
		const int iMineX = iPlaces[iMine] % this->iWidth;
		const int iMineY = iPlaces[iMine] / this->iWidth;
		this->Cell(iMineX, iMineY)->bMine = true;
		for(int iY = iMineY - 1; iY <= iMineY + 1; iY++)
		{
			for(int iX = iMineX - 1; iX <= iMineX + 1; iX++)
			{
				if(this->Contains(iX, iY))
				{
					this->Cell(iX, iY)->iNumber++;
				}
			}
		}
	}
}

//Opens a cell without a mine. If there are none next to it, its neighbours are opened too, and so on. With a list of cells
//	to do and not by calling itself: a large empty field would need a lot of stack.
void Minefield::Uncover(int iX, int iY)
{
	int iToDo[MINEFIELD_MAX_CELLS];
	int iCount = 0;
	this->Cell(iX, iY)->bOpen = true; //Every cell is opened before it is added, so each is in the list once.
	iToDo[iCount++] = iY * this->iWidth + iX;
	while(iCount > 0)
	{
		const int iCell = iToDo[--iCount];
		this->iClosed--;
		if(this->Cells[iCell].iNumber > 0)
		{
			continue;
		}
		for(int iNextY = iCell / this->iWidth - 1; iNextY <= iCell / this->iWidth + 1; iNextY++)
		{
			for(int iNextX = iCell % this->iWidth - 1; iNextX <= iCell % this->iWidth + 1; iNextX++)
			{
				if(this->Contains(iNextX, iNextY) && !this->IsOpen(iNextX, iNextY) && !this->HasFlag(iNextX, iNextY))
				{
					this->Cell(iNextX, iNextY)->bOpen = true;
					iToDo[iCount++] = iNextY * this->iWidth + iNextX;
				}
			}
		}
	}
}

//The game is won when only mines are closed. They all get their flag then.
void Minefield::CheckWon(void)
{
	if(this->uState != MINES_PLAYING || this->iClosed > 0)
	{
		return;
	}
	this->uState = MINES_WON;
	this->iFlags = this->iMines;
	for(int iCell = 0; iCell < this->iWidth * this->iHeight; iCell++)
	{
		this->Cells[iCell].bFlag = this->Cells[iCell].bMine;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Minefield::Open(int iX, int iY)
{
	if(!this->Contains(iX, iY) || this->uState == MINES_WON || this->uState == MINES_LOST)
	{
		return false;
	}
	CELL *pCell = this->Cell(iX, iY);
	if(pCell->bOpen || pCell->bFlag)
	{
		return false;
	}
	if(this->uState == MINES_READY)
	{
		this->PlaceMines(iX, iY);
		this->uState = MINES_PLAYING;
	}
	if(pCell->bMine)
	{
		pCell->bOpen = true;
		pCell->bExploded = true;
		this->uState = MINES_LOST;
		return true;
	}
	this->Uncover(iX, iY);
	this->CheckWon();
	return true;
}

bool Minefield::OpenAround(int iX, int iY)
{
	if(!this->Contains(iX, iY) || this->uState != MINES_PLAYING || !this->IsOpen(iX, iY))
	{
		return false;
	}
	int iFound = 0;
	for(int iNextY = iY - 1; iNextY <= iY + 1; iNextY++)
	{
		for(int iNextX = iX - 1; iNextX <= iX + 1; iNextX++)
		{
			iFound += (this->Contains(iNextX, iNextY) && this->HasFlag(iNextX, iNextY)) ? 1 : 0;
		}
	}
	if(iFound != this->Number(iX, iY))
	{
		return false;
	}

	//Every one of them, also after a mine: then the player sees all mistakes at once.
	bool bChanged = false;
	bool bLost = false;
	for(int iNextY = iY - 1; iNextY <= iY + 1; iNextY++)
	{
		for(int iNextX = iX - 1; iNextX <= iX + 1; iNextX++)
		{
			this->uState = MINES_PLAYING;
			bChanged = this->Open(iNextX, iNextY) || bChanged;
			bLost = bLost || this->uState == MINES_LOST;
		}
	}
	if(bLost)
	{
		this->uState = MINES_LOST;
	}
	return bChanged;
}

bool Minefield::ToggleFlag(int iX, int iY)
{
	if(!this->Contains(iX, iY) || this->uState == MINES_WON || this->uState == MINES_LOST || this->IsOpen(iX, iY))
	{
		return false;
	}
	CELL *pCell = this->Cell(iX, iY);
	pCell->bFlag = !pCell->bFlag;
	this->iFlags += pCell->bFlag ? 1 : -1;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

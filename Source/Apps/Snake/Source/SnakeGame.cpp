////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SNAKE_SNAKEGAME_CPP_
#define _SNAKE_SNAKEGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SnakeGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "SnakeGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPLES_PER_BONUS	5

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SnakeGame::SnakeGame(void)
{
	this->Start(true);
}

void SnakeGame::Start(bool bWalls)
{
	this->bWalls = bWalls;
	this->iLength = SNAKE_START_LENGTH;
	for(int iCell = 0; iCell < this->iLength; iCell++)
	{
		this->Cells[iCell].iX = SNAKE_COLUMNS / 3 - iCell;
		this->Cells[iCell].iY = SNAKE_ROWS / 2;
	}
	this->Tail = this->Cells[this->iLength - 1];
	this->Going.iX = 1;
	this->Going.iY = 0;
	this->iTurns = 0;
	this->iBonusSteps = 0;
	this->iEaten = 0;
	this->bAteApple = false;
	this->bAteBonus = false;
	this->Extra.iX = -1;
	this->Extra.iY = -1;
	this->Food = this->Extra;
	this->Food = this->FreeCell();
}

//Is one of the first iCells cells of the snake here?
bool SnakeGame::IsBody(int iX, int iY, int iCells) const
{
	for(int iCell = 0; iCell < iCells; iCell++)
	{
		if(this->Cells[iCell].iX == iX && this->Cells[iCell].iY == iY)
		{
			return true;
		}
	}
	return false;
}

//Any cell without the snake, the apple or the bonus. (-1, -1) when there is none.
SNAKECELL SnakeGame::FreeCell(void)
{
	SNAKECELL Cell;
	//Starts at any cell and takes the first free one from there, so it also ends quickly on a board that is almost full.
	const int iFirst = this->Dice.Range(0, SNAKE_CELLS - 1);
	for(int iNumber = 0; iNumber < SNAKE_CELLS; iNumber++)
	{
		const int iCell = (iFirst + iNumber) % SNAKE_CELLS;
		Cell.iX = iCell % SNAKE_COLUMNS;
		Cell.iY = iCell / SNAKE_COLUMNS;
		const bool bFood = (Cell.iX == this->Food.iX && Cell.iY == this->Food.iY)
			|| (this->iBonusSteps && Cell.iX == this->Extra.iX && Cell.iY == this->Extra.iY);
		if(!bFood && !this->IsBody(Cell.iX, Cell.iY, this->iLength))
		{
			return Cell;
		}
	}
	Cell.iX = -1;
	Cell.iY = -1;
	return Cell;
}

void SnakeGame::Turn(int iX, int iY)
{
	//Compared to where it goes after the turns that are waiting. Straight on and straight back are no turns.
	const SNAKECELL *pBefore = this->iTurns ? &this->Turns[this->iTurns - 1] : &this->Going;
	if(this->iTurns < 2 && (iX != 0) != (pBefore->iX != 0))
	{
		this->Turns[this->iTurns].iX = iX;
		this->Turns[this->iTurns].iY = iY;
		this->iTurns++;
	}
}

bool SnakeGame::Step(void)
{
	if(this->iTurns)
	{
		this->Going = this->Turns[0];
		this->Turns[0] = this->Turns[1];
		this->iTurns--;
	}
	SNAKECELL Next;
	Next.iX = this->Cells[0].iX + this->Going.iX;
	Next.iY = this->Cells[0].iY + this->Going.iY;
	if(this->bWalls && (Next.iX < 0 || Next.iY < 0 || Next.iX >= SNAKE_COLUMNS || Next.iY >= SNAKE_ROWS))
	{
		return false;
	}
	Next.iX = (Next.iX + SNAKE_COLUMNS) % SNAKE_COLUMNS;
	Next.iY = (Next.iY + SNAKE_ROWS) % SNAKE_ROWS;

	this->bAteApple = Next.iX == this->Food.iX && Next.iY == this->Food.iY;
	this->bAteBonus = this->iBonusSteps && Next.iX == this->Extra.iX && Next.iY == this->Extra.iY;
	//The end moves away in the same step, unless the snake grows.
	if(this->IsBody(Next.iX, Next.iY, this->iLength - (this->bAteApple ? 0 : 1)))
	{
		return false;
	}

	this->Tail = this->Cells[this->iLength - 1];
	if(this->bAteApple)
	{
		this->iLength++;
		this->iEaten++;
	}
	memmove(&this->Cells[1], &this->Cells[0], (this->iLength - 1) * sizeof(SNAKECELL));
	this->Cells[0] = Next;

	if(this->bAteBonus)
	{
		this->iBonusSteps = 0;
	}
	else if(this->iBonusSteps)
	{
		this->iBonusSteps--;
	}
	if(this->bAteApple)
	{
		this->Food = this->FreeCell();
		if(this->iEaten % APPLES_PER_BONUS == 0)
		{
			this->Extra = this->FreeCell();
			this->iBonusSteps = (this->Extra.iX >= 0) ? SNAKE_BONUS_STEPS : 0;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

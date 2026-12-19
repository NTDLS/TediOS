////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_LIFEGRID_H_
#define _LIFEGENESIS_LIFEGRID_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    LifeGrid: cells that live and die by the rules of Conway's Life, in two colors. A cell with two or three neighbors stays
        alive, and an empty square with three gets a new cell, in the color that most of the three have. Nothing lives outside
        of the edges.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIFE_MAX_COLUMNS	64
#define LIFE_MAX_ROWS		40

#define LIFE_EMPTY			0
#define LIFE_BLUE			1
#define LIFE_RED			16		//So that one sum counts the neighbors of both colors.

class LifeGrid {
public:
	LifeGrid(void) { this->SetSize(LIFE_MAX_COLUMNS, LIFE_MAX_ROWS); }

	void SetSize(int iColumns, int iRows);	//Empty after it.
	int Columns(void) const { return this->iColumns; }
	int Rows(void) const { return this->iRows; }
	uint Cell(int iX, int iY) const { return this->uCells[iY + 1][iX + 1]; }	//Also right outside of the edges: LIFE_EMPTY.
	void SetCell(int iX, int iY, uint uColor) { this->uCells[iY + 1][iX + 1] = (byte)uColor; }

	int Count(uint uColor) const;
	int Neighbors(int iX, int iY) const;	//Of both colors.
	void Next(void);						//One generation.

private:
	uint Sum(int iX, int iY) const;

	byte uCells[LIFE_MAX_ROWS + 2][LIFE_MAX_COLUMNS + 2];	//With an empty edge, that stays empty.
	int iColumns;
	int iRows;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MINESWEEPER_MINEFIELD_H_
#define _MINESWEEPER_MINEFIELD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Minefield: the rules of Minesweeper, without any drawing. The mines are only placed at the first Open(), so that the
        first cell is never a mine, and has none next to it either when there is room.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MINEFIELD_MAX_WIDTH		30
#define MINEFIELD_MAX_HEIGHT	16
#define MINEFIELD_MAX_CELLS		(MINEFIELD_MAX_WIDTH * MINEFIELD_MAX_HEIGHT)

#define MINES_READY		0	//Nothing has been opened yet.
#define MINES_PLAYING	1
#define MINES_WON		2
#define MINES_LOST		3

class Minefield {
public:
	Minefield(void);

	void Start(int iWidth, int iHeight, int iMines, uint uSeed);	//A new game. The same seed and first cell give the same field.
	bool Open(int iX, int iY);			//False if nothing changed, like for a flag.
	bool OpenAround(int iX, int iY);	//All neighbours without a flag, when as many have a flag as the number on the cell says.
	bool ToggleFlag(int iX, int iY);

	int Width(void) const { return this->iWidth; }
	int Height(void) const { return this->iHeight; }
	int MinesLeft(void) const { return this->iMines - this->iFlags; }	//Negative with too many flags.
	uint State(void) const { return this->uState; }						//MINES_*

	bool Contains(int iX, int iY) const { return iX >= 0 && iY >= 0 && iX < this->iWidth && iY < this->iHeight; }
	bool IsOpen(int iX, int iY) const { return this->Cell(iX, iY)->bOpen; }
	bool HasFlag(int iX, int iY) const { return this->Cell(iX, iY)->bFlag; }
	bool IsMine(int iX, int iY) const { return this->Cell(iX, iY)->bMine; }
	bool IsExploded(int iX, int iY) const { return this->Cell(iX, iY)->bExploded; }	//The mine that ended the game.
	int Number(int iX, int iY) const { return this->Cell(iX, iY)->iNumber; }			//How many mines are next to it.

private:
	typedef struct _tag_Cell {
		bool bMine;
		bool bOpen;
		bool bFlag;
		bool bExploded;
		int iNumber;
	} CELL;

	const CELL *Cell(int iX, int iY) const { return &this->Cells[iY * this->iWidth + iX]; }
	CELL *Cell(int iX, int iY) { return &this->Cells[iY * this->iWidth + iX]; }
	void PlaceMines(int iSafeX, int iSafeY);
	void Uncover(int iX, int iY);
	void CheckWon(void);

	CELL Cells[MINEFIELD_MAX_CELLS];
	int iWidth;
	int iHeight;
	int iMines;
	int iFlags;
	int iClosed;			//Cells without a mine that still have to be opened.
	uint uState;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

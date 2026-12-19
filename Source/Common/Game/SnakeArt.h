////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_SNAKEART_H_
#define _GAME_SNAKEART_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SnakeArt: draws a snake that moves smoothly from cell to cell, and the apples for it. Snake and Rattler Race have the
        rules, this is only how it looks. The cells start at the top left of the picture.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "GameMath.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SNAKE_CELL_SIZE		20

#define SNAKELOOK_ALIVE		0
#define SNAKELOOK_DEAD		1
#define SNAKELOOK_BLINK		2	//Red, to alternate with SNAKELOOK_DEAD right after it died.

typedef struct _tag_Snake_Cell {
	int iX;
	int iY;
} SNAKECELL;

class SnakeArt {
public:
	SnakeArt(uint uColor, uint uDark);		//From the head to the end.

	//pCells starts with the head. pOldTail is where the end was before the last step, and pGoing the direction like (1, 0).
	//	fPart is how much of the last step it has moved, 0 to 1. fTime only moves the tongue.
	void Draw(Painter *pPainter, const SNAKECELL *pCells, int iLength, const SNAKECELL *pOldTail, const SNAKECELL *pGoing, float fPart,
		float fTime, uint uLook);

	static void DrawApple(Painter *pPainter, const SNAKECELL *pCell, uint uColor);
	static float Middle(int iCell) { return ((float)iCell + 0.5f) * SNAKE_CELL_SIZE; }	//Of a cell, in the picture.

private:
	void DrawHead(Painter *pPainter, const SNAKECELL *pGoing, float fX, float fY, float fTime, bool bDead);

	uint uColor;
	uint uDark;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

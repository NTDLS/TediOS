////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GAME_SNAKEART_CPP_
#define _GAME_SNAKEART_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SnakeArt.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "SnakeArt.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_DEAD			RGB(150, 150, 140)
#define COLOR_TONGUE		RGB(225, 45, 40)

#define BODY_RADIUS			8
#define HEAD_RADIUS			10

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SnakeArt::SnakeArt(uint uColor, uint uDark)
{
	this->uColor = uColor;
	this->uDark = uDark;
}

//A piece of the snake with round ends, straight across or down.
static void DrawLink(Painter *pPainter, float fX1, float fY1, float fX2, float fY2, int iRadius, uint uColor)
{
	const int iX1 = GameMath::Round(GameMath::Min(fX1, fX2));
	const int iY1 = GameMath::Round(GameMath::Min(fY1, fY2));
	const int iX2 = GameMath::Round(GameMath::Max(fX1, fX2));
	const int iY2 = GameMath::Round(GameMath::Max(fY1, fY2));
	pPainter->FillCircle(iX1, iY1, iRadius, uColor);
	pPainter->FillCircle(iX2, iY2, iRadius, uColor);
	if(iX1 == iX2)
	{
		pPainter->FillRect(iX1 - iRadius, iY1, 2 * iRadius + 1, iY2 - iY1 + 1, uColor);
	}
	else{
		pPainter->FillRect(iX1, iY1 - iRadius, iX2 - iX1 + 1, 2 * iRadius + 1, uColor);
	}
}

//From the end to the head, each piece from its cell to the one before it.
void SnakeArt::Draw(Painter *pPainter, const SNAKECELL *pCells, int iLength, const SNAKECELL *pOldTail, const SNAKECELL *pGoing, float fPart,
	float fTime, uint uLook)
{
	fPart = GameMath::Clamp(fPart, 0.0f, 1.0f);
	for(int iCell = iLength - 1; iCell >= 0; iCell--)
	{
		const SNAKECELL *pTo = &pCells[iCell];
		const SNAKECELL *pFrom = (iCell == iLength - 1) ? pOldTail : &pCells[iCell + 1];
		int iStepX = pTo->iX - pFrom->iX;
		int iStepY = pTo->iY - pFrom->iY;
		//Through the edge: the direction is the other way, and the distance one cell.
		const bool bWrapped = GameMath::Abs(iStepX) > 1 || GameMath::Abs(iStepY) > 1;
		if(bWrapped)
		{
			iStepX = (iStepX > 1) ? -1 : (iStepX < -1) ? 1 : 0;
			iStepY = (iStepY > 1) ? -1 : (iStepY < -1) ? 1 : 0;
		}

		//The first piece grows towards the head, the last one shrinks away from where the end was.
		const float fStart = (iCell == iLength - 1) ? fPart : 0.0f;
		const float fEnd = (iCell == 0) ? fPart : 1.0f;
		const uint uColor = (uLook == SNAKELOOK_BLINK) ? COLOR_TONGUE : (uLook == SNAKELOOK_DEAD) ? COLOR_DEAD
			: GameMath::MixColors(this->uColor, this->uDark, (uint)(iCell * 256 / iLength));
		const float fMoveX = (float)(iStepX * SNAKE_CELL_SIZE);
		const float fMoveY = (float)(iStepY * SNAKE_CELL_SIZE);
		const float fFromX = Middle(pFrom->iX);
		const float fFromY = Middle(pFrom->iY);
		DrawLink(pPainter, fFromX + fMoveX * fStart, fFromY + fMoveY * fStart, fFromX + fMoveX * fEnd, fFromY + fMoveY * fEnd,
			BODY_RADIUS, uColor);
		if(bWrapped)
		{
			//The same piece on the other side, where it comes in.
			const float fToX = Middle(pTo->iX) - fMoveX;
			const float fToY = Middle(pTo->iY) - fMoveY;
			DrawLink(pPainter, fToX + fMoveX * fStart, fToY + fMoveY * fStart, fToX + fMoveX * fEnd, fToY + fMoveY * fEnd,
				BODY_RADIUS, uColor);
		}
		if(iCell == 0)
		{
			this->DrawHead(pPainter, pGoing, Middle(pTo->iX) - fMoveX * (1.0f - fPart), Middle(pTo->iY) - fMoveY * (1.0f - fPart), fTime, uLook != SNAKELOOK_ALIVE);
			if(bWrapped)
			{
				this->DrawHead(pPainter, pGoing, fFromX + fMoveX * fPart, fFromY + fMoveY * fPart, fTime, uLook != SNAKELOOK_ALIVE);
			}
		}
	}
}

void SnakeArt::DrawHead(Painter *pPainter, const SNAKECELL *pGoing, float fX, float fY, float fTime, bool bDead)
{
	const int iX = GameMath::Round(fX);
	const int iY = GameMath::Round(fY);

	//A tongue now and then.
	if(!bDead && (int)(fTime * 3.0f) % 5 == 0)
	{
		pPainter->FillRect(iX + pGoing->iX * 13 - (pGoing->iX ? 4 : 1), iY + pGoing->iY * 13 - (pGoing->iY ? 4 : 1), pGoing->iX ? 9 : 2, pGoing->iY ? 9 : 2, COLOR_TONGUE);
	}
	pPainter->FillCircle(iX, iY, HEAD_RADIUS, bDead ? COLOR_DEAD : this->uColor);
	for(int iSide = -1; iSide <= 1; iSide += 2)
	{
		const int iEyeX = iX + pGoing->iX * 3 + pGoing->iY * iSide * 5;
		const int iEyeY = iY + pGoing->iY * 3 + pGoing->iX * iSide * 5;
		if(bDead)
		{
			pPainter->DrawLine(iEyeX - 2, iEyeY - 2, iEyeX + 2, iEyeY + 2, RGB(0, 0, 0));
			pPainter->DrawLine(iEyeX - 2, iEyeY + 2, iEyeX + 2, iEyeY - 2, RGB(0, 0, 0));
		}
		else{
			pPainter->FillCircle(iEyeX, iEyeY, 3, RGB(255, 255, 255));
			pPainter->FillRect(iEyeX + pGoing->iX - 1, iEyeY + pGoing->iY - 1, 3, 3, RGB(0, 0, 0));
		}
	}
}

void SnakeArt::DrawApple(Painter *pPainter, const SNAKECELL *pCell, uint uColor)
{
	const int iX = GameMath::Round(Middle(pCell->iX));
	const int iY = GameMath::Round(Middle(pCell->iY)) + 1;
	pPainter->FillCircle(iX - 2, iY, 6, uColor);
	pPainter->FillCircle(iX + 2, iY, 6, uColor);
	pPainter->FillRect(iX - 5, iY - 4, 3, 2, GameMath::MixColors(uColor, RGB(255, 255, 255), 140));
	pPainter->FillRect(iX, iY - 9, 2, 5, RGB(110, 70, 30));
	pPainter->FillTriangle(iX + 2, iY - 6, iX + 7, iY - 10, iX + 7, iY - 6, RGB(90, 190, 60));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

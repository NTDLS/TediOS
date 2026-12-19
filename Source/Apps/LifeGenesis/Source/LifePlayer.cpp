////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_LIFEPLAYER_CPP_
#define _LIFEGENESIS_LIFEPLAYER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LifePlayer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")

#include "../../../Common/STDLib.H"
#include "LifePlayer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_KEPT	12			//Of the best new cells, and of the best ones to take.

//How many generations each level looks ahead, how many of the best single choices it combines, and how wrong it can be.
static const struct {
	int iGenerations;
	int iKeep;
	int iMistake;
	bool bSeesTurn;
} gLevels[LIFE_LEVELS] = {
	{ 1, 4, 6, false },
	{ 1, 8, 0, false },
	{ 4, MAX_KEPT, 0, true }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The player who decides last has a large advantage, so only the highest level does.
bool LifePlayer::SeesTurn(int iLevel)
{
	return gLevels[iLevel].bSeesTurn;
}

void LifePlayer::Apply(LifeGrid *pGrid, uint uColor, const LIFETURN *pTurn)
{
	if(pTurn->iTakeX >= 0 && pGrid->Cell(pTurn->iTakeX, pTurn->iTakeY) == LIFE_OTHER(uColor))
	{
		pGrid->SetCell(pTurn->iTakeX, pTurn->iTakeY, LIFE_EMPTY);
	}
	if(pTurn->iAddX >= 0 && !pGrid->Cell(pTurn->iAddX, pTurn->iAddY))
	{
		pGrid->SetCell(pTurn->iAddX, pTurn->iAddY, uColor);
	}
}

//How many more cells of its own there are than of the other color, after the turn and some generations. Every generation counts,
//	the first one most, because the other player changes what comes later.
int LifePlayer::Try(const LifeGrid &Grid, uint uColor, int iGenerations, const LIFETURN *pTurn)
{
	LifeGrid After(Grid);
	Apply(&After, uColor, pTurn);
	int iScore = 0;
	for(int iNext = 0; iNext < iGenerations; iNext++)
	{
		After.Next();
		const int iOwn = After.Count(uColor);
		const int iOther = After.Count(LIFE_OTHER(uColor));
		iScore += (iOwn - iOther) * (iGenerations - iNext) * 4;
		if(!iOther || !iOwn)
		{
			return iScore + (iOther ? -10000 : iOwn ? 10000 : 0);
		}
	}
	return iScore;
}

//Keeps the best ones, in their order.
void LifePlayer::Keep(CHOICE *pBest, int *pCount, int iMost, const CHOICE *pNew)
{
	int iAt = *pCount;
	while(iAt > 0 && pBest[iAt - 1].iScore < pNew->iScore)
	{
		iAt--;
	}
	if(iAt >= iMost)
	{
		return;
	}
	*pCount = GameMath::Min(*pCount + 1, iMost);
	for(int iMove = *pCount - 1; iMove > iAt; iMove--)
	{
		pBest[iMove] = pBest[iMove - 1];
	}
	pBest[iAt] = *pNew;
}

//Every cell alone first, then the best ones together.
void LifePlayer::Choose(const LifeGrid &Grid, uint uColor, int iLevel, LIFETURN *pTurn)
{
	const int iGenerations = gLevels[iLevel].iGenerations;
	const int iMost = gLevels[iLevel].iKeep;
	CHOICE Adds[MAX_KEPT];
	CHOICE Takes[MAX_KEPT];
	int iAdds = 0;
	int iTakes = 0;
	for(int iY = 0; iY < Grid.Rows(); iY++)
	{
		for(int iX = 0; iX < Grid.Columns(); iX++)
		{
			const uint uCell = Grid.Cell(iX, iY);
			//A new cell far away from all others dies, and changes nothing.
			const bool bAdd = !uCell && Grid.Neighbors(iX, iY) > 0;
			if(!bAdd && uCell != LIFE_OTHER(uColor))
			{
				continue;
			}
			const LIFETURN Turn = { bAdd ? iX : -1, iY, bAdd ? -1 : iX, iY };
			//Nothing decides between equal ones, so that is random.
			const CHOICE New = { iX, iY, this->Try(Grid, uColor, iGenerations, &Turn) * 4 + this->Dice.Range(0, 3) };
			Keep(bAdd ? Adds : Takes, bAdd ? &iAdds : &iTakes, iMost, &New);
		}
	}

	pTurn->iAddX = pTurn->iAddY = pTurn->iTakeX = pTurn->iTakeY = -1;
	int iBest = 0;
	bool bFirst = true;
	for(int iAdd = 0; iAdd < GameMath::Max(iAdds, 1); iAdd++)
	{
		for(int iTake = 0; iTake < GameMath::Max(iTakes, 1); iTake++)
		{
			LIFETURN Turn = { -1, -1, -1, -1 };
			if(iAdds)
			{
				Turn.iAddX = Adds[iAdd].iX;
				Turn.iAddY = Adds[iAdd].iY;
			}
			if(iTakes)
			{
				Turn.iTakeX = Takes[iTake].iX;
				Turn.iTakeY = Takes[iTake].iY;
			}
			const int iScore = this->Try(Grid, uColor, iGenerations, &Turn) + this->Dice.Range(0, gLevels[iLevel].iMistake * 4);
			if(bFirst || iScore > iBest)
			{
				bFirst = false;
				iBest = iScore;
				*pTurn = Turn;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

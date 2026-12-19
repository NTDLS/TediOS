////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RATTLERRACE_RATTLERGAME_CPP_
#define _RATTLERRACE_RATTLERGAME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RattlerGame.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "RattlerGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define START_LENGTH		5
#define GROW_RED			2
#define GROW_GOLD			4
#define GOLD_PERCENT		20
#define LATE_APPLES			4		//More, each time when the time is over.
#define LATE_SECONDS		30

static const SNAKECELL gDirections[4] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };	//Clockwise.

//How often a computer snake does not go for the next apple.
static const int gWander[RATTLER_SKILLS] = { 45, 30, 15, 5 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RattlerGame::RattlerGame(void)
{
	this->iScore = 0;
	this->SetUp(0, 0, 0);
	this->StartRoom(1, false);
}

void RattlerGame::SetUp(int iSkill, int iSnakes, int iBalls)
{
	this->iSkill = GameMath::Clamp(iSkill, 0, RATTLER_SKILLS - 1);
	this->iSnakes = GameMath::Clamp(iSnakes, 0, RATTLER_MAX_SNAKES - 1);
	this->iBalls = GameMath::Clamp(iBalls, 0, RATTLER_MAX_BALLS);
}

void RattlerGame::StartRoom(int iRoom, bool bAgain)
{
	this->iRoom = iRoom;
	RattlerRooms::Build(iRoom, this->uWalls);
	this->FindReachable();
	if(!bAgain)
	{
		this->iApplesLeft = 8 + iRoom / 3;
	}
	this->bLate = false;
	this->fTime = 40.0f + (float)this->iApplesLeft * 5.0f;
	this->iStep = 0;
	this->iTurns = 0;

	//The player waits in the door at the bottom.
	const SNAKECELL Door = { RATTLER_DOOR_X, RATTLER_ROWS - 1 };
	for(int iSnake = 0; iSnake < RATTLER_MAX_SNAKES; iSnake++)
	{
		this->Racers[iSnake].bAlive = false;
		this->Racers[iSnake].iLength = 0;
	}
	this->Put(&this->Racers[0], Door, START_LENGTH);
	this->iApplesLeft = GameMath::Max(this->iApplesLeft, 1);
	for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN; iApple++)
	{
		this->Food[iApple].uKind = APPLE_NONE;
	}
	for(int iSnake = 1; iSnake <= this->iSnakes; iSnake++)
	{
		this->Put(&this->Racers[iSnake], this->FreeCell(14), START_LENGTH + 2);
	}
	for(int iBall = 0; iBall < this->iBalls; iBall++)
	{
		RATTLERBALL *pBall = &this->Bouncers[iBall];
		pBall->Cell = pBall->Before = this->FreeCell(12);
		pBall->Going.iX = this->Dice.Chance(50) ? 1 : -1;
		pBall->Going.iY = this->Dice.Chance(50) ? 1 : -1;
	}
	this->AddApples();
}

//All of it in one cell. It comes out of there while it moves.
void RattlerGame::Put(RATTLER *pSnake, SNAKECELL Cell, int iLength)
{
	pSnake->bAlive = true;
	pSnake->iLength = 1;
	pSnake->iGrow = iLength - 1;
	pSnake->Cells[0] = pSnake->OldTail = Cell;
	pSnake->Going = gDirections[0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The room.

bool RattlerGame::IsWall(int iX, int iY) const
{
	if(iX < 0 || iY < 0 || iX >= RATTLER_COLUMNS || iY >= RATTLER_ROWS)
	{
		return true;
	}
	return this->uWalls[iY][iX] && !(iX == RATTLER_DOOR_X && iY == 0 && this->IsOpen());
}

//Goes everywhere from the door, so that no apple is behind walls.
void RattlerGame::FindReachable(void)
{
	short iQueue[RATTLER_ROWS * RATTLER_COLUMNS];
	int iFirst = 0;
	int iLast = 1;
	memset(this->uReachable, 0, sizeof(this->uReachable));
	iQueue[0] = (short)((RATTLER_ROWS - 2) * RATTLER_COLUMNS + RATTLER_DOOR_X);
	this->uReachable[RATTLER_ROWS - 2][RATTLER_DOOR_X] = 1;
	while(iFirst < iLast)
	{
		const int iCell = iQueue[iFirst++];
		for(int iTurn = 0; iTurn < 4; iTurn++)
		{
			const int iX = iCell % RATTLER_COLUMNS + gDirections[iTurn].iX;
			const int iY = iCell / RATTLER_COLUMNS + gDirections[iTurn].iY;
			if(!this->uWalls[iY][iX] && !this->uReachable[iY][iX])
			{
				this->uReachable[iY][iX] = 1;
				iQueue[iLast++] = (short)(iY * RATTLER_COLUMNS + iX);
			}
		}
	}
}

//bHeads: also the heads, not only the bodies.
bool RattlerGame::IsSnake(int iX, int iY, bool bHeads) const
{
	for(int iSnake = 0; iSnake <= this->iSnakes; iSnake++)
	{
		const RATTLER *pSnake = &this->Racers[iSnake];
		for(int iCell = bHeads ? 0 : 1; iCell < pSnake->iLength && pSnake->bAlive; iCell++)
		{
			if(pSnake->Cells[iCell].iX == iX && pSnake->Cells[iCell].iY == iY)
			{
				return true;
			}
		}
	}
	return false;
}

//Any empty one that is at least iDistance away from the head of the player. Not a dead end, where a snake cannot turn.
SNAKECELL RattlerGame::FreeCell(int iDistance)
{
	SNAKECELL Cell = { RATTLER_DOOR_X, 2 };
	for(int iTry = 0; iTry < 2000; iTry++)
	{
		SNAKECELL New;
		New.iX = this->Dice.Range(1, RATTLER_COLUMNS - 2);
		New.iY = this->Dice.Range(1, RATTLER_ROWS - 2);
		if(!this->uReachable[New.iY][New.iX] || this->IsSnake(New.iX, New.iY, true))
		{
			continue;
		}
		int iOpen = 0;
		for(int iTurn = 0; iTurn < 4; iTurn++)
		{
			iOpen += this->uWalls[New.iY + gDirections[iTurn].iY][New.iX + gDirections[iTurn].iX] ? 0 : 1;
		}
		bool bTaken = iOpen < 2 || GameMath::Abs(New.iX - this->Racers[0].Cells[0].iX) + GameMath::Abs(New.iY - this->Racers[0].Cells[0].iY) < iDistance;
		for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN; iApple++)
		{
			bTaken = bTaken || (this->Food[iApple].uKind && this->Food[iApple].Cell.iX == New.iX && this->Food[iApple].Cell.iY == New.iY);
		}
		if(!bTaken)
		{
			return New;
		}
	}
	return Cell;
}

//As many as fit, but not more than the player has to eat.
void RattlerGame::AddApples(void)
{
	int iShown = 0;
	for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN; iApple++)
	{
		iShown += this->Food[iApple].uKind ? 1 : 0;
	}
	for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN && iShown < this->iApplesLeft; iApple++)
	{
		RATTLERAPPLE *pApple = &this->Food[iApple];
		if(!pApple->uKind)
		{
			pApple->Cell = this->FreeCell(3);
			pApple->uKind = this->Dice.Chance(GOLD_PERCENT) ? APPLE_GOLD : APPLE_RED;
			iShown++;
		}
	}
}

void RattlerGame::AddTime(float fSeconds)
{
	if(this->IsOpen())
	{
		return; //Everything is eaten, the clock stands.
	}
	this->fTime -= fSeconds;
	if(this->fTime <= 0.0f)
	{
		this->bLate = true;
		this->fTime = LATE_SECONDS;
		this->iApplesLeft += LATE_APPLES;
		this->AddApples();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Moving.

void RattlerGame::Turn(int iX, int iY)
{
	const SNAKECELL *pLast = this->iTurns ? &this->Turns[this->iTurns - 1] : &this->Racers[0].Going;
	if(this->iTurns < 2 && pLast->iX * iX + pLast->iY * iY == 0) //Only to a side.
	{
		this->Turns[this->iTurns].iX = iX;
		this->Turns[this->iTurns].iY = iY;
		this->iTurns++;
	}
}

void RattlerGame::TurnSide(int iSide)
{
	const SNAKECELL *pLast = this->iTurns ? &this->Turns[this->iTurns - 1] : &this->Racers[0].Going;
	this->Turn(-pLast->iY * iSide, pLast->iX * iSide);
}

void RattlerGame::Move(RATTLER *pSnake, SNAKECELL To)
{
	if(pSnake->iGrow && pSnake->iLength < RATTLER_MAX_LENGTH)
	{
		pSnake->iGrow--;
		pSnake->iLength++;
		pSnake->OldTail = pSnake->Cells[pSnake->iLength - 2];
	}
	else{
		pSnake->OldTail = pSnake->Cells[pSnake->iLength - 1];
	}
	for(int iCell = pSnake->iLength - 1; iCell > 0; iCell--)
	{
		pSnake->Cells[iCell] = pSnake->Cells[iCell - 1];
	}
	pSnake->Cells[0] = To;
}

//What is under the head. An apple for the computer costs points, and another one comes for it.
bool RattlerGame::Eat(int iSnake)
{
	RATTLER *pSnake = &this->Racers[iSnake];
	for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN; iApple++)
	{
		RATTLERAPPLE *pApple = &this->Food[iApple];
		if(!pApple->uKind || pApple->Cell.iX != pSnake->Cells[0].iX || pApple->Cell.iY != pSnake->Cells[0].iY)
		{
			continue;
		}
		const bool bGold = pApple->uKind == APPLE_GOLD;
		pApple->uKind = APPLE_NONE;
		pSnake->iGrow += bGold ? GROW_GOLD : GROW_RED;
		if(iSnake)
		{
			this->iScore = GameMath::Max(this->iScore - (bGold ? 5 : 2), 0);
		}
		else{
			this->iScore += bGold ? (this->bLate ? 2 : 5 + this->iSkill + 2 * this->iSnakes) : (this->bLate ? 1 : 1 + this->iSkill);
			this->iApplesLeft--;
		}
		this->AddApples();
		return true;
	}
	return false;
}

//One cell in two steps. They come back from walls, and go over everything else.
void RattlerGame::MoveBalls(void)
{
	for(int iBall = 0; iBall < this->iBalls; iBall++)
	{
		RATTLERBALL *pBall = &this->Bouncers[iBall];
		pBall->Before = pBall->Cell;
		const int iX = pBall->Cell.iX;
		const int iY = pBall->Cell.iY;
		const bool bSide = this->uWalls[iY][iX + pBall->Going.iX] != 0;
		const bool bUp = this->uWalls[iY + pBall->Going.iY][iX] != 0;
		if(bSide || bUp || this->uWalls[iY + pBall->Going.iY][iX + pBall->Going.iX])
		{
			//The corner of a wall turns it back.
			pBall->Going.iX = (bSide || !bUp) ? -pBall->Going.iX : pBall->Going.iX;
			pBall->Going.iY = (bUp || !bSide) ? -pBall->Going.iY : pBall->Going.iY;
		}
		const int iNewX = iX + pBall->Going.iX;
		const int iNewY = iY + pBall->Going.iY;
		if(!this->uWalls[iY][iNewX] && !this->uWalls[iNewY][iX] && !this->uWalls[iNewY][iNewX])
		{
			pBall->Cell.iX = iNewX;
			pBall->Cell.iY = iNewY;
		}
	}
}

uint RattlerGame::Step(void)
{
	RATTLER *pPlayer = &this->Racers[0];
	if(this->iTurns)
	{
		pPlayer->Going = this->Turns[0];
		this->Turns[0] = this->Turns[1];
		this->iTurns--;
	}
	SNAKECELL To = pPlayer->Cells[0];
	To.iX += pPlayer->Going.iX;
	To.iY += pPlayer->Going.iY;
	this->iStep++;
	//The end of its own body moves away in this step, if it does not grow.
	const SNAKECELL *pEnd = &pPlayer->Cells[pPlayer->iLength - 1];
	const bool bEnd = !pPlayer->iGrow && pEnd->iX == To.iX && pEnd->iY == To.iY;
	if(this->IsWall(To.iX, To.iY) || (!bEnd && this->IsSnake(To.iX, To.iY, true)))
	{
		return RATTLER_DIED;
	}
	this->Move(pPlayer, To);
	if(To.iY == 0)
	{
		this->iScore += this->iRoom + (this->bLate ? 0 : 5) + 2 * this->iSnakes + this->iBalls;
		return RATTLER_LEFT;
	}
	this->Eat(0);

	for(int iSnake = 1; iSnake <= this->iSnakes; iSnake++)
	{
		if(this->Racers[iSnake].bAlive)
		{
			this->Steer(&this->Racers[iSnake]);
			this->Eat(iSnake);
		}
	}

	//A ball counts where it was, too: it is between the two cells.
	if(!(this->iStep & 1))
	{
		this->MoveBalls();
	}
	for(int iBall = 0; iBall < this->iBalls; iBall++)
	{
		if(this->Bouncers[iBall].Cell.iX == pPlayer->Cells[0].iX && this->Bouncers[iBall].Cell.iY == pPlayer->Cells[0].iY)
		{
			return RATTLER_DIED;
		}
	}
	return RATTLER_PLAYING;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The snakes of the computer.

//The first step of the shortest way to any apple, around the walls and snakes.
bool RattlerGame::FindApple(const RATTLER *pSnake, SNAKECELL *pGoing)
{
	static short iQueue[RATTLER_ROWS * RATTLER_COLUMNS];
	static byte uFrom[RATTLER_ROWS * RATTLER_COLUMNS];	//The first step + 1, or 255 for what is in the way.
	for(int iY = 0; iY < RATTLER_ROWS; iY++)
	{
		for(int iX = 0; iX < RATTLER_COLUMNS; iX++)
		{
			uFrom[iY * RATTLER_COLUMNS + iX] = this->uWalls[iY][iX] ? 255 : 0;
		}
	}
	for(int iSnake = 0; iSnake <= this->iSnakes; iSnake++)
	{
		for(int iCell = 0; iCell < this->Racers[iSnake].iLength && this->Racers[iSnake].bAlive; iCell++)
		{
			uFrom[this->Racers[iSnake].Cells[iCell].iY * RATTLER_COLUMNS + this->Racers[iSnake].Cells[iCell].iX] = 255;
		}
	}
	int iFirst = 0;
	int iLast = 0;
	iQueue[iLast++] = (short)(pSnake->Cells[0].iY * RATTLER_COLUMNS + pSnake->Cells[0].iX);
	while(iFirst < iLast)
	{
		const int iCell = iQueue[iFirst++];
		for(int iApple = 0; iApple < RATTLER_APPLES_SHOWN; iApple++)
		{
			if(iFirst > 1 && this->Food[iApple].uKind && this->Food[iApple].Cell.iY * RATTLER_COLUMNS + this->Food[iApple].Cell.iX == iCell)
			{
				*pGoing = gDirections[uFrom[iCell] - 1];
				return true;
			}
		}
		for(int iTurn = 0; iTurn < 4; iTurn++)
		{
			const int iNext = iCell + gDirections[iTurn].iY * RATTLER_COLUMNS + gDirections[iTurn].iX;
			if(!uFrom[iNext])
			{
				uFrom[iNext] = (iFirst == 1) ? (byte)(iTurn + 1) : uFrom[iCell];
				iQueue[iLast++] = (short)iNext;
			}
		}
	}
	return false;
}

//To an apple, or straight on until something is in the way. It dies when it cannot go anywhere, and the player gets points.
void RattlerGame::Steer(RATTLER *pSnake)
{
	SNAKECELL Going = pSnake->Going;
	const bool bWander = this->Dice.Chance(gWander[this->iSkill]);
	if(bWander || !this->FindApple(pSnake, &Going))
	{
		Going = pSnake->Going;
	}
	const int iStart = this->Dice.Range(0, 3);
	for(int iTry = 0; iTry <= 4; iTry++)
	{
		//First where it wants to go, then all others.
		const SNAKECELL Way = iTry ? gDirections[(iStart + iTry) & 3] : Going;
		SNAKECELL To = pSnake->Cells[0];
		To.iX += Way.iX;
		To.iY += Way.iY;
		if(!this->uWalls[To.iY][To.iX] && !this->IsSnake(To.iX, To.iY, true))
		{
			pSnake->Going = Way;
			this->Move(pSnake, To);
			return;
		}
	}
	pSnake->bAlive = false;
	this->iScore += this->iRoom;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

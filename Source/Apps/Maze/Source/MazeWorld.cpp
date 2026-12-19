////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_MAZEWORLD_CPP_
#define _MAZE_MAZEWORLD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    True
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "MazeWorld.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PLAYER_SPEED		3.2f	//Cells for each second.
#define PLAYER_RADIUS		0.25f
#define PLAYER_HEALTH		100
#define FIRE_INTERVAL		0.35f
#define START_AMMO			20

#define MONSTER_RADIUS		0.3f
#define MONSTER_WIDTH		0.4f	//So far from the middle, a shot still hits.
#define BITE_DISTANCE		0.8f
#define BITE_INTERVAL		0.9f
#define TAKE_DISTANCE		0.5f
#define DOOR_DISTANCE		1.6f
#define DOOR_SPEED			2.5f
#define EXIT_DISTANCE		0.95f	//To the middle of its cell. Closer than 0.5 + PLAYER_RADIUS is not possible.

//By THING_SLIME and THING_BAT.
static const float gMonsterSpeed[2] = { 1.3f, 2.1f };
static const int gMonsterHealth[2] = { 2, 1 };
static const int gMonsterBite[2] = { 14, 7 };
static const int gMonsterScore[2] = { 50, 30 };

#define SCORE_COIN			10
#define SCORE_LEVEL			200

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MazeWorld::MazeWorld(void)
{
	this->Start(1);
}

void MazeWorld::Start(uint uSeed)
{
	this->uSeed = uSeed;
	this->iLevel = 1;
	this->iHealth = PLAYER_HEALTH;
	this->iAmmo = START_AMMO;
	this->iScore = 0;
	this->CreateLevel();
}

void MazeWorld::NextLevel(void)
{
	this->iLevel++;
	this->CreateLevel();
}

//The level only depends on the seed and its number, not on what the player did before.
void MazeWorld::CreateLevel(void)
{
	this->Dice.SetSeed(this->uSeed * 1000 + this->iLevel);
	this->Walls.Create(13 + 4 * this->iLevel, &this->Dice);
	memset(this->uSeen, 0, sizeof(this->uSeen));

	this->fX = (float)this->Walls.StartX() + 0.5f;
	this->fY = (float)this->Walls.StartY() + 0.5f;
	//Looks into the maze, and not at the wall.
	this->fAngle = (this->Walls.Cell(this->Walls.StartX() + 1, this->Walls.StartY()) == CELL_FREE) ? 0.0f : PI / 2.0f;
	this->fWalked = 0.0f;
	this->fFireWait = 0.0f;
	this->bKey = false;
	this->uState = MAZE_PLAYING;

	this->iDistancesCell = this->Walls.StartY() * MAZE_MAX_SIZE + this->Walls.StartX();
	this->Walls.FindDistances(this->Walls.StartX(), this->Walls.StartY(), this->iDistances);
	const int iSize = this->Walls.Size();
	this->iThings = 0;
	this->Place(THING_KEY, 1, iSize);
	this->Place(THING_SLIME, 2 + this->iLevel, 7);
	this->Place(THING_BAT, 2 * this->iLevel, 9);
	this->Place(THING_COIN, iSize / 2 + 4, 2);
	this->Place(THING_MEDKIT, 1 + this->iLevel / 2, 5);
	this->Place(THING_AMMO, 1 + this->iLevel, 4);
	this->Place(THING_LAMP, iSize / 2, 0);
}

//Puts things on free cells, with at most one on each. iMinDistance is the way from the start.
void MazeWorld::Place(int iType, int iCount, int iMinDistance)
{
	const int iSize = this->Walls.Size();
	for(int iTry = 0; iCount > 0 && iTry < 5000 && this->iThings < MAZE_MAX_THINGS; iTry++)
	{
		const int iX = this->Dice.Range(1, iSize - 2);
		const int iY = this->Dice.Range(1, iSize - 2);
		//After many tries, any distance will do: a level without a key would have no end.
		if(this->Walls.Cell(iX, iY) != CELL_FREE || (iTry < 2500 && this->iDistances[iY * MAZE_MAX_SIZE + iX] < iMinDistance))
		{
			continue;
		}
		bool bTaken = false;
		for(int iThing = 0; iThing < this->iThings && !bTaken; iThing++)
		{
			bTaken = (int)this->Things[iThing].fX == iX && (int)this->Things[iThing].fY == iY;
		}
		if(!bTaken)
		{
			MAZETHING *pThing = &this->Things[this->iThings++];
			memset(pThing, 0, sizeof(*pThing));
			pThing->iType = iType;
			pThing->fX = (float)iX + 0.5f;
			pThing->fY = (float)iY + 0.5f;
			pThing->iHealth = IsMonster(iType) ? gMonsterHealth[iType] : 0;
			iCount--;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One direction after the other: at a wall, the other one still works, and one slides along it.
void MazeWorld::MoveBy(float *pX, float *pY, float fMoveX, float fMoveY, float fRadius)
{
	if(this->Walls.CanStand(*pX + fMoveX, *pY, fRadius))
	{
		*pX += fMoveX;
	}
	if(this->Walls.CanStand(*pX, *pY + fMoveY, fRadius))
	{
		*pY += fMoveY;
	}
}

void MazeWorld::MovePlayer(float fSeconds, const MAZEINPUT *pInput)
{
	this->fAngle = GameMath::WrapAngle(this->fAngle + pInput->fTurn);
	const Vector2 vForward = Vector2::FromAngle(this->fAngle);
	Vector2 vMove = vForward * pInput->fForward + Vector2(-vForward.fY, vForward.fX) * pInput->fRight;
	const float fLength = vMove.Length();
	if(fLength > 1.0f)
	{
		vMove = vMove * (1.0f / fLength); //Not faster in a slanting direction.
	}
	const Vector2 vBefore(this->fX, this->fY);
	this->MoveBy(&this->fX, &this->fY, vMove.fX * PLAYER_SPEED * fSeconds, vMove.fY * PLAYER_SPEED * fSeconds, PLAYER_RADIUS);
	this->fWalked += (Vector2(this->fX, this->fY) - vBefore).Length();

	const int iCell = (int)this->fY * MAZE_MAX_SIZE + (int)this->fX;
	if(iCell != this->iDistancesCell)
	{
		this->iDistancesCell = iCell;
		this->Walls.FindDistances((int)this->fX, (int)this->fY, this->iDistances);
	}
}

//A door opens when the player or a monster that is awake is near, and closes when nobody is.
void MazeWorld::MoveDoors(float fSeconds)
{
	for(int iDoor = 0; iDoor < this->Walls.DoorCount(); iDoor++)
	{
		MAZEDOOR *pDoor = this->Walls.Door(iDoor);
		const Vector2 vDoor((float)pDoor->iX + 0.5f, (float)pDoor->iY + 0.5f);
		bool bNear = (vDoor - Vector2(this->fX, this->fY)).Length() < DOOR_DISTANCE;
		for(int iThing = 0; iThing < this->iThings && !bNear; iThing++)
		{
			const MAZETHING *pThing = &this->Things[iThing];
			bNear = IsMonster(pThing->iType) && pThing->iHealth > 0 && pThing->bAwake
				&& (vDoor - Vector2(pThing->fX, pThing->fY)).Length() < DOOR_DISTANCE;
		}
		pDoor->fOpen = GameMath::Clamp(pDoor->fOpen + (bNear ? DOOR_SPEED : -DOOR_SPEED) * fSeconds, 0.0f, 1.0f);
	}
}

//Sleeps until it sees the player. Then it comes: straight if it can, else through the maze.
void MazeWorld::MoveMonster(MAZETHING *pMonster, float fSeconds)
{
	pMonster->fBite = GameMath::Max(pMonster->fBite - fSeconds, 0.0f);
	pMonster->fHurt = GameMath::Max(pMonster->fHurt - fSeconds, 0.0f);
	const Vector2 vPlayer(this->fX - pMonster->fX, this->fY - pMonster->fY);
	const float fDistance = vPlayer.Length();
	const bool bSees = fDistance < 12.0f && this->Walls.CanSee(pMonster->fX, pMonster->fY, this->fX, this->fY);
	pMonster->bAwake = pMonster->bAwake || bSees;
	if(!pMonster->bAwake || pMonster->fHurt > 0.0f)
	{
		return;
	}
	if(fDistance < BITE_DISTANCE && bSees)
	{
		if(pMonster->fBite <= 0.0f)
		{
			pMonster->fBite = BITE_INTERVAL;
			this->iHealth = GameMath::Max(this->iHealth - gMonsterBite[pMonster->iType], 0);
			this->uEvents |= EVENT_HURT;
		}
		return;
	}

	Vector2 vGoal(this->fX, this->fY);
	const int iX = (int)pMonster->fX;
	const int iY = (int)pMonster->fY;
	if(!bSees)
	{
		//The middle of the next cell on the way.
		const int iHere = this->iDistances[iY * MAZE_MAX_SIZE + iX];
		static const int iStepX[4] = { 1, 0, -1, 0 };
		static const int iStepY[4] = { 0, 1, 0, -1 };
		for(int iSide = 0; iSide < 4; iSide++)
		{
			const int iNext = this->iDistances[(iY + iStepY[iSide]) * MAZE_MAX_SIZE + iX + iStepX[iSide]];
			if(iNext >= 0 && iNext < iHere)
			{
				vGoal = Vector2((float)(iX + iStepX[iSide]) + 0.5f, (float)(iY + iStepY[iSide]) + 0.5f);
				break;
			}
		}
	}
	const Vector2 vStep = (vGoal - Vector2(pMonster->fX, pMonster->fY)).Normalized() * (gMonsterSpeed[pMonster->iType] * fSeconds);
	const float fOldX = pMonster->fX;
	const float fOldY = pMonster->fY;
	this->MoveBy(&pMonster->fX, &pMonster->fY, vStep.fX, vStep.fY, MONSTER_RADIUS);
	if(pMonster->fX == fOldX && pMonster->fY == fOldY)
	{
		//Stuck at a corner: back to the middle of its cell.
		const Vector2 vBack = (Vector2((float)iX + 0.5f, (float)iY + 0.5f) - Vector2(fOldX, fOldY)).Normalized() * vStep.Length();
		this->MoveBy(&pMonster->fX, &pMonster->fY, vBack.fX, vBack.fY, MONSTER_RADIUS);
	}
}

//Hits the nearest monster in the middle of the picture. The noise wakes those that are near.
void MazeWorld::Fire(void)
{
	if(!this->iAmmo)
	{
		this->uEvents |= EVENT_NO_AMMO;
		return;
	}
	this->iAmmo--;
	this->uEvents |= EVENT_SHOT;
	const Vector2 vForward = Vector2::FromAngle(this->fAngle);
	MAZETHING *pHit = NULL;
	float fNearest = 1.0e9f;
	for(int iThing = 0; iThing < this->iThings; iThing++)
	{
		MAZETHING *pThing = &this->Things[iThing];
		if(!IsMonster(pThing->iType) || pThing->iHealth <= 0)
		{
			continue;
		}
		const Vector2 vTo(pThing->fX - this->fX, pThing->fY - this->fY);
		const float fAhead = vTo.Dot(vForward);
		const float fBeside = GameMath::Abs(vTo.fX * vForward.fY - vTo.fY * vForward.fX);
		pThing->bAwake = pThing->bAwake || vTo.Length() < 6.0f;
		if(fAhead > 0.0f && fAhead < fNearest && fBeside < MONSTER_WIDTH && this->Walls.CanSee(this->fX, this->fY, pThing->fX, pThing->fY))
		{
			pHit = pThing;
			fNearest = fAhead;
		}
	}
	if(pHit)
	{
		pHit->fHurt = 0.25f;
		if(--pHit->iHealth == 0)
		{
			this->iScore += gMonsterScore[pHit->iType];
			this->uEvents |= EVENT_KILL;
		}
	}
}

void MazeWorld::Take(MAZETHING *pThing)
{
	switch(pThing->iType)
	{
		case THING_COIN:
			this->iScore += SCORE_COIN;
			this->uEvents |= EVENT_COIN;
			break;
		case THING_KEY:
			this->bKey = true;
			this->uEvents |= EVENT_KEY;
			break;
		case THING_MEDKIT:
			if(this->iHealth >= PLAYER_HEALTH)
			{
				return; //For later.
			}
			this->iHealth = GameMath::Min(this->iHealth + 40, PLAYER_HEALTH);
			this->uEvents |= EVENT_MEDKIT;
			break;
		case THING_AMMO:
			this->iAmmo += 10;
			this->uEvents |= EVENT_AMMO;
			break;
		default:
			return;
	}
	pThing->bGone = true;
}

uint MazeWorld::Update(float fSeconds, const MAZEINPUT *pInput)
{
	this->uEvents = 0;
	if(this->uState != MAZE_PLAYING)
	{
		return 0;
	}
	this->MovePlayer(fSeconds, pInput);
	this->MoveDoors(fSeconds);

	this->fFireWait = GameMath::Max(this->fFireWait - fSeconds, 0.0f);
	if(pInput->bFire && this->fFireWait <= 0.0f)
	{
		this->fFireWait = FIRE_INTERVAL;
		this->Fire();
	}
	for(int iThing = 0; iThing < this->iThings; iThing++)
	{
		MAZETHING *pThing = &this->Things[iThing];
		if(IsMonster(pThing->iType))
		{
			if(pThing->iHealth > 0)
			{
				this->MoveMonster(pThing, fSeconds);
			}
		}
		else if(!pThing->bGone && Vector2(pThing->fX - this->fX, pThing->fY - this->fY).Length() < TAKE_DISTANCE)
		{
			this->Take(pThing);
		}
	}

	if(this->iHealth <= 0)
	{
		this->uState = MAZE_DEAD;
	}
	else if(Vector2((float)this->Walls.ExitX() + 0.5f - this->fX, (float)this->Walls.ExitY() + 0.5f - this->fY).Length() < EXIT_DISTANCE)
	{
		if(this->bKey)
		{
			this->iScore += SCORE_LEVEL;
			this->uState = MAZE_LEVEL_DONE;
		}
		else{
			this->uEvents |= EVENT_LOCKED;
		}
	}
	return this->uEvents;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

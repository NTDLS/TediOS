////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RATTLERRACE_RATTLERVIEW_H_
#define _RATTLERRACE_RATTLERVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RattlerView: the room with everything that moves in it, the keys and the lives.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "../../../Common/Sound/SoundEffect.h"
#include "RattlerGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RATTLER_VIEW_WIDTH		(RATTLER_COLUMNS * SNAKE_CELL_SIZE)
#define RATTLER_VIEW_HEIGHT		(RATTLER_ROWS * SNAKE_CELL_SIZE)

#define RACE_READY				0		//Waits for a key, at the start of a room or a life.
#define RACE_PLAYING			1
#define RACE_PAUSED				2
#define RACE_DYING				3		//A moment, then RACE_READY or RACE_OVER.
#define RACE_OVER				4
#define RACE_WON				5		//After the last room.

class RattlerView : public GameView {
public:
	RattlerView(void);

	void NewGame(int iRoom, int iSkill, int iSnakes, int iBalls);
	void Pause(void);						//And on again.
	void SetRelative(bool bRelative) { this->bRelative = bRelative; }	//The keys left and right turn the snake as it sees it.

	uint State(void) { return this->uState; }	//RACE_*
	RattlerGame *Game(void) { return &this->Rules; }
	int Lives(void) { return this->iLives; }	//Left, with this one.

	EventHandler Changed;					//The score, the time or the state.

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Go(void);
	void DrawRoom(Painter *pPainter);
	void DrawDoor(Painter *pPainter, int iY, bool bOpen);
	void DrawBalls(Painter *pPainter);

	RattlerGame Rules;
	SnakeArt PlayerArt;
	SnakeArt ComputerArt;
	SoundEffect AppleSound;
	SoundEffect DoorSound;
	SoundEffect CrashSound;
	SoundEffect RoomSound;
	uint uState;
	int iLives;
	bool bRelative;
	float fStep;							//How much of the next step has passed, 0 to 1.
	float fTime;
	float fDead;							//Seconds since a life was lost.
	int iShownSeconds;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

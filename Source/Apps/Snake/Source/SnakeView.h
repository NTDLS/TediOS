////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SNAKE_SNAKEVIEW_H_
#define _SNAKE_SNAKEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SnakeView: draws the game 60 times a second. The rules only know whole cells, so the head and the end of the snake are
        drawn on their way from one cell to the next, and it seems to glide.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "../../../Common/Sound/SoundEffect.h"
#include "SnakeGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SNAKE_VIEW_WIDTH	(SNAKE_COLUMNS * SNAKE_CELL_SIZE)
#define SNAKE_VIEW_HEIGHT	(SNAKE_ROWS * SNAKE_CELL_SIZE)

#define SNAKE_READY			0	//Waits for the first key.
#define SNAKE_PLAYING		1
#define SNAKE_PAUSED		2
#define SNAKE_OVER			3

class SnakeView : public GameView {
public:
	SnakeView(void);

	void NewGame(int iSpeed, bool bWalls);	//iSpeed is 0 to 2.
	void Pause(void);						//And on again.
	uint State(void) { return this->uState; }	//SNAKE_*
	int Score(void) { return this->iScore; }
	int Length(void) { return this->Rules.Length(); }

	EventHandler ScoreChanged;
	EventHandler GameOver;

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Turn(int iX, int iY);
	float StepTime(void);
	void DrawBoard(Painter *pPainter);
	void DrawFood(Painter *pPainter);

	SnakeGame Rules;
	SnakeArt Art;
	SoundEffect AppleSound;
	SoundEffect BonusSound;
	SoundEffect CrashSound;
	uint uState;
	int iSpeed;
	int iScore;
	float fStep;							//How much of the next step has passed, 0 to 1.
	float fTime;							//Seconds since the application started, for what moves by itself.
	float fDead;							//Seconds since the end of the game.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_LIFEVIEW_H_
#define _LIFEGENESIS_LIFEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    LifeView: the cells, for the game against the computer and for the generator, which just lets them live.
    In the game, blue is the player. A turn is one new blue cell and one red cell taken away, in any order. Then the computer
        does the same with the colors swapped, and the next generation comes.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "LifePlayer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIFE_VIEW_WIDTH		768
#define LIFE_VIEW_HEIGHT	480
#define LIFE_GAME_CELL		32		//Pixels.
#define LIFE_FREE_CELL		12		//In the generator.

#define LIFE_FREE			0		//The generator.
#define LIFE_PLAYER			1		//The turn of the player.
#define LIFE_COMPUTER		2		//Displays what the computer does.
#define LIFE_GROWING		3		//Displays the next generation.
#define LIFE_WON			4
#define LIFE_LOST			5
#define LIFE_DRAW			6

class LifeView : public GameView {
public:
	LifeView(void);

	void NewGame(int iLevel);
	void EndTurn(void);						//Of the player. Also with less than two changes.
	void Hint(void);						//Displays a good turn.

	void OpenGenerator(void);				//Goes on with the cells of the last time.
	void Clear(void);
	void FillRandom(void);
	void SetPattern(int iPattern);			//0 to PatternCount() - 1.
	static int PatternCount(void);
	static const char *PatternName(int iPattern);
	void SetRunning(bool bRunning);
	bool IsAlive(void) { return this->bRunning; }	//The generator runs.
	void OneStep(void);
	void SetSpeed(int iSpeed) { this->iSpeed = iSpeed; }	//0 to 2.

	uint State(void) { return this->uState; }	//LIFE_*
	int Level(void) { return this->iLevel; }
	int Blue(void) { return this->Grid()->Count(LIFE_BLUE); }
	int Red(void) { return this->Grid()->Count(LIFE_RED); }
	int Generation(void) { return (this->uState == LIFE_FREE) ? this->iFreeGeneration : this->iGeneration; }
	bool HasAdded(void) { return this->Turn.iAddX >= 0; }
	bool HasTaken(void) { return this->Turn.iTakeX >= 0; }

	EventHandler Changed;

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);

private:
	LifeGrid *Grid(void) { return (this->uState == LIFE_FREE) ? &this->Free : &this->Board; }
	int CellSize(void) { return (this->uState == LIFE_FREE) ? LIFE_FREE_CELL : LIFE_GAME_CELL; }
	void ForgetTurn(void);
	void ChooseCell(int iX, int iY);
	void PaintCells(const MOUSEEVENT *pMouse);
	void CheckEnd(void);
	void DrawCell(Painter *pPainter, int iX, int iY, uint uColor, float fSize);
	void DrawMark(Painter *pPainter, int iX, int iY, uint uColor, bool bCross);

	uint uState;
	LifeGrid Board;							//Of the game.
	LifeGrid Before;						//The last generation, to display the change.
	int iLevel;
	int iGeneration;
	LifePlayer Computer;
	LIFETURN Turn;							//Of the player.
	LIFETURN Answer;						//Of the computer.
	LIFETURN Advice;
	float fTime;							//Seconds in this state.

	LifeGrid Free;							//The generator.
	int iFreeGeneration;
	bool bRunning;
	int iSpeed;
	float fNext;
	int iPaintX;							//The last cell that the mouse painted.
	int iPaintY;
	uint uPaint;							//What it paints.
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

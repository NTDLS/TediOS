////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MINESWEEPER_MINESVIEW_H_
#define _MINESWEEPER_MINESVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MinesView: the field on the screen, with the number of mines left, the button with the face and the time above it.
        The left button opens a cell, or everything around a number that has its flags. The right one sets a flag.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "../../../Common/Sound/SoundEffect.h"
#include "Minefield.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MINES_CELL_SIZE		24
#define MINES_MARGIN		8
#define MINES_HEADER		44		//The height of the part above the field.
#define MINES_MAX_TIME		999

class MinesView : public Control {
public:
	MinesView(void);

	void StartGame(int iWidth, int iHeight, int iMines, uint uSeed);
	int NeededWidth(void) { return this->Field.Width() * MINES_CELL_SIZE + 2 * MINES_MARGIN; }
	int NeededHeight(void) { return this->Field.Height() * MINES_CELL_SIZE + MINES_MARGIN + MINES_HEADER; }
	uint State(void) { return this->Field.State(); }
	int Seconds(void);						//How long this game takes, or took.

	EventHandler NewGame;					//The face was clicked.
	EventHandler GameOver;					//Won or lost, see State().

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void OnTick(Component *pSender);
	Rect FaceRect(void);
	Rect CellRect(int iX, int iY);
	bool CellAt(int iX, int iY, int *pCellX, int *pCellY);
	void SetPressed(int iCellX, int iCellY);
	bool LooksPressed(int iX, int iY);
	void Act(int iX, int iY);
	void AfterMove(uint uBefore);
	void InvalidateCells(int iX, int iY);

	void PaintNumber(Painter *pPainter, int iX, int iY, int iValue);
	void PaintFace(Painter *pPainter);
	void PaintCell(Painter *pPainter, int iX, int iY);
	void PaintMine(Painter *pPainter, int iX, int iY);
	void PaintFlag(Painter *pPainter, int iX, int iY);

	Minefield Field;
	SoundEffect OpenSound;
	SoundEffect WonSound;
	SoundEffect LostSound;
	Timer Clock;
	uint uStarted;							//GetTickCount() of the first cell.
	int iSeconds;							//Of the game that is over.

	bool bLeftDown;							//The left button was pressed on the field, and is still down.
	bool bFaceDown;							//The same for the face.
	bool bFaceInside;						//And the mouse is still on it.
	int iPressedX;							//The cell under the mouse while the button is down, -1 for none.
	int iPressedY;
	int iCursorX;							//For the keyboard.
	int iCursorY;
	bool bCursorShown;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

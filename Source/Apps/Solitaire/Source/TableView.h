////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOLITAIRE_TABLEVIEW_H_
#define _SOLITAIRE_TABLEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TableView: the table with the cards. Cards are dragged from pile to pile, a double click puts one on its foundation,
        and a click on the stock turns over the next ones. It finishes the game itself when every card is face up, and
        lets the cards jump off the table after a win.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "Klondike.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CARD_WIDTH			80
#define CARD_HEIGHT			112
#define TABLE_GAP			14		//Between the piles.
#define TABLE_WIDTH			(7 * CARD_WIDTH + 8 * TABLE_GAP)
#define TABLE_HEIGHT		570

class TableView : public GameView {
public:
	TableView(void);

	bool LoadCards(void);					//The pictures. False: ErrorText() of Cards() says why.
	SpriteSheet *Cards(void) { return &this->Pictures; }

	void Deal(uint uSeed, int iDrawCount);
	void Undo(void);
	void Draw(void);						//Like a click on the stock.
	void MoveAllUp(void);					//All cards that fit on the foundations.
	Klondike *Game(void) { return &this->Rules; }
	int Seconds(void);						//Since the first move, until the game was won.

	EventHandler Changed;					//A card was moved.
	EventHandler Won;

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnDoubleClick(void);

private:
	Rect CardRect(int iPile, int iIndex);
	int ColumnStep(int iPile, bool bFaceUp);
	bool CardAt(int iX, int iY, int *pPile, int *pIndex);
	int DropTarget(void);
	void AfterMove(void);
	void DrawPile(Painter *pPainter, int iPile);
	void StartJumping(void);
	bool NextJumper(void);

	Klondike Rules;
	SpriteSheet Pictures;

	bool bStarted;							//The time runs.
	uint uStarted;							//GetTickCount() of the first move.
	int iSeconds;							//Of a game that was won.

	int iDragPile;							//Where the cards that are being dragged come from, -1 for none.
	int iDragIndex;
	int iGrabX;								//The mouse in the first of these cards.
	int iGrabY;
	int iMouseX;
	int iMouseY;

	float fUntilNext;						//Seconds, before the next card while the game finishes itself.
	bool bJumping;							//After a win.
	int iJumpCard;							//-1 before the first one.
	int iJumped[4];							//How many cards of each foundation have jumped.
	int iJumpPile;
	float fJumpX;
	float fJumpY;
	float fJumpSpeedX;						//Pixels for each second.
	float fJumpSpeedY;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

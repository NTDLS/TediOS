////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CARDS_CARDTABLE_H_
#define _CARDS_CARDTABLE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CardTable: the control with the cards of a CardGame. They are dragged from pile to pile, or clicked: first the card, then
        where it goes. It makes the moves that the game makes itself, and lets the cards jump off the table after a win.
    The game says once where each pile is:

            this->Table.SetPlace(PILE_STOCK, 14, 14, FRAME_EMPTY);
            this->Table.SetPlace(PILE_COLUMN, 14, 140, FRAME_EMPTY);
            this->Table.SetColumn(PILE_COLUMN, 556);

    The pictures are in AppData\<game>\Cards.png: spades, hearts, diamonds and clubs from the ace to the king, and then the
        FRAME_* below.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Game/Game.h"
#include "CardGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CARD_WIDTH			80
#define CARD_HEIGHT			112
#define TABLE_GAP			14		//Between the piles.
#define TABLE_STEP			(CARD_WIDTH + TABLE_GAP)	//From one pile to the next.
#define TABLE_WIDTH(iColumns)	((iColumns) * TABLE_STEP + TABLE_GAP)
#define COLOR_TABLE			RGB(20, 110, 60)

//The frames after the 52 cards.
#define FRAME_NONE			-1	//An empty pile can not be seen, and nothing goes on it.
#define FRAME_BACK			52
#define FRAME_EMPTY			53
#define FRAME_FOUNDATION	54	//One for each suit.
#define FRAME_AGAIN			58	//For an empty pile that can be clicked, like to turn the stock over.

class CardTable : public GameView {
public:
	CardTable(CardGame *pRules, int iWidth, int iHeight);

	//The pictures, of this directory in AppData. False: ErrorText() says why.
	bool LoadCards(const char *sGame);
	const char *ErrorText(void) const { return this->Pictures.ErrorText(); }

	void SetPlace(int iPile, int iX, int iY, int iEmptyFrame);
	void SetColumn(int iPile, int iBottom);	//The cards go down, and get closer when they would go below iBottom.
	void SetFan(int iPile) { this->Places[iPile].bFan = true; }	//The last three cards are next to each other.
	void SetGoal(int iPile) { this->Places[iPile].bGoal = true; }	//Its cards jump after a win.

	void Deal(uint uSeed);
	void Undo(void);
	void ClickPile(int iPile);				//Like with the mouse.
	void MoveAllUp(void);					//All cards that fit on the foundations.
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
	typedef struct _tag_Place {
		int iX;
		int iY;
		int iEmptyFrame;
		int iBottom;						//0 when the cards are on top of each other.
		bool bFan;
		bool bGoal;
	} PLACE;

	Rect CardRect(int iPile, int iIndex);
	int ColumnStep(int iPile);
	bool CardAt(int iX, int iY, int *pPile, int *pIndex);
	int DropTarget(void);
	bool TryMove(int iFrom, int iIndex, int iTo);
	void AfterMove(void);
	void DrawPile(Painter *pPainter, int iPile);
	void DrawFrame(Painter *pPainter, int iPile, int iIndex);
	void StartJumping(void);
	bool NextJumper(void);

	CardGame *pRules;
	SpriteSheet Pictures;
	PLACE Places[CARDGAME_MAX_PILES];

	bool bStarted;							//The time runs.
	uint uStarted;							//GetTickCount() of the first move.
	int iSeconds;							//Of a game that was won.

	int iDragPile;							//Where the cards that are being dragged come from, -1 for none.
	int iDragIndex;
	bool bDragged;							//The mouse has moved: it is not a click.
	int iGrabX;								//The mouse in the first of these cards.
	int iGrabY;
	int iMouseX;
	int iMouseY;
	int iChosenPile;						//The card that was clicked, -1 for none.
	int iChosenIndex;

	float fUntilNext;						//Seconds, before the next card that the game moves itself.
	bool bJumping;							//After a win.
	int iJumpCard;							//-1 before the first one.
	int iJumped[CARDGAME_MAX_PILES];		//How many cards of each pile have jumped.
	int iJumpPile;
	float fJumpX;
	float fJumpY;
	float fJumpSpeedX;						//Pixels for each second.
	float fJumpSpeedY;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

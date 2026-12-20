////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_CHESSVIEW_H_
#define _CHESS_CHESSVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ChessView: the board with the pieces, and the moves next to it. A piece is dragged, or clicked and then the square where it
        goes. It lets the computer play, and moves its pieces slowly enough to see.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "ChessEngine.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHESS_SQUARE		64
#define CHESS_BORDER		24
#define CHESS_BOARD			(8 * CHESS_SQUARE)
#define CHESS_PANEL			190
#define CHESS_VIEW_WIDTH	(CHESS_BOARD + 2 * CHESS_BORDER + CHESS_PANEL)
#define CHESS_VIEW_HEIGHT	(CHESS_BOARD + 2 * CHESS_BORDER)

#define SIDE_NONE			1	//For the computer: both sides are played by people.

class ChessView : public GameView {
public:
	ChessView(void);

	bool LoadPieces(void);						//The pictures. False: ErrorText() says why.
	const char *ErrorText(void) const { return this->Pictures.ErrorText(); }

	void NewGame(uint uComputer, int iLevel);	//SIDE_*, the side that the computer plays.
	void SetLevel(int iLevel) { this->iLevel = iLevel; }	//From the next move of the computer on.
	void TakeBack(void);						//Also the answer of the computer.
	void Hint(void);							//Displays a good move.
	void Flip(void);							//Looks at the board from the other side.

	bool IsThinking(void) const { return this->Engine.IsThinking(); }
	uint State(void) const { return this->uState; }		//STATE_*
	uint Side(void) const { return this->Board.Side(); }	//Whose turn it is.
	uint Computer(void) const { return this->uComputer; }
	int Level(void) const { return this->iLevel; }
	bool InCheck(void) const { return this->Board.InCheck(); }
	int Played(void) const { return this->Board.Played(); }

	EventHandler Changed;						//Whose turn it is, or the game is over.

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);

private:
	Rect SquareRect(int iSquare);
	int SquareAt(int iX, int iY);				//-1 outside of the board.
	bool CanPlay(void);							//A person, now.
	void ChooseSquare(int iSquare);
	bool TryMove(int iFrom, int iTo);
	void Play(MOVE uMove, bool bSlide);
	void StartComputer(void);
	void Update(void);
	void DrawPiece(Painter *pPainter, uint uPiece, int iX, int iY);
	void DrawBoard(Painter *pPainter);
	void DrawPanel(Painter *pPainter);
	void DrawPromotion(Painter *pPainter);

	ChessBoard Board;
	ChessEngine Engine;
	SpriteSheet Pictures;
	uint uComputer;
	int iLevel;
	uint uState;
	bool bFlipped;

	MOVE uMoves[CHESS_MAX_MOVES];				//The legal ones, for the side whose turn it is.
	int iMoves;
	int iChosen;								//The square of the piece, -1 for none.
	bool bDragging;
	int iMouseX;
	int iMouseY;
	int iPromoteFrom;							//The player has to choose a piece, -1 if not.
	int iPromoteTo;
	bool bHint;									//The computer thinks for the player.
	MOVE uHint;									//To display.

	MOVE uSliding;								//The move that can be seen, MOVE_NONE if there is none.
	float fSlide;								//0 to 1.

	char sMoves[CHESS_MAX_HISTORY][CHESS_TEXT_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_CHESSENGINE_H_
#define _CHESS_CHESSENGINE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ChessEngine: the computer player. It thinks in a thread of its own, so that the window keeps working:

            this->Engine.Start(this->Board, iLevel);
            ...
            if(this->Engine.IsReady())	//Now and then, like for every frame.
            {
                this->Board.MakeMove(this->Engine.Result());
            }

    It looks at all moves and the answers to them, one move deeper each time, until the time is up (alpha-beta search). What it
        finds about a position is kept in a table, because other moves often lead to the same one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/GameMath.h"
#include "ChessBoard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHESS_LEVELS		4		//0 to 3.
#define ENGINE_MAX_PLY		64

class ChessEngine {
public:
	ChessEngine(void);
	~ChessEngine(void);

	bool Start(const ChessBoard &Board, int iLevel);	//The game is not over. False if there is no memory.
	void Stop(void);						//Forgets about it.
	bool IsThinking(void) const { return this->bThinking; }	//Until the result was taken, or Stop().
	bool IsReady(void);
	MOVE Result(void) const { return this->uBest; }
	int Depth(void) const { return this->iDepth; }	//How many moves it looked ahead.

	void Think(const ChessBoard &Board, int iLevel);	//Without a thread: returns when it is ready.

private:
	//What was found about a position.
	typedef struct _tag_Engine_Entry {
		uint uLock;							//The other half of the key, to see that it is this position.
		MOVE uMove;
		short iScore;
		signed char iDepth;
		byte uBound;						//BOUND_*
	} ENTRY;

	ChessEngine(const ChessEngine &);
	ChessEngine &operator=(const ChessEngine &);

	static int ThreadProc(void *pArgument);
	void Search(void);
	int SearchMoves(int iDepth, int iAlpha, int iBeta, int iPly, bool bNothing);
	int SearchCaptures(int iAlpha, int iBeta, int iPly);
	int Evaluate(void) const;
	void ScoreMoves(int iPly, int iCount, MOVE uFirst);
	MOVE NextMove(int iPly, int iCount, int iIndex);
	bool IsTimeUp(void);

	ChessBoard Board;						//Its own, it moves the pieces on it.
	int iLevel;
	uint uThread;
	bool bThinking;
	volatile bool bStop;
	volatile bool bDone;
	uint uEnd;								//GetTickCount() when the time is up.
	uint uNodes;
	MOVE uBest;
	int iDepth;

	ENTRY *pTable;
	MOVE uMoves[ENGINE_MAX_PLY][CHESS_MAX_MOVES];	//Not on the stack of the thread, which is small.
	int iScores[ENGINE_MAX_PLY][CHESS_MAX_MOVES];
	MOVE uKillers[ENGINE_MAX_PLY][2];		//Moves that were good in other positions at the same depth.
	int iHistory[16][128];					//How often a piece on a square was good.
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

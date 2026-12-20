////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_CHESSBOARD_H_
#define _CHESS_CHESSBOARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ChessBoard: the rules of chess. It knows every legal move, also castling, en passant and promotion, and when a game is
        over. Moves can be taken back, which the computer player uses to look ahead.
    The squares are numbered with 16 for each rank, so that one test finds the edge of the board: SQUARE(0, 0) is a1, and
        SQUARE(7, 7) is h8.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIECE_NONE			0
#define PIECE_PAWN			1
#define PIECE_KNIGHT		2
#define PIECE_BISHOP		3
#define PIECE_ROOK			4
#define PIECE_QUEEN			5
#define PIECE_KING			6
#define PIECE_KIND(uPiece)	((uPiece) & 7)

#define SIDE_WHITE			0
#define SIDE_BLACK			8		//Added to the pieces of black.
#define PIECE_SIDE(uPiece)	((uPiece) & 8)

#define SQUARE(iFile, iRank)	((iRank) * 16 + (iFile))
#define SQUARE_FILE(iSquare)	((iSquare) & 7)
#define SQUARE_RANK(iSquare)	((iSquare) >> 4)
#define IS_SQUARE(iSquare)		(!((iSquare) & 0x88))

//A move in one number.
typedef uint MOVE;
#define MOVE_NONE			0
#define MOVE_FROM(uMove)	((int)((uMove) & 0x7F))
#define MOVE_TO(uMove)		((int)(((uMove) >> 7) & 0x7F))
#define MOVE_PROMOTE(uMove)	(((uMove) >> 14) & 7)	//The new piece, PIECE_NONE if it is not a promotion.
#define MOVE_PASSANT		0x00020000u
#define MOVE_CASTLE			0x00040000u

#define CHESS_MAX_MOVES		220		//In one position. More than 218 are not possible.
#define CHESS_MAX_HISTORY	2048
#define CHESS_TEXT_SIZE		12

#define STATE_PLAYING		0
#define STATE_CHECKMATE		1
#define STATE_STALEMATE		2
#define STATE_FIFTY			3		//50 moves without a pawn or a capture.
#define STATE_REPEATED		4		//The same position for the third time.
#define STATE_MATERIAL		5		//Nobody has enough left to win.

class ChessBoard {
public:
	ChessBoard(void);
	~ChessBoard(void);

	void Reset(void);
	void SetPosition(const char *sText);	//In the usual notation (FEN), like "8/8/8/8/8/8/8/K6k w - - 0 1".

	uint Piece(int iSquare) const { return this->uBoard[iSquare]; }
	uint Side(void) const { return this->uSide; }	//Whose turn it is.
	int King(uint uSide) const { return this->iKings[uSide >> 3]; }
	bool IsAttacked(int iSquare, uint uBySide) const;
	bool InCheck(void) const { return this->IsAttacked(this->King(this->uSide), this->uSide ^ SIDE_BLACK); }

	int LegalMoves(MOVE *pOut);				//Room for CHESS_MAX_MOVES.
	uint State(void);						//STATE_*
	bool HasRepeated(int iTimes) const;		//Was this position there iTimes before?
	bool IsMaterialLow(void) const;
	int HalfMoves(void) const { return this->iHalfMoves; }	//Since a pawn or a capture.

	//For the computer player. These can leave the king in check: MakeMove() is false then, and did nothing.
	int PossibleMoves(MOVE *pOut, bool bCaptures) const;	//bCaptures is for only captures and promotions.
	bool MakeMove(MOVE uMove);
	void MakeNothing(void);					//Only the side changes.
	void TakeBack(void);					//Either of them.
	uint Key(void) const { return this->uKey; }		//Two numbers that are different for nearly every position.
	uint Lock(void) const { return this->uLock; }

	int Played(void) const { return this->iHistory; }
	MOVE PlayedMove(int iIndex) const { return this->pHistory[iIndex].uMove; }
	uint PlayedCapture(int iIndex) const { return this->pHistory[iIndex].uCaptured; }
	void CopyFrom(const ChessBoard &Other);

	void MoveText(MOVE uMove, char *sOut);	//Like "Nxe5+", before it is made. Room for CHESS_TEXT_SIZE.

private:
	typedef struct _tag_Chess_Played {
		MOVE uMove;
		byte uCaptured;
		byte uCastle;
		int iPassant;
		int iHalfMoves;
		uint uKey;
		uint uLock;
	} PLAYED;

	ChessBoard(const ChessBoard &);
	ChessBoard &operator=(const ChessBoard &);

	void Put(int iSquare, uint uPiece);		//Also keeps the key, for PIECE_NONE too.
	void AddPawnMoves(MOVE *pOut, int *pCount, int iFrom, int iTo) const;
	void MixState(void);

	byte uBoard[128];
	uint uSide;
	byte uCastle;							//CASTLE_*, what is still possible.
	int iPassant;							//The square behind a pawn that just moved two, -1 for none.
	int iHalfMoves;
	int iKings[2];
	uint uKey;
	uint uLock;
	PLAYED *pHistory;
	int iHistory;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

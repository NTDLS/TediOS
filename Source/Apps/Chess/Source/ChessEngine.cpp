////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_CHESSENGINE_CPP_
#define _CHESS_CHESSENGINE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ChessEngine.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //It looks at millions of positions.

#include "../../../Common/STDLib.H"
#include "ChessEngine.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCORE_INFINITE		30000
#define SCORE_MATE			29000	//Less one for each move until it.
#define SCORE_NEAR_MATE		28000

#define BOUND_EXACT			1
#define BOUND_LOWER			2		//At least this: the search stopped, because it was too good already.
#define BOUND_UPPER			3

#define TABLE_SIZE			65536	//A power of two.
#define TIME_CHECK			1023	//Nodes between two looks at the clock.

#define ORDER_FIRST			1000000
#define ORDER_CAPTURE		100000
#define ORDER_KILLER		90000

//How good each level is: the moves it looks ahead, the time, and by how much it can be wrong.
static const struct {
	int iDepth;
	uint uTime;						//Milliseconds.
	int iMistake;					//Hundredths of a pawn.
} gLevels[CHESS_LEVELS] = {
	{ 1, 1000, 120 },
	{ 2, 2000, 30 },
	{ 4, 2000, 0 },
	{ ENGINE_MAX_PLY / 2, 4000, 0 }
};

static const int gValues[8] = { 0, 100, 320, 330, 500, 900, 0, 0 };

//What a square is worth for each piece, as white sees the board: the first row is the eighth rank.
static const signed char gPlaces[7][64] = {
	{ 0 },
	{	 0,  0,  0,  0,  0,  0,  0,  0,		//Pawn
		50, 50, 50, 50, 50, 50, 50, 50,
		10, 10, 20, 30, 30, 20, 10, 10,
		 5,  5, 10, 25, 25, 10,  5,  5,
		 0,  0,  0, 20, 20,  0,  0,  0,
		 5, -5,-10,  0,  0,-10, -5,  5,
		 5, 10, 10,-20,-20, 10, 10,  5,
		 0,  0,  0,  0,  0,  0,  0,  0 },
	{	-50,-40,-30,-30,-30,-30,-40,-50,	//Knight
		-40,-20,  0,  0,  0,  0,-20,-40,
		-30,  0, 10, 15, 15, 10,  0,-30,
		-30,  5, 15, 20, 20, 15,  5,-30,
		-30,  0, 15, 20, 20, 15,  0,-30,
		-30,  5, 10, 15, 15, 10,  5,-30,
		-40,-20,  0,  5,  5,  0,-20,-40,
		-50,-40,-30,-30,-30,-30,-40,-50 },
	{	-20,-10,-10,-10,-10,-10,-10,-20,	//Bishop
		-10,  0,  0,  0,  0,  0,  0,-10,
		-10,  0,  5, 10, 10,  5,  0,-10,
		-10,  5,  5, 10, 10,  5,  5,-10,
		-10,  0, 10, 10, 10, 10,  0,-10,
		-10, 10, 10, 10, 10, 10, 10,-10,
		-10,  5,  0,  0,  0,  0,  5,-10,
		-20,-10,-10,-10,-10,-10,-10,-20 },
	{	 0,  0,  0,  0,  0,  0,  0,  0,		//Rook
		 5, 10, 10, 10, 10, 10, 10,  5,
		-5,  0,  0,  0,  0,  0,  0, -5,
		-5,  0,  0,  0,  0,  0,  0, -5,
		-5,  0,  0,  0,  0,  0,  0, -5,
		-5,  0,  0,  0,  0,  0,  0, -5,
		-5,  0,  0,  0,  0,  0,  0, -5,
		 0,  0,  0,  5,  5,  0,  0,  0 },
	{	-20,-10,-10, -5, -5,-10,-10,-20,	//Queen
		-10,  0,  0,  0,  0,  0,  0,-10,
		-10,  0,  5,  5,  5,  5,  0,-10,
		 -5,  0,  5,  5,  5,  5,  0, -5,
		  0,  0,  5,  5,  5,  5,  0, -5,
		-10,  5,  5,  5,  5,  5,  0,-10,
		-10,  0,  5,  0,  0,  0,  0,-10,
		-20,-10,-10, -5, -5,-10,-10,-20 },
	{	-30,-40,-40,-50,-50,-40,-40,-30,	//King, while there are many pieces
		-30,-40,-40,-50,-50,-40,-40,-30,
		-30,-40,-40,-50,-50,-40,-40,-30,
		-30,-40,-40,-50,-50,-40,-40,-30,
		-20,-30,-30,-40,-40,-30,-30,-20,
		-10,-20,-20,-20,-20,-20,-20,-10,
		 20, 20,  0,  0,  0,  0, 20, 20,
		 20, 30, 10,  0,  0, 10, 30, 20 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ChessEngine::ChessEngine(void)
{
	this->iLevel = 0;
	this->uThread = 0;
	this->bThinking = false;
	this->bStop = false;
	this->bDone = false;
	this->uEnd = 0;
	this->uNodes = 0;
	this->uBest = MOVE_NONE;
	this->iDepth = 0;
	this->pTable = new ENTRY[TABLE_SIZE];
}

ChessEngine::~ChessEngine(void)
{
	this->Stop();
	delete [] this->pTable;
}

int ChessEngine::ThreadProc(void *pArgument)
{
	ChessEngine *pEngine = (ChessEngine *)pArgument;
	pEngine->Search();
	pEngine->bDone = true;
	return 0;
}

bool ChessEngine::Start(const ChessBoard &Board, int iLevel)
{
	this->Stop();
	this->Board.CopyFrom(Board);
	this->iLevel = iLevel;
	this->bStop = false;
	this->bDone = false;
	this->bThinking = CreateThread(ThreadProc, this, &this->uThread);
	return this->bThinking;
}

void ChessEngine::Stop(void)
{
	if(this->bThinking)
	{
		this->bStop = true;
		WaitThread(this->uThread, WAIT_FOREVER, NULL);
		this->bThinking = false;
	}
}

//True once, when the result is there.
bool ChessEngine::IsReady(void)
{
	if(!this->bThinking || !this->bDone)
	{
		return false;
	}
	WaitThread(this->uThread, WAIT_FOREVER, NULL);
	this->bThinking = false;
	return true;
}

void ChessEngine::Think(const ChessBoard &Board, int iLevel)
{
	this->Stop();
	this->Board.CopyFrom(Board);
	this->iLevel = iLevel;
	this->bStop = false;
	this->Search();
}

bool ChessEngine::IsTimeUp(void)
{
	if((++this->uNodes & TIME_CHECK) == 0 && (int)(GetTickCount() - this->uEnd) >= 0)
	{
		this->bStop = true;
	}
	return this->bStop;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One move deeper each time. Only a depth that was finished counts, but there is always one.
void ChessEngine::Search(void)
{
	memset(this->pTable, 0, TABLE_SIZE * sizeof(ENTRY));
	memset(this->uKillers, 0, sizeof(this->uKillers));
	memset(this->iHistory, 0, sizeof(this->iHistory));
	this->uNodes = 0;
	this->iDepth = 0;
	this->uEnd = GetTickCount() + gLevels[this->iLevel].uTime;
	const int iMistake = gLevels[this->iLevel].iMistake;

	MOVE *pMoves = this->uMoves[0];
	const int iCount = this->Board.LegalMoves(pMoves);
	this->uBest = iCount ? pMoves[0] : MOVE_NONE;
	if(iCount <= 1)
	{
		return;
	}
	for(int iDepth = 1; iDepth <= gLevels[this->iLevel].iDepth && !this->bStop; iDepth++)
	{
		int iAlpha = -SCORE_INFINITE;
		int iBestIndex = 0;
		for(int iMove = 0; iMove < iCount; iMove++)
		{
			this->Board.MakeMove(pMoves[iMove]);
			int iScore;
			if(iMistake)
			{
				//Every move needs its real score here, because the wrong one can win.
				iScore = -this->SearchMoves(iDepth - 1, -SCORE_INFINITE, SCORE_INFINITE, 1, true) + this->Dice.Range(-iMistake, iMistake);
			}
			else if(iMove == 0)
			{
				iScore = -this->SearchMoves(iDepth - 1, -SCORE_INFINITE, -iAlpha, 1, true);
			}
			else{
				//Is it better than the best one at all? That is quick to find out.
				iScore = -this->SearchMoves(iDepth - 1, -iAlpha - 1, -iAlpha, 1, true);
				if(iScore > iAlpha)
				{
					iScore = -this->SearchMoves(iDepth - 1, -SCORE_INFINITE, -iAlpha, 1, true);
				}
			}
			this->Board.TakeBack();
			if(this->bStop)
			{
				break;
			}
			if(iScore > iAlpha)
			{
				iAlpha = iScore;
				iBestIndex = iMove;
			}
		}
		//The best one comes first at the next depth. It is also right when the time was up, if it was looked at: the first
		//	move is the best one of the last depth.
		const MOVE uMove = pMoves[iBestIndex];
		for(int iMove = iBestIndex; iMove > 0; iMove--)
		{
			pMoves[iMove] = pMoves[iMove - 1];
		}
		pMoves[0] = uMove;
		this->uBest = uMove;
		if(!this->bStop)
		{
			this->iDepth = iDepth;
		}
		if(iAlpha > SCORE_NEAR_MATE)
		{
			break; //It wins. Deeper would not find anything better.
		}
	}
}

//How good the position is for the side whose turn it is, after the best moves of both. The result is only right between iAlpha
//	and iBeta: outside of them it does not matter, because one of the sides has something better already.
int ChessEngine::SearchMoves(int iDepth, int iAlpha, int iBeta, int iPly, bool bNothing)
{
	if(this->IsTimeUp())
	{
		return 0;
	}
	if(this->Board.HasRepeated(1) || this->Board.HalfMoves() >= 100 || this->Board.IsMaterialLow())
	{
		return 0;
	}
	const bool bCheck = this->Board.InCheck();
	iDepth += bCheck ? 1 : 0;
	if(iDepth <= 0 || iPly >= ENGINE_MAX_PLY - 1)
	{
		return this->SearchCaptures(iAlpha, iBeta, iPly);
	}

	ENTRY *pEntry = &this->pTable[this->Board.Key() & (TABLE_SIZE - 1)];
	MOVE uFirst = MOVE_NONE;
	if(pEntry->uLock == this->Board.Lock() && pEntry->uBound)
	{
		uFirst = pEntry->uMove;
		const int iScore = pEntry->iScore;
		if(pEntry->iDepth >= iDepth && GameMath::Abs(iScore) < SCORE_NEAR_MATE && (pEntry->uBound == BOUND_EXACT
			|| (pEntry->uBound == BOUND_LOWER && iScore >= iBeta) || (pEntry->uBound == BOUND_UPPER && iScore <= iAlpha)))
		{
			return iScore;
		}
	}

	//If it is still too good after the other side moves twice, the real moves are too. Not in an endgame, where moving can be
	//	a disadvantage.
	if(bNothing && !bCheck && iDepth >= 3 && iBeta < SCORE_NEAR_MATE && this->Evaluate() >= iBeta)
	{
		int iPieces = 0;
		for(int iSquare = 0; iSquare < 128; iSquare++)
		{
			const uint uPiece = IS_SQUARE(iSquare) ? this->Board.Piece(iSquare) : PIECE_NONE;
			iPieces += (PIECE_KIND(uPiece) >= PIECE_KNIGHT && PIECE_KIND(uPiece) <= PIECE_QUEEN && PIECE_SIDE(uPiece) == this->Board.Side()) ? 1 : 0;
		}
		if(iPieces >= 2)
		{
			this->Board.MakeNothing();
			const int iScore = -this->SearchMoves(iDepth - 3, -iBeta, -iBeta + 1, iPly + 1, false);
			this->Board.TakeBack();
			if(this->bStop)
			{
				return 0;
			}
			if(iScore >= iBeta)
			{
				return iBeta;
			}
		}
	}

	const int iCount = this->Board.PossibleMoves(this->uMoves[iPly], false);
	this->ScoreMoves(iPly, iCount, uFirst);
	const int iOldAlpha = iAlpha;
	MOVE uBestMove = MOVE_NONE;
	int iBest = -SCORE_INFINITE;
	int iTried = 0;
	for(int iIndex = 0; iIndex < iCount; iIndex++)
	{
		const MOVE uMove = this->NextMove(iPly, iCount, iIndex);
		const bool bQuiet = !this->Board.Piece(MOVE_TO(uMove)) && !MOVE_PROMOTE(uMove) && !(uMove & MOVE_PASSANT);
		const uint uPiece = this->Board.Piece(MOVE_FROM(uMove));
		if(!this->Board.MakeMove(uMove))
		{
			continue;
		}
		int iScore;
		if(!iTried)
		{
			iScore = -this->SearchMoves(iDepth - 1, -iBeta, -iAlpha, iPly + 1, true);
		}
		else{
			//The later moves are rarely good: less deep first, and again when one is.
			const int iLess = (iDepth >= 3 && iTried >= 4 && bQuiet && !bCheck && !this->Board.InCheck()) ? 1 : 0;
			iScore = -this->SearchMoves(iDepth - 1 - iLess, -iAlpha - 1, -iAlpha, iPly + 1, true);
			if(iScore > iAlpha && (iLess || iScore < iBeta))
			{
				iScore = -this->SearchMoves(iDepth - 1, -iBeta, -iAlpha, iPly + 1, true);
			}
		}
		this->Board.TakeBack();
		iTried++;
		if(this->bStop)
		{
			return 0;
		}
		if(iScore > iBest)
		{
			iBest = iScore;
			uBestMove = uMove;
		}
		iAlpha = GameMath::Max(iAlpha, iScore);
		if(iAlpha >= iBeta)
		{
			if(bQuiet)
			{
				if(this->uKillers[iPly][0] != uMove)
				{
					this->uKillers[iPly][1] = this->uKillers[iPly][0];
					this->uKillers[iPly][0] = uMove;
				}
				int *pHistory = &this->iHistory[uPiece][MOVE_TO(uMove)];
				*pHistory = GameMath::Min(*pHistory + iDepth * iDepth, ORDER_KILLER - 1000);
			}
			break;
		}
	}
	if(!iTried)
	{
		return bCheck ? -SCORE_MATE + iPly : 0;
	}
	pEntry->uLock = this->Board.Lock();
	pEntry->uMove = uBestMove;
	pEntry->iScore = (short)iBest;
	pEntry->iDepth = (signed char)iDepth;
	pEntry->uBound = (iBest >= iBeta) ? BOUND_LOWER : (iBest > iOldAlpha) ? BOUND_EXACT : BOUND_UPPER;
	return iBest;
}

//Goes on with captures only, until it is quiet. Else it would stop right after it took a pawn with the queen, and not see that
//	she is lost.
int ChessEngine::SearchCaptures(int iAlpha, int iBeta, int iPly)
{
	if(this->IsTimeUp())
	{
		return 0;
	}
	int iBest = this->Evaluate();
	if(iBest >= iBeta || iPly >= ENGINE_MAX_PLY - 1)
	{
		return iBest;
	}
	iAlpha = GameMath::Max(iAlpha, iBest);
	const int iCount = this->Board.PossibleMoves(this->uMoves[iPly], true);
	this->ScoreMoves(iPly, iCount, MOVE_NONE);
	for(int iIndex = 0; iIndex < iCount && iAlpha < iBeta; iIndex++)
	{
		if(!this->Board.MakeMove(this->NextMove(iPly, iCount, iIndex)))
		{
			continue;
		}
		const int iScore = -this->SearchCaptures(-iBeta, -iAlpha, iPly + 1);
		this->Board.TakeBack();
		if(this->bStop)
		{
			return 0;
		}
		iBest = GameMath::Max(iBest, iScore);
		iAlpha = GameMath::Max(iAlpha, iScore);
	}
	return iBest;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The order of the moves: the sooner a good one comes, the more of the others can be left out.

//First the one from the table, then captures (large pieces with small ones), then those that were good before.
void ChessEngine::ScoreMoves(int iPly, int iCount, MOVE uFirst)
{
	for(int iMove = 0; iMove < iCount; iMove++)
	{
		const MOVE uMove = this->uMoves[iPly][iMove];
		const uint uPiece = this->Board.Piece(MOVE_FROM(uMove));
		const uint uTaken = (uMove & MOVE_PASSANT) ? PIECE_PAWN : PIECE_KIND(this->Board.Piece(MOVE_TO(uMove)));
		int iScore;
		if(uMove == uFirst)
		{
			iScore = ORDER_FIRST;
		}
		else if(uTaken || MOVE_PROMOTE(uMove))
		{
			iScore = ORDER_CAPTURE + gValues[uTaken] * 10 + gValues[MOVE_PROMOTE(uMove)] * 10 - (int)PIECE_KIND(uPiece);
		}
		else if(uMove == this->uKillers[iPly][0] || uMove == this->uKillers[iPly][1])
		{
			iScore = ORDER_KILLER;
		}
		else{
			iScore = this->iHistory[uPiece][MOVE_TO(uMove)];
		}
		this->iScores[iPly][iMove] = iScore;
	}
}

//The best one of those that are left. Not all of them are sorted, because the first ones are often enough.
MOVE ChessEngine::NextMove(int iPly, int iCount, int iIndex)
{
	MOVE *pMoves = this->uMoves[iPly];
	int *pScores = this->iScores[iPly];
	int iBest = iIndex;
	for(int iMove = iIndex + 1; iMove < iCount; iMove++)
	{
		if(pScores[iMove] > pScores[iBest])
		{
			iBest = iMove;
		}
	}
	const MOVE uMove = pMoves[iBest];
	const int iScore = pScores[iBest];
	pMoves[iBest] = pMoves[iIndex];
	pScores[iBest] = pScores[iIndex];
	pMoves[iIndex] = uMove;
	pScores[iIndex] = iScore;
	return uMove;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Hundredths of a pawn, for the side whose turn it is: the pieces, where they are, and the pawns.
int ChessEngine::Evaluate(void) const
{
	int iScore[2] = { 0, 0 };
	int iPieces[2] = { 0, 0 };				//The value of all but the pawns and the king.
	int iBishops[2] = { 0, 0 };
	int iPawnFiles[2][10];					//The pawns on each file, with an empty one at both sides.
	int iFarthest[2][10];					//The rank of the one that is closest to its start.
	memset(iPawnFiles, 0, sizeof(iPawnFiles));
	for(int iFile = 0; iFile < 10; iFile++)
	{
		iFarthest[0][iFile] = 7;
		iFarthest[1][iFile] = 0;
	}

	for(int iRank = 0; iRank < 8; iRank++)
	{
		for(int iFile = 0; iFile < 8; iFile++)
		{
			const uint uPiece = this->Board.Piece(SQUARE(iFile, iRank));
			if(!uPiece)
			{
				continue;
			}
			const uint uKind = PIECE_KIND(uPiece);
			const int iSide = (int)(uPiece >> 3);
			iScore[iSide] += gValues[uKind];
			if(uKind == PIECE_PAWN)
			{
				iPawnFiles[iSide][iFile + 1]++;
				iFarthest[iSide][iFile + 1] = iSide ? GameMath::Max(iFarthest[1][iFile + 1], iRank) : GameMath::Min(iFarthest[0][iFile + 1], iRank);
			}
			else{
				iPieces[iSide] += gValues[uKind];
				iBishops[iSide] += (uKind == PIECE_BISHOP) ? 1 : 0;
			}
			if(uKind != PIECE_KING)
			{
				iScore[iSide] += gPlaces[uKind][(iSide ? iRank : 7 - iRank) * 8 + iFile];
			}
		}
	}

	for(int iSide = 0; iSide < 2; iSide++)
	{
		const int iOther = 1 - iSide;
		iScore[iSide] += (iBishops[iSide] >= 2) ? 30 : 0;

		//The king hides while the other side has much left, and then goes to the middle. Alone, he is driven to the edge.
		const int iKing = this->Board.King((uint)(iSide * 8));
		const int iKingFile = SQUARE_FILE(iKing);
		const int iKingRank = SQUARE_RANK(iKing);
		const int iMany = GameMath::Min(iPieces[iOther], 2600);
		const int iFromMiddle = GameMath::Max(GameMath::Abs(2 * iKingFile - 7), GameMath::Abs(2 * iKingRank - 7)); //1 to 7.
		const int iHidden = gPlaces[PIECE_KING][(iSide ? iKingRank : 7 - iKingRank) * 8 + iKingFile];
		iScore[iSide] += (iHidden * iMany + (20 - iFromMiddle * 10) * (2600 - iMany)) / 2600;
		if(iPieces[iSide] - iPieces[iOther] >= 400 && iPieces[iOther] < 400)
		{
			//The kings close to each other: that is needed for a mate.
			const int iOtherKing = this->Board.King((uint)(iOther * 8));
			iScore[iSide] -= 5 * (GameMath::Abs(SQUARE_FILE(iOtherKing) - iKingFile) + GameMath::Abs(SQUARE_RANK(iOtherKing) - iKingRank));
		}

		for(int iFile = 1; iFile <= 8; iFile++)
		{
			const int iPawns = iPawnFiles[iSide][iFile];
			if(!iPawns)
			{
				continue;
			}
			iScore[iSide] -= (iPawns - 1) * 15;
			if(!iPawnFiles[iSide][iFile - 1] && !iPawnFiles[iSide][iFile + 1])
			{
				iScore[iSide] -= 12; //Nothing can protect it.
			}
			//Nothing of the other side is in front of it: it can become a queen.
			const int iRank = iFarthest[iSide][iFile];
			bool bPassed = true;
			for(int iNear = iFile - 1; iNear <= iFile + 1; iNear++)
			{
				bPassed = bPassed && (!iPawnFiles[iOther][iNear] || (iSide ? iFarthest[0][iNear] >= iRank : iFarthest[1][iNear] <= iRank));
			}
			if(bPassed)
			{
				const int iSteps = iSide ? 6 - iRank : iRank - 1;
				iScore[iSide] += 10 + iSteps * iSteps * 4;
			}
		}
	}
	const int iTotal = iScore[0] - iScore[1];
	return this->Board.Side() ? -iTotal : iTotal;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

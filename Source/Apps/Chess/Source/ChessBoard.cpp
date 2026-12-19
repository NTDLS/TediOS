////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_CHESSBOARD_CPP_
#define _CHESS_CHESSBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ChessBoard.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2") //The computer player calls these millions of times.

#include "../../../Common/STDLib.H"
#include "../../../Common/Game/GameMath.h"
#include "ChessBoard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CASTLE_WHITE_SHORT	1
#define CASTLE_WHITE_LONG	2
#define CASTLE_BLACK_SHORT	4
#define CASTLE_BLACK_LONG	8

#define SQUARE_NONE			-1

static const int gKnightSteps[8] = { 33, 31, 18, 14, -33, -31, -18, -14 };
static const int gKingSteps[8] = { 16, -16, 1, -1, 17, 15, -17, -15 };	//The first four are straight, the others diagonal.

//Random numbers for the keys: one for each piece on each square, and for the rest of the position.
static uint gPieceKeys[16][128][2];
static uint gCastleKeys[16][2];
static uint gPassantKeys[8][2];
static uint gSideKeys[2];
static bool gHaveKeys = false;

static void MakeKeys(void)
{
	Random Dice(20240229);
	uint *pTables[4] = { &gPieceKeys[0][0][0], &gCastleKeys[0][0], &gPassantKeys[0][0], gSideKeys };
	const uint uSizes[4] = { sizeof(gPieceKeys), sizeof(gCastleKeys), sizeof(gPassantKeys), sizeof(gSideKeys) };
	for(int iTable = 0; iTable < 4; iTable++)
	{
		for(uint uItem = 0; uItem < uSizes[iTable] / sizeof(uint); uItem++)
		{
			pTables[iTable][uItem] = Dice.Next();
		}
	}
	gHaveKeys = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ChessBoard::ChessBoard(void)
{
	if(!gHaveKeys)
	{
		MakeKeys();
	}
	this->pHistory = new PLAYED[CHESS_MAX_HISTORY];
	this->Reset();
}

ChessBoard::~ChessBoard(void)
{
	delete [] this->pHistory;
}

void ChessBoard::Reset(void)
{
	this->SetPosition("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

void ChessBoard::CopyFrom(const ChessBoard &Other)
{
	memcpy(this->uBoard, Other.uBoard, sizeof(this->uBoard));
	memcpy(this->iKings, Other.iKings, sizeof(this->iKings));
	this->uSide = Other.uSide;
	this->uCastle = Other.uCastle;
	this->iPassant = Other.iPassant;
	this->iHalfMoves = Other.iHalfMoves;
	this->uKey = Other.uKey;
	this->uLock = Other.uLock;
	this->iHistory = Other.iHistory;
	memcpy(this->pHistory, Other.pHistory, Other.iHistory * sizeof(PLAYED));
}

void ChessBoard::Put(int iSquare, uint uPiece)
{
	const uint uWas = this->uBoard[iSquare];
	this->uKey ^= gPieceKeys[uWas][iSquare][0] ^ gPieceKeys[uPiece][iSquare][0];
	this->uLock ^= gPieceKeys[uWas][iSquare][1] ^ gPieceKeys[uPiece][iSquare][1];
	this->uBoard[iSquare] = (byte)uPiece;
	if(PIECE_KIND(uPiece) == PIECE_KING)
	{
		this->iKings[uPiece >> 3] = iSquare;
	}
}

//Puts castling, en passant and the side in the key, or takes them out again.
void ChessBoard::MixState(void)
{
	this->uKey ^= gCastleKeys[this->uCastle][0];
	this->uLock ^= gCastleKeys[this->uCastle][1];
	if(this->iPassant != SQUARE_NONE)
	{
		this->uKey ^= gPassantKeys[SQUARE_FILE(this->iPassant)][0];
		this->uLock ^= gPassantKeys[SQUARE_FILE(this->iPassant)][1];
	}
	if(this->uSide)
	{
		this->uKey ^= gSideKeys[0];
		this->uLock ^= gSideKeys[1];
	}
}

//The text has to be right: there are no messages for mistakes.
void ChessBoard::SetPosition(const char *sText)
{
	static const char sPieces[] = " pnbrqk";
	memset(this->uBoard, 0, sizeof(this->uBoard));
	this->uKey = this->uLock = 0;
	this->iHistory = 0;
	this->iKings[0] = this->iKings[1] = 0;
	int iFile = 0;
	int iRank = 7;
	for(; *sText && *sText != ' '; sText++)
	{
		if(*sText == '/')
		{
			iRank--;
			iFile = 0;
		}
		else if(*sText >= '1' && *sText <= '8')
		{
			iFile += *sText - '0';
		}
		else{
			const bool bBlack = *sText >= 'a';
			const char cPiece = bBlack ? *sText : (char)(*sText + 32);
			for(uint uKind = PIECE_PAWN; uKind <= PIECE_KING; uKind++)
			{
				if(sPieces[uKind] == cPiece && IS_SQUARE(SQUARE(iFile, iRank)))
				{
					this->Put(SQUARE(iFile++, iRank), uKind | (bBlack ? SIDE_BLACK : SIDE_WHITE));
					break;
				}
			}
		}
	}
	while(*sText == ' ')
	{
		sText++;
	}
	this->uSide = (*sText == 'b') ? SIDE_BLACK : SIDE_WHITE;
	sText += *sText ? 1 : 0;
	this->uCastle = 0;
	for(sText += (*sText == ' ') ? 1 : 0; *sText && *sText != ' '; sText++)
	{
		this->uCastle |= (*sText == 'K') ? CASTLE_WHITE_SHORT : (*sText == 'Q') ? CASTLE_WHITE_LONG : (*sText == 'k') ? CASTLE_BLACK_SHORT
			: (*sText == 'q') ? CASTLE_BLACK_LONG : 0;
	}
	sText += *sText ? 1 : 0;
	this->iPassant = SQUARE_NONE;
	if(sText[0] >= 'a' && sText[0] <= 'h' && sText[1])
	{
		this->iPassant = SQUARE(sText[0] - 'a', sText[1] - '1');
		sText++;
	}
	sText += *sText ? 1 : 0;
	this->iHalfMoves = atoi(sText);
	this->MixState();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Attacks and moves.

bool ChessBoard::IsAttacked(int iSquare, uint uBySide) const
{
	//A pawn attacks forward, so look backward for one.
	const int iPawnRow = uBySide ? 16 : -16;
	for(int iSide = -1; iSide <= 1; iSide += 2)
	{
		const int iFrom = iSquare + iPawnRow + iSide;
		if(IS_SQUARE(iFrom) && this->uBoard[iFrom] == (PIECE_PAWN | uBySide))
		{
			return true;
		}
	}
	for(int iStep = 0; iStep < 8; iStep++)
	{
		int iFrom = iSquare + gKnightSteps[iStep];
		if(IS_SQUARE(iFrom) && this->uBoard[iFrom] == (PIECE_KNIGHT | uBySide))
		{
			return true;
		}
		iFrom = iSquare + gKingSteps[iStep];
		if(IS_SQUARE(iFrom) && this->uBoard[iFrom] == (PIECE_KING | uBySide))
		{
			return true;
		}
		while(IS_SQUARE(iFrom) && !this->uBoard[iFrom])
		{
			iFrom += gKingSteps[iStep];
		}
		if(IS_SQUARE(iFrom) && (this->uBoard[iFrom] == (PIECE_QUEEN | uBySide)
			|| this->uBoard[iFrom] == (((iStep < 4) ? PIECE_ROOK : PIECE_BISHOP) | uBySide)))
		{
			return true;
		}
	}
	return false;
}

//One move, or four when the pawn gets to the end.
void ChessBoard::AddPawnMoves(MOVE *pOut, int *pCount, int iFrom, int iTo) const
{
	const MOVE uMove = (uint)(iFrom | (iTo << 7));
	const int iRank = SQUARE_RANK(iTo);
	if(iRank != 0 && iRank != 7)
	{
		pOut[(*pCount)++] = uMove;
		return;
	}
	for(uint uKind = PIECE_QUEEN; uKind >= PIECE_KNIGHT; uKind--)
	{
		pOut[(*pCount)++] = uMove | (uKind << 14);
	}
}

int ChessBoard::PossibleMoves(MOVE *pOut, bool bCaptures) const
{
	int iCount = 0;
	const uint uOther = this->uSide ^ SIDE_BLACK;
	const int iForward = this->uSide ? -16 : 16;
	for(int iFrom = 0; iFrom < 128; iFrom++)
	{
		const uint uPiece = this->uBoard[iFrom];
		if(!IS_SQUARE(iFrom))
		{
			iFrom += 7; //The half of the row that is not on the board.
			continue;
		}
		if(!uPiece || PIECE_SIDE(uPiece) != this->uSide)
		{
			continue;
		}
		const uint uKind = PIECE_KIND(uPiece);
		if(uKind == PIECE_PAWN)
		{
			int iTo = iFrom + iForward;
			const int iRank = SQUARE_RANK(iFrom);
			if(IS_SQUARE(iTo) && !this->uBoard[iTo])
			{
				if(!bCaptures || SQUARE_RANK(iTo) == 0 || SQUARE_RANK(iTo) == 7)
				{
					this->AddPawnMoves(pOut, &iCount, iFrom, iTo);
				}
				if(!bCaptures && iRank == (this->uSide ? 6 : 1) && !this->uBoard[iTo + iForward])
				{
					pOut[iCount++] = (uint)(iFrom | ((iTo + iForward) << 7));
				}
			}
			for(int iSide = -1; iSide <= 1; iSide += 2)
			{
				iTo = iFrom + iForward + iSide;
				if(!IS_SQUARE(iTo))
				{
					continue;
				}
				if(this->uBoard[iTo] && PIECE_SIDE(this->uBoard[iTo]) == uOther)
				{
					this->AddPawnMoves(pOut, &iCount, iFrom, iTo);
				}
				else if(iTo == this->iPassant)
				{
					pOut[iCount++] = (uint)(iFrom | (iTo << 7)) | MOVE_PASSANT;
				}
			}
			continue;
		}

		const int *pSteps = (uKind == PIECE_KNIGHT) ? gKnightSteps : gKingSteps;
		const int iFirst = (uKind == PIECE_BISHOP) ? 4 : 0;
		const int iLast = (uKind == PIECE_ROOK) ? 4 : 8;
		const bool bFar = uKind == PIECE_BISHOP || uKind == PIECE_ROOK || uKind == PIECE_QUEEN;
		for(int iStep = iFirst; iStep < iLast; iStep++)
		{
			for(int iTo = iFrom + pSteps[iStep]; IS_SQUARE(iTo); iTo += pSteps[iStep])
			{
				const uint uThere = this->uBoard[iTo];
				if(uThere ? PIECE_SIDE(uThere) == uOther : !bCaptures)
				{
					pOut[iCount++] = (uint)(iFrom | (iTo << 7));
				}
				if(uThere || !bFar)
				{
					break;
				}
			}
		}
		if(uKind == PIECE_KING && !bCaptures)
		{
			//The squares in between are empty, and the king does not pass an attack. MakeMove() looks at where he ends.
			const byte uShort = this->uSide ? CASTLE_BLACK_SHORT : CASTLE_WHITE_SHORT;
			const byte uLong = this->uSide ? CASTLE_BLACK_LONG : CASTLE_WHITE_LONG;
			if((this->uCastle & uShort) && !this->uBoard[iFrom + 1] && !this->uBoard[iFrom + 2]
				&& !this->IsAttacked(iFrom, uOther) && !this->IsAttacked(iFrom + 1, uOther))
			{
				pOut[iCount++] = (uint)(iFrom | ((iFrom + 2) << 7)) | MOVE_CASTLE;
			}
			if((this->uCastle & uLong) && !this->uBoard[iFrom - 1] && !this->uBoard[iFrom - 2] && !this->uBoard[iFrom - 3]
				&& !this->IsAttacked(iFrom, uOther) && !this->IsAttacked(iFrom - 1, uOther))
			{
				pOut[iCount++] = (uint)(iFrom | ((iFrom - 2) << 7)) | MOVE_CASTLE;
			}
		}
	}
	return iCount;
}

//What is not possible any more after something moved from or to this square: the king or the rook was there.
static byte CastleLost(int iSquare)
{
	switch(iSquare)
	{
		case SQUARE(4, 0): return CASTLE_WHITE_SHORT | CASTLE_WHITE_LONG;
		case SQUARE(7, 0): return CASTLE_WHITE_SHORT;
		case SQUARE(0, 0): return CASTLE_WHITE_LONG;
		case SQUARE(4, 7): return CASTLE_BLACK_SHORT | CASTLE_BLACK_LONG;
		case SQUARE(7, 7): return CASTLE_BLACK_SHORT;
		case SQUARE(0, 7): return CASTLE_BLACK_LONG;
	}
	return 0;
}

bool ChessBoard::MakeMove(MOVE uMove)
{
	if(this->iHistory == CHESS_MAX_HISTORY)
	{
		return false;
	}
	const int iFrom = MOVE_FROM(uMove);
	const int iTo = MOVE_TO(uMove);
	const uint uPiece = this->uBoard[iFrom];
	const int iForward = this->uSide ? -16 : 16;
	PLAYED *pPlayed = &this->pHistory[this->iHistory++];
	pPlayed->uMove = uMove;
	pPlayed->uCaptured = (uMove & MOVE_PASSANT) ? (byte)(PIECE_PAWN | (this->uSide ^ SIDE_BLACK)) : this->uBoard[iTo];
	pPlayed->uCastle = this->uCastle;
	pPlayed->iPassant = this->iPassant;
	pPlayed->iHalfMoves = this->iHalfMoves;
	pPlayed->uKey = this->uKey;
	pPlayed->uLock = this->uLock;

	this->MixState();
	this->Put(iTo, MOVE_PROMOTE(uMove) ? (MOVE_PROMOTE(uMove) | this->uSide) : uPiece);
	this->Put(iFrom, PIECE_NONE);
	if(uMove & MOVE_PASSANT)
	{
		this->Put(iTo - iForward, PIECE_NONE);
	}
	if(uMove & MOVE_CASTLE)
	{
		//The rook goes to the other side of the king.
		const bool bShort = iTo > iFrom;
		this->Put(bShort ? iFrom + 1 : iFrom - 1, PIECE_ROOK | this->uSide);
		this->Put(bShort ? iFrom + 3 : iFrom - 4, PIECE_NONE);
	}
	this->uCastle &= (byte)~(CastleLost(iFrom) | CastleLost(iTo));
	this->iHalfMoves = (PIECE_KIND(uPiece) == PIECE_PAWN || pPlayed->uCaptured) ? 0 : this->iHalfMoves + 1;
	this->iPassant = SQUARE_NONE;
	if(PIECE_KIND(uPiece) == PIECE_PAWN && iTo - iFrom == 2 * iForward)
	{
		//Only when a pawn is there to use it. Else the same position would not count as repeated.
		for(int iSide = -1; iSide <= 1; iSide += 2)
		{
			if(IS_SQUARE(iTo + iSide) && this->uBoard[iTo + iSide] == (PIECE_PAWN | (this->uSide ^ SIDE_BLACK)))
			{
				this->iPassant = iFrom + iForward;
			}
		}
	}
	this->uSide ^= SIDE_BLACK;
	this->MixState();
	if(this->IsAttacked(this->King(this->uSide ^ SIDE_BLACK), this->uSide))
	{
		this->TakeBack();
		return false;
	}
	return true;
}

void ChessBoard::MakeNothing(void)
{
	PLAYED *pPlayed = &this->pHistory[this->iHistory++];
	pPlayed->uMove = MOVE_NONE;
	pPlayed->uCaptured = PIECE_NONE;
	pPlayed->uCastle = this->uCastle;
	pPlayed->iPassant = this->iPassant;
	pPlayed->iHalfMoves = this->iHalfMoves;
	pPlayed->uKey = this->uKey;
	pPlayed->uLock = this->uLock;
	this->MixState();
	this->iPassant = SQUARE_NONE;
	this->iHalfMoves = 0; //Nothing before this counts as a repetition.
	this->uSide ^= SIDE_BLACK;
	this->MixState();
}

void ChessBoard::TakeBack(void)
{
	if(!this->iHistory)
	{
		return;
	}
	const PLAYED *pPlayed = &this->pHistory[--this->iHistory];
	const MOVE uMove = pPlayed->uMove;
	this->uSide ^= SIDE_BLACK;
	if(uMove != MOVE_NONE)
	{
		const int iFrom = MOVE_FROM(uMove);
		const int iTo = MOVE_TO(uMove);
		this->Put(iFrom, MOVE_PROMOTE(uMove) ? (PIECE_PAWN | this->uSide) : this->uBoard[iTo]);
		if(uMove & MOVE_PASSANT)
		{
			this->Put(iTo, PIECE_NONE);
			this->Put(iTo - (this->uSide ? -16 : 16), pPlayed->uCaptured);
		}
		else{
			this->Put(iTo, pPlayed->uCaptured);
		}
		if(uMove & MOVE_CASTLE)
		{
			const bool bShort = iTo > iFrom;
			this->Put(bShort ? iFrom + 1 : iFrom - 1, PIECE_NONE);
			this->Put(bShort ? iFrom + 3 : iFrom - 4, PIECE_ROOK | this->uSide);
		}
	}
	this->uCastle = pPlayed->uCastle;
	this->iPassant = pPlayed->iPassant;
	this->iHalfMoves = pPlayed->iHalfMoves;
	this->uKey = pPlayed->uKey;
	this->uLock = pPlayed->uLock;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ChessBoard::LegalMoves(MOVE *pOut)
{
	const int iPossible = this->PossibleMoves(pOut, false);
	int iCount = 0;
	for(int iMove = 0; iMove < iPossible; iMove++)
	{
		if(this->MakeMove(pOut[iMove]))
		{
			this->TakeBack();
			pOut[iCount++] = pOut[iMove];
		}
	}
	return iCount;
}

//Only positions since the last pawn move or capture can be the same.
bool ChessBoard::HasRepeated(int iTimes) const
{
	const int iFirst = GameMath::Max(this->iHistory - this->iHalfMoves, 0);
	for(int iIndex = this->iHistory - 2; iIndex >= iFirst; iIndex -= 2)
	{
		if(this->pHistory[iIndex].uKey == this->uKey && this->pHistory[iIndex].uLock == this->uLock && --iTimes == 0)
		{
			return true;
		}
	}
	return false;
}

//The kings alone, or with one knight or bishop. Also with bishops that are all on the same color.
bool ChessBoard::IsMaterialLow(void) const
{
	int iKnights = 0;
	int iBishops[2] = { 0, 0 };
	for(int iSquare = 0; iSquare < 128; iSquare++)
	{
		if(!IS_SQUARE(iSquare))
		{
			continue;
		}
		switch(PIECE_KIND(this->uBoard[iSquare]))
		{
			case PIECE_PAWN:
			case PIECE_ROOK:
			case PIECE_QUEEN: return false;
			case PIECE_KNIGHT: iKnights++; break;
			case PIECE_BISHOP: iBishops[(SQUARE_FILE(iSquare) + SQUARE_RANK(iSquare)) & 1]++; break;
		}
	}
	return iKnights ? (iKnights == 1 && !iBishops[0] && !iBishops[1]) : (!iBishops[0] || !iBishops[1]);
}

uint ChessBoard::State(void)
{
	MOVE uMoves[CHESS_MAX_MOVES];
	if(!this->LegalMoves(uMoves))
	{
		return this->InCheck() ? STATE_CHECKMATE : STATE_STALEMATE;
	}
	return this->IsMaterialLow() ? STATE_MATERIAL : (this->iHalfMoves >= 100) ? STATE_FIFTY : this->HasRepeated(2) ? STATE_REPEATED : STATE_PLAYING;
}

void ChessBoard::MoveText(MOVE uMove, char *sOut)
{
	static const char sPieces[] = "  NBRQK";
	const int iFrom = MOVE_FROM(uMove);
	const int iTo = MOVE_TO(uMove);
	const uint uPiece = this->uBoard[iFrom];
	const uint uKind = PIECE_KIND(uPiece);
	MOVE uMoves[CHESS_MAX_MOVES];
	if(uMove & MOVE_CASTLE)
	{
		strcpy(sOut, (iTo > iFrom) ? "O-O" : "O-O-O");
		sOut += strlen(sOut);
	}
	else{
		const bool bCapture = this->uBoard[iTo] || (uMove & MOVE_PASSANT);
		if(uKind == PIECE_PAWN)
		{
			if(bCapture)
			{
				*sOut++ = (char)('a' + SQUARE_FILE(iFrom));
			}
		}
		else{
			*sOut++ = sPieces[uKind];
			//The file or the rank, when another piece of the same kind can go there.
			bool bOther = false;
			bool bSameFile = false;
			bool bSameRank = false;
			const int iCount = this->LegalMoves(uMoves);
			for(int iMove = 0; iMove < iCount; iMove++)
			{
				const int iOther = MOVE_FROM(uMoves[iMove]);
				if(MOVE_TO(uMoves[iMove]) == iTo && iOther != iFrom && this->uBoard[iOther] == uPiece)
				{
					bOther = true;
					bSameFile = bSameFile || SQUARE_FILE(iOther) == SQUARE_FILE(iFrom);
					bSameRank = bSameRank || SQUARE_RANK(iOther) == SQUARE_RANK(iFrom);
				}
			}
			if(bOther && (!bSameFile || bSameRank))
			{
				*sOut++ = (char)('a' + SQUARE_FILE(iFrom));
			}
			if(bSameFile)
			{
				*sOut++ = (char)('1' + SQUARE_RANK(iFrom));
			}
		}
		if(bCapture)
		{
			*sOut++ = 'x';
		}
		*sOut++ = (char)('a' + SQUARE_FILE(iTo));
		*sOut++ = (char)('1' + SQUARE_RANK(iTo));
		if(MOVE_PROMOTE(uMove))
		{
			*sOut++ = '=';
			*sOut++ = sPieces[MOVE_PROMOTE(uMove)];
		}
	}
	if(this->MakeMove(uMove))
	{
		if(this->InCheck())
		{
			*sOut++ = this->LegalMoves(uMoves) ? '+' : '#';
		}
		this->TakeBack();
	}
	*sOut = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

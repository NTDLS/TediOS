////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_CHESSVIEW_CPP_
#define _CHESS_CHESSVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ChessView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "ChessView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_EDGE		RGB(70, 45, 30)
#define COLOR_LIGHT			RGB(238, 216, 180)
#define COLOR_DARK			RGB(176, 128, 88)
#define COLOR_LAST			RGB(235, 215, 70)
#define COLOR_CHOSEN		RGB(90, 170, 90)
#define COLOR_CHECK			RGB(225, 60, 50)
#define COLOR_HINT			RGB(70, 140, 230)
#define COLOR_PANEL			RGB(45, 34, 28)
#define COLOR_WORDS			RGB(238, 226, 208)
#define COLOR_DIM			RGB(160, 140, 120)

#define SLIDE_TIME			0.25f	//Seconds.
#define LIST_TOP			100		//Of the moves in the panel.

static const uint gPromotions[4] = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ChessView::ChessView(void)
{
	this->iLevel = 1;
	this->uHint = MOVE_NONE;
	this->bFlipped = false;
	this->iMouseX = this->iMouseY = 0;
	this->SetResolution(CHESS_VIEW_WIDTH, CHESS_VIEW_HEIGHT);
	this->NewGame(SIDE_BLACK, 1);
}

bool ChessView::LoadPieces(void)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Chess", "Pieces.png", sPath);
	return this->Pictures.Load(sPath, CHESS_SQUARE, CHESS_SQUARE);
}

void ChessView::NewGame(uint uComputer, int iLevel)
{
	this->Engine.Stop();
	this->Board.Reset();
	this->uComputer = uComputer;
	this->iLevel = iLevel;
	this->bFlipped = uComputer == SIDE_WHITE;
	this->uSliding = MOVE_NONE;
	this->fSlide = 1.0f;
	this->bHint = false;
	this->Update();
}

//After every change of the board.
void ChessView::Update(void)
{
	this->iChosen = -1;
	this->iPromoteFrom = this->iPromoteTo = -1;
	this->bDragging = false;
	this->uHint = MOVE_NONE;
	this->iMoves = this->Board.LegalMoves(this->uMoves);
	this->uState = this->Board.State();
	this->Changed.Raise(this);
}

bool ChessView::CanPlay(void)
{
	return this->uState == STATE_PLAYING && this->Board.Side() != this->uComputer && !this->Engine.IsThinking() && this->uSliding == MOVE_NONE;
}

void ChessView::StartComputer(void)
{
	this->Engine.Start(this->Board, this->iLevel);
	this->Changed.Raise(this);
}

void ChessView::Play(MOVE uMove, bool bSlide)
{
	const int iIndex = this->Board.Played();
	if(iIndex >= CHESS_MAX_HISTORY - ENGINE_MAX_PLY * 2)
	{
		return; //The computer needs some room to think. A game this long is a draw anyway.
	}
	this->Board.MoveText(uMove, this->sMoves[iIndex]);
	this->Board.MakeMove(uMove);
	this->uSliding = bSlide ? uMove : MOVE_NONE;
	this->fSlide = 0.0f;
	this->Update();
}

void ChessView::TakeBack(void)
{
	this->Engine.Stop();
	this->bHint = false;
	this->uSliding = MOVE_NONE;
	this->Board.TakeBack();
	if(this->Board.Side() == this->uComputer && this->Board.Played())
	{
		this->Board.TakeBack();
	}
	this->Update();
}

void ChessView::Hint(void)
{
	if(this->CanPlay())
	{
		this->bHint = true;
		this->Engine.Start(this->Board, 2);
		this->Changed.Raise(this);
	}
}

void ChessView::Flip(void)
{
	this->bFlipped = !this->bFlipped;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The mouse.

Rect ChessView::SquareRect(int iSquare)
{
	const int iColumn = this->bFlipped ? 7 - SQUARE_FILE(iSquare) : SQUARE_FILE(iSquare);
	const int iRow = this->bFlipped ? SQUARE_RANK(iSquare) : 7 - SQUARE_RANK(iSquare);
	return Rect(CHESS_BORDER + iColumn * CHESS_SQUARE, CHESS_BORDER + iRow * CHESS_SQUARE, CHESS_SQUARE, CHESS_SQUARE);
}

int ChessView::SquareAt(int iX, int iY)
{
	if(!Rect(CHESS_BORDER, CHESS_BORDER, CHESS_BOARD, CHESS_BOARD).Contains(iX, iY))
	{
		return -1;
	}
	const int iColumn = (iX - CHESS_BORDER) / CHESS_SQUARE;
	const int iRow = (iY - CHESS_BORDER) / CHESS_SQUARE;
	return SQUARE(this->bFlipped ? 7 - iColumn : iColumn, this->bFlipped ? iRow : 7 - iRow);
}

//A pawn that gets to the end asks for the new piece first. False if the rules do not allow it.
bool ChessView::TryMove(int iFrom, int iTo)
{
	for(int iMove = 0; iMove < this->iMoves; iMove++)
	{
		const MOVE uMove = this->uMoves[iMove];
		if(MOVE_FROM(uMove) != iFrom || MOVE_TO(uMove) != iTo)
		{
			continue;
		}
		if(MOVE_PROMOTE(uMove))
		{
			this->iPromoteFrom = iFrom;
			this->iPromoteTo = iTo;
		}
		else{
			this->Play(uMove, !this->bDragging);
		}
		return true;
	}
	return false;
}

void ChessView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseDown(pMouse);
	this->iMouseX = this->ToViewX(pMouse->iX);
	this->iMouseY = this->ToViewY(pMouse->iY);
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || !this->CanPlay())
	{
		return;
	}
	if(this->iPromoteFrom >= 0)
	{
		//One of the four pieces in the middle of the board. Anything else goes back.
		const Rect rFirst(CHESS_BORDER + 2 * CHESS_SQUARE, CHESS_BORDER + 7 * CHESS_SQUARE / 2, 4 * CHESS_SQUARE, CHESS_SQUARE);
		const int iFrom = this->iPromoteFrom;
		const int iTo = this->iPromoteTo;
		this->iPromoteFrom = this->iChosen = -1;
		if(rFirst.Contains(this->iMouseX, this->iMouseY))
		{
			const uint uKind = gPromotions[(this->iMouseX - rFirst.iX) / CHESS_SQUARE];
			this->Play((uint)(iFrom | (iTo << 7)) | (uKind << 14), false);
		}
		return;
	}
	const int iSquare = this->SquareAt(this->iMouseX, this->iMouseY);
	if(iSquare < 0 || (this->iChosen >= 0 && this->TryMove(this->iChosen, iSquare)))
	{
		return;
	}
	const uint uPiece = this->Board.Piece(iSquare);
	const bool bOwn = uPiece && PIECE_SIDE(uPiece) == this->Board.Side();
	this->iChosen = bOwn ? iSquare : -1;
	this->bDragging = bOwn;
}

void ChessView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseMove(pMouse);
	this->iMouseX = this->ToViewX(pMouse->iX);
	this->iMouseY = this->ToViewY(pMouse->iY);
}

//On the same square it was a click: the piece stays chosen for the next one.
void ChessView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseUp(pMouse);
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || !this->bDragging)
	{
		return;
	}
	const int iSquare = this->SquareAt(this->iMouseX, this->iMouseY);
	if(iSquare != this->iChosen && (iSquare < 0 || !this->TryMove(this->iChosen, iSquare)))
	{
		this->iChosen = -1;
	}
	this->bDragging = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The computer starts when its turn comes and the piece of the player has arrived.
void ChessView::OnUpdate(float fSeconds)
{
	if(this->uSliding != MOVE_NONE)
	{
		this->fSlide += fSeconds / SLIDE_TIME;
		if(this->fSlide >= 1.0f)
		{
			this->uSliding = MOVE_NONE;
		}
		return;
	}
	if(this->Engine.IsReady())
	{
		if(this->bHint)
		{
			this->bHint = false;
			this->uHint = this->Engine.Result();
			this->Changed.Raise(this);
		}
		else{
			this->Play(this->Engine.Result(), true);
		}
	}
	else if(this->uState == STATE_PLAYING && this->Board.Side() == this->uComputer && !this->Engine.IsThinking())
	{
		this->StartComputer();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

void ChessView::DrawPiece(Painter *pPainter, uint uPiece, int iX, int iY)
{
	this->Pictures.Draw(pPainter, (int)(PIECE_KIND(uPiece) - 1 + (PIECE_SIDE(uPiece) ? 6 : 0)), iX, iY);
}

void ChessView::DrawBoard(Painter *pPainter)
{
	pPainter->FillRect(0, 0, CHESS_BOARD + 2 * CHESS_BORDER, CHESS_VIEW_HEIGHT, COLOR_EDGE);
	const MOVE uLast = this->Board.Played() ? this->Board.PlayedMove(this->Board.Played() - 1) : MOVE_NONE;
	for(int iSquare = 0; iSquare < 128; iSquare++)
	{
		if(!IS_SQUARE(iSquare))
		{
			continue;
		}
		const Rect rSquare = this->SquareRect(iSquare);
		pPainter->FillRect(rSquare, ((SQUARE_FILE(iSquare) + SQUARE_RANK(iSquare)) & 1) ? COLOR_LIGHT : COLOR_DARK);
		if(uLast != MOVE_NONE && (iSquare == MOVE_FROM(uLast) || iSquare == MOVE_TO(uLast)))
		{
			pPainter->BlendRect(rSquare, COLOR_LAST, 110);
		}
		if(this->uHint != MOVE_NONE && (iSquare == MOVE_FROM(this->uHint) || iSquare == MOVE_TO(this->uHint)))
		{
			pPainter->BlendRect(rSquare, COLOR_HINT, 150);
		}
		if(iSquare == this->iChosen)
		{
			pPainter->BlendRect(rSquare, COLOR_CHOSEN, 150);
		}
		if(PIECE_KIND(this->Board.Piece(iSquare)) == PIECE_KING && PIECE_SIDE(this->Board.Piece(iSquare)) == this->Board.Side() && this->Board.InCheck())
		{
			pPainter->BlendRect(rSquare, COLOR_CHECK, 150);
		}
	}

	//The letters and numbers at the edge.
	for(int iLine = 0; iLine < 8; iLine++)
	{
		const char sFile[2] = { (char)('a' + (this->bFlipped ? 7 - iLine : iLine)), 0 };
		const char sRank[2] = { (char)('1' + (this->bFlipped ? iLine : 7 - iLine)), 0 };
		const int iAt = CHESS_BORDER + iLine * CHESS_SQUARE;
		pPainter->DrawTextAligned(Rect(iAt, CHESS_BORDER + CHESS_BOARD + 3, CHESS_SQUARE, Painter::LineHeight()), sFile, COLOR_WORDS, TEXTALIGN_CENTER);
		pPainter->DrawTextAligned(Rect(0, iAt, CHESS_BORDER, CHESS_SQUARE), sRank, COLOR_WORDS, TEXTALIGN_CENTER);
	}

	for(int iSquare = 0; iSquare < 128; iSquare++)
	{
		const uint uPiece = IS_SQUARE(iSquare) ? this->Board.Piece(iSquare) : PIECE_NONE;
		const bool bMoving = (this->bDragging && iSquare == this->iChosen) || (this->uSliding != MOVE_NONE && iSquare == MOVE_TO(this->uSliding));
		if(uPiece && !bMoving)
		{
			const Rect rSquare = this->SquareRect(iSquare);
			this->DrawPiece(pPainter, uPiece, rSquare.iX, rSquare.iY);
		}
	}

	//Where the chosen piece can go.
	for(int iMove = 0; iMove < this->iMoves && this->iChosen >= 0; iMove++)
	{
		if(MOVE_FROM(this->uMoves[iMove]) == this->iChosen)
		{
			const Rect rSquare = this->SquareRect(MOVE_TO(this->uMoves[iMove]));
			pPainter->FillCircle(rSquare.iX + CHESS_SQUARE / 2, rSquare.iY + CHESS_SQUARE / 2, 8, RGB(50, 90, 50));
			pPainter->FillCircle(rSquare.iX + CHESS_SQUARE / 2, rSquare.iY + CHESS_SQUARE / 2, 6, COLOR_CHOSEN);
		}
	}

	//The piece that moves is over all others.
	if(this->bDragging)
	{
		this->DrawPiece(pPainter, this->Board.Piece(this->iChosen), this->iMouseX - CHESS_SQUARE / 2, this->iMouseY - CHESS_SQUARE / 2);
	}
	else if(this->uSliding != MOVE_NONE)
	{
		const Rect rFrom = this->SquareRect(MOVE_FROM(this->uSliding));
		const Rect rTo = this->SquareRect(MOVE_TO(this->uSliding));
		const float fPart = GameMath::Clamp(this->fSlide, 0.0f, 1.0f);
		this->DrawPiece(pPainter, this->Board.Piece(MOVE_TO(this->uSliding)), GameMath::Round(GameMath::Lerp((float)rFrom.iX, (float)rTo.iX, fPart)),
			GameMath::Round(GameMath::Lerp((float)rFrom.iY, (float)rTo.iY, fPart)));
	}
}

//The pieces that were taken, and the last moves.
void ChessView::DrawPanel(Painter *pPainter)
{
	const int iX = CHESS_BOARD + 2 * CHESS_BORDER;
	pPainter->FillRect(iX, 0, CHESS_PANEL, CHESS_VIEW_HEIGHT, COLOR_PANEL);
	int iTaken[2] = { 0, 0 };
	for(int iMove = 0; iMove < this->Board.Played(); iMove++)
	{
		const uint uPiece = this->Board.PlayedCapture(iMove);
		if(uPiece)
		{
			const int iRow = (int)(uPiece >> 3);
			//Small, and partly over each other: up to 15 of them.
			const Rect rPiece(iX + 8 + iTaken[iRow]++ * 10, 10 + iRow * 36, 32, 32);
			this->Pictures.Draw(pPainter, (int)(PIECE_KIND(uPiece) - 1 + (iRow ? 6 : 0)), rPiece);
		}
	}

	const int iRows = (CHESS_VIEW_HEIGHT - LIST_TOP - 12) / Painter::LineHeight();
	const int iAll = (this->Board.Played() + 1) / 2;
	const int iFirst = GameMath::Max(iAll - iRows, 0);
	char sText[16];
	for(int iRow = iFirst; iRow < iAll; iRow++)
	{
		const int iY = LIST_TOP + (iRow - iFirst) * Painter::LineHeight();
		snprintf(sText, sizeof(sText), "%d.", iRow + 1);
		pPainter->DrawText(iX + 12, iY, sText, COLOR_DIM);
		pPainter->DrawText(iX + 48, iY, this->sMoves[iRow * 2], COLOR_WORDS);
		if(iRow * 2 + 1 < this->Board.Played())
		{
			pPainter->DrawText(iX + 116, iY, this->sMoves[iRow * 2 + 1], COLOR_WORDS);
		}
	}
}

void ChessView::DrawPromotion(Painter *pPainter)
{
	const Rect rBox(CHESS_BORDER + 2 * CHESS_SQUARE, CHESS_BORDER + 7 * CHESS_SQUARE / 2, 4 * CHESS_SQUARE, CHESS_SQUARE);
	pPainter->BlendRect(Rect(CHESS_BORDER, CHESS_BORDER, CHESS_BOARD, CHESS_BOARD), RGB(0, 0, 0), 120);
	pPainter->FillRect(rBox.iX - 4, rBox.iY - 4, rBox.iWidth + 8, rBox.iHeight + 8, COLOR_WORDS);
	for(int iPiece = 0; iPiece < 4; iPiece++)
	{
		pPainter->FillRect(rBox.iX + iPiece * CHESS_SQUARE, rBox.iY, CHESS_SQUARE, CHESS_SQUARE, (iPiece & 1) ? COLOR_LIGHT : COLOR_DARK);
		this->DrawPiece(pPainter, gPromotions[iPiece] | this->Board.Side(), rBox.iX + iPiece * CHESS_SQUARE, rBox.iY);
	}
}

void ChessView::OnRender(Painter *pPainter)
{
	this->DrawBoard(pPainter);
	this->DrawPanel(pPainter);
	if(this->iPromoteFrom >= 0)
	{
		this->DrawPromotion(pPainter);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

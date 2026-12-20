////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_LIFEVIEW_CPP_
#define _LIFEGENESIS_LIFEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LifeView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "LifeView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COLOR_FIELD			RGB(24, 30, 38)
#define COLOR_FIELD_LIGHT	RGB(28, 35, 45)
#define COLOR_BLUE			RGB(80, 150, 255)
#define COLOR_RED			RGB(240, 80, 70)
#define COLOR_MARK			RGB(255, 255, 255)
#define COLOR_ADVICE		RGB(255, 215, 80)

#define ANSWER_TIME			1.1f	//Seconds to display the turn of the computer.
#define GROW_TIME			0.4f
#define START_PERCENT		32		//Of the squares that have a cell at the start.

static const float gWaits[3] = { 0.4f, 0.12f, 0.03f };	//Seconds for a generation of the generator.

//The famous ones. Left half blue, right half red.
static const struct {
	const char *sName;
	const char *sRows[18];
} gPatterns[] = {
	{ "&Gliders", {
		".O.............................O.",
		"..O...........................O..",
		"OOO...........................OOO" } },
	{ "Glider g&un", {
		"........................O...........",
		"......................O.O...........",
		"............OO......OO............OO",
		"...........O...O....OO............OO",
		"OO........O.....O...OO..............",
		"OO........O...O.OO....O.O...........",
		"..........O.....O.......O...........",
		"...........O...O....................",
		"............OO......................" } },
	{ "&Spaceships", {
		".O..O....................O..O.",
		"O............................O",
		"O...O....................O...O",
		"OOOO......................OOOO",
		"",
		"",
		"",
		"",
		"",
		"",
		"",
		"",
		"",
		"",
		".O..O.........................",
		"O.............................",
		"O...O.........................",
		"OOOO.........................." } },
	{ "&Pulsar", {
		"..OOO...OOO..",
		"",
		"O....O.O....O",
		"O....O.O....O",
		"O....O.O....O",
		"..OOO...OOO..",
		"",
		"..OOO...OOO..",
		"O....O.O....O",
		"O....O.O....O",
		"O....O.O....O",
		"",
		"..OOO...OOO.." } },
	{ "&R-pentomino", {
		".OO",
		"OO.",
		".O." } },
	{ "&Acorn", {
		".O.....",
		"...O...",
		"OO..OOO" } },
	{ "Di&ehard", {
		"......O.",
		"OO......",
		".O...OOO" } },
	{ "Pentadecath&lon", {
		"..O....O..",
		"OO.OOOO.OO",
		"..O....O.." } },
	{ "Two &blocks and a line", {
		"OO..............OO",
		"OO..............OO",
		"",
		"....OOOOOOOOOO...." } }
};
#define PATTERN_COUNT	((int)(sizeof(gPatterns) / sizeof(gPatterns[0])))
#define PATTERN_ROWS	18

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LifeView::LifeView(void)
{
	this->iSpeed = 1;
	this->iFreeGeneration = 0;
	this->bRunning = false;
	this->fNext = 0.0f;
	this->iPaintX = this->iPaintY = -1;
	this->uPaint = LIFE_EMPTY;
	this->SetResolution(LIFE_VIEW_WIDTH, LIFE_VIEW_HEIGHT);
	this->NewGame(0);
}

void LifeView::ForgetTurn(void)
{
	static const LIFETURN None = { -1, -1, -1, -1 };
	this->Turn = this->Answer = this->Advice = None;
	this->fTime = 0.0f;
}

//Both colors get the same: the cells of red are those of blue, turned around the middle.
void LifeView::NewGame(int iLevel)
{
	this->iLevel = iLevel;
	this->uState = LIFE_PLAYER;
	this->iGeneration = 1;
	this->bRunning = false;
	this->Board.SetSize(LIFE_VIEW_WIDTH / LIFE_GAME_CELL, LIFE_VIEW_HEIGHT / LIFE_GAME_CELL);
	const int iColumns = this->Board.Columns();
	const int iRows = this->Board.Rows();
	for(int iCell = 0; iCell < iColumns * iRows / 2; iCell++)
	{
		if(this->Dice.Chance(START_PERCENT))
		{
			const int iX = iCell % iColumns;
			const int iY = iCell / iColumns;
			const uint uColor = this->Dice.Chance(50) ? LIFE_BLUE : LIFE_RED;
			this->Board.SetCell(iX, iY, uColor);
			this->Board.SetCell(iColumns - 1 - iX, iRows - 1 - iY, LIFE_OTHER(uColor));
		}
	}
	this->Before = this->Board;
	this->ForgetTurn();
	this->Changed.Raise(this);
}

//A click on an empty square adds a cell there, one on a red cell takes it away. Another click changes it again.
void LifeView::ChooseCell(int iX, int iY)
{
	const uint uCell = this->Board.Cell(iX, iY);
	if(!uCell)
	{
		const bool bSame = this->Turn.iAddX == iX && this->Turn.iAddY == iY;
		this->Turn.iAddX = bSame ? -1 : iX;
		this->Turn.iAddY = bSame ? -1 : iY;
	}
	else if(uCell == LIFE_RED)
	{
		const bool bSame = this->Turn.iTakeX == iX && this->Turn.iTakeY == iY;
		this->Turn.iTakeX = bSame ? -1 : iX;
		this->Turn.iTakeY = bSame ? -1 : iY;
	}
	this->Changed.Raise(this);
}

void LifeView::EndTurn(void)
{
	if(this->uState != LIFE_PLAYER)
	{
		return;
	}
	const LifeGrid Old(this->Board);
	LifePlayer::Apply(&this->Board, LIFE_BLUE, &this->Turn);
	this->Computer.Choose(LifePlayer::SeesTurn(this->iLevel) ? this->Board : Old, LIFE_RED, this->iLevel, &this->Answer);
	this->uState = LIFE_COMPUTER;
	this->fTime = 0.0f;
	this->Changed.Raise(this);
}

void LifeView::Hint(void)
{
	if(this->uState == LIFE_PLAYER)
	{
		this->Computer.Choose(this->Board, LIFE_BLUE, LIFE_LEVELS - 1, &this->Advice);
	}
}

void LifeView::CheckEnd(void)
{
	const int iBlue = this->Blue();
	const int iRed = this->Red();
	this->uState = (iBlue && iRed) ? LIFE_PLAYER : iBlue ? LIFE_WON : iRed ? LIFE_LOST : LIFE_DRAW;
	this->ForgetTurn();
	this->Changed.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The generator.

void LifeView::OpenGenerator(void)
{
	if(this->uState != LIFE_FREE)
	{
		this->uState = LIFE_FREE;
		this->bRunning = false;
		this->Changed.Raise(this);
	}
}

void LifeView::Clear(void)
{
	this->OpenGenerator();
	this->Free.SetSize(LIFE_MAX_COLUMNS, LIFE_MAX_ROWS);
	this->iFreeGeneration = 0;
	this->Changed.Raise(this);
}

void LifeView::FillRandom(void)
{
	this->Clear();
	for(int iCell = 0; iCell < LIFE_MAX_COLUMNS * LIFE_MAX_ROWS; iCell++)
	{
		if(this->Dice.Chance(START_PERCENT))
		{
			this->Free.SetCell(iCell % LIFE_MAX_COLUMNS, iCell / LIFE_MAX_COLUMNS, this->Dice.Chance(50) ? LIFE_BLUE : LIFE_RED);
		}
	}
	this->Changed.Raise(this);
}

int LifeView::PatternCount(void)
{
	return PATTERN_COUNT;
}

const char *LifeView::PatternName(int iPattern)
{
	return gPatterns[iPattern].sName;
}

//In the middle, and it starts right away.
void LifeView::SetPattern(int iPattern)
{
	this->Clear();
	int iWidth = 0;
	int iHeight = 0;
	for(int iRow = 0; iRow < PATTERN_ROWS && gPatterns[iPattern].sRows[iRow]; iRow++)
	{
		iWidth = GameMath::Max(iWidth, (int)strlen(gPatterns[iPattern].sRows[iRow]));
		iHeight = iRow + 1;
	}
	for(int iRow = 0; iRow < iHeight; iRow++)
	{
		const char *sRow = gPatterns[iPattern].sRows[iRow];
		for(int iColumn = 0; sRow[iColumn]; iColumn++)
		{
			if(sRow[iColumn] == 'O')
			{
				this->Free.SetCell((LIFE_MAX_COLUMNS - iWidth) / 2 + iColumn, (LIFE_MAX_ROWS - iHeight) / 2 + iRow,
					(iColumn < iWidth / 2) ? LIFE_BLUE : LIFE_RED);
			}
		}
	}
	this->SetRunning(true);
}

void LifeView::SetRunning(bool bRunning)
{
	this->OpenGenerator();
	this->bRunning = bRunning;
	this->fNext = 0.5f; //Time to see how it starts.
	this->Changed.Raise(this);
}

void LifeView::OneStep(void)
{
	this->OpenGenerator();
	this->Free.Next();
	this->iFreeGeneration++;
	this->Changed.Raise(this);
}

//The left button draws blue cells and the right one red ones. A line that starts on a cell takes them away.
void LifeView::PaintCells(const MOUSEEVENT *pMouse)
{
	const int iPixelX = this->ToViewX(pMouse->iX);
	const int iPixelY = this->ToViewY(pMouse->iY);
	const int iX = iPixelX / LIFE_FREE_CELL;
	const int iY = iPixelY / LIFE_FREE_CELL;
	if(iPixelX < 0 || iPixelY < 0 || iX >= LIFE_MAX_COLUMNS || iY >= LIFE_MAX_ROWS || (iX == this->iPaintX && iY == this->iPaintY))
	{
		return;
	}
	if(pMouse->uChanged)
	{
		const uint uColor = (pMouse->uChanged & MOUSEBUTTON_RIGHT) ? LIFE_RED : LIFE_BLUE;
		this->uPaint = this->Free.Cell(iX, iY) ? LIFE_EMPTY : uColor;
	}
	this->iPaintX = iX;
	this->iPaintY = iY;
	this->Free.SetCell(iX, iY, this->uPaint);
	this->Changed.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void LifeView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseDown(pMouse);
	if(this->uState == LIFE_FREE)
	{
		this->iPaintX = this->iPaintY = -1;
		this->PaintCells(pMouse);
		return;
	}
	const int iPixelX = this->ToViewX(pMouse->iX);
	const int iPixelY = this->ToViewY(pMouse->iY);
	if(this->uState == LIFE_PLAYER && Rect(0, 0, LIFE_VIEW_WIDTH, LIFE_VIEW_HEIGHT).Contains(iPixelX, iPixelY))
	{
		//With two changes the turn is complete: the next click ends it, if it does not change one of them.
		const int iX = iPixelX / LIFE_GAME_CELL;
		const int iY = iPixelY / LIFE_GAME_CELL;
		const bool bChosen = (iX == this->Turn.iAddX && iY == this->Turn.iAddY) || (iX == this->Turn.iTakeX && iY == this->Turn.iTakeY);
		if(this->HasAdded() && this->HasTaken() && !bChosen)
		{
			this->EndTurn();
		}
		else{
			this->ChooseCell(iX, iY);
		}
	}
}

void LifeView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	GameView::OnMouseMove(pMouse);
	if(this->uState == LIFE_FREE && pMouse->uButtons)
	{
		this->PaintCells(pMouse);
	}
}

void LifeView::OnUpdate(float fSeconds)
{
	this->fTime += fSeconds;
	if(this->uState == LIFE_FREE)
	{
		this->fNext -= fSeconds;
		if(this->bRunning && this->fNext <= 0.0f)
		{
			this->fNext = gWaits[this->iSpeed];
			this->OneStep();
		}
	}
	else if(this->uState == LIFE_COMPUTER && this->fTime > ANSWER_TIME)
	{
		LifePlayer::Apply(&this->Board, LIFE_RED, &this->Answer);
		this->Before = this->Board;
		this->Board.Next();
		this->iGeneration++;
		this->uState = LIFE_GROWING;
		this->ForgetTurn();
		this->Changed.Raise(this);
	}
	else if(this->uState == LIFE_GROWING && this->fTime > GROW_TIME)
	{
		this->CheckEnd();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//fSize is 0 to 1, for a cell that grows or goes away.
void LifeView::DrawCell(Painter *pPainter, int iX, int iY, uint uColor, float fSize)
{
	const int iCell = this->CellSize();
	const uint uPaint = (uColor == LIFE_BLUE) ? COLOR_BLUE : COLOR_RED;
	if(iCell < 20)
	{
		pPainter->FillRect(iX * iCell + 1, iY * iCell + 1, iCell - 2, iCell - 2, uPaint);
		return;
	}
	const int iRadius = GameMath::Round((float)(iCell / 2 - 3) * fSize);
	const int iMiddleX = iX * iCell + iCell / 2;
	const int iMiddleY = iY * iCell + iCell / 2;
	if(iRadius > 1)
	{
		pPainter->FillCircle(iMiddleX, iMiddleY, iRadius, GameMath::Shade(uPaint, 170));
		pPainter->FillCircle(iMiddleX, iMiddleY, iRadius - 2, uPaint);
		pPainter->FillCircle(iMiddleX - iRadius / 3, iMiddleY - iRadius / 3, iRadius / 4, GameMath::MixColors(uPaint, RGB(255, 255, 255), 130));
	}
}

//A frame around a square, with a cross for a cell that goes away.
void LifeView::DrawMark(Painter *pPainter, int iX, int iY, uint uColor, bool bCross)
{
	if(iX < 0)
	{
		return;
	}
	const int iLeft = iX * LIFE_GAME_CELL;
	const int iTop = iY * LIFE_GAME_CELL;
	pPainter->DrawRect(iLeft, iTop, LIFE_GAME_CELL, LIFE_GAME_CELL, uColor);
	pPainter->DrawRect(iLeft + 1, iTop + 1, LIFE_GAME_CELL - 2, LIFE_GAME_CELL - 2, uColor);
	for(int iLine = -1; iLine <= 1 && bCross; iLine++)
	{
		pPainter->DrawLine(iLeft + 7 + iLine, iTop + 7, iLeft + LIFE_GAME_CELL - 8 + iLine, iTop + LIFE_GAME_CELL - 8, uColor);
		pPainter->DrawLine(iLeft + 7 + iLine, iTop + LIFE_GAME_CELL - 8, iLeft + LIFE_GAME_CELL - 8 + iLine, iTop + 7, uColor);
	}
}

void LifeView::OnRender(Painter *pPainter)
{
	const LifeGrid *pGrid = this->Grid();
	const int iCell = this->CellSize();
	const float fPart = GameMath::Clamp(this->fTime / GROW_TIME, 0.0f, 1.0f);
	for(int iY = 0; iY < pGrid->Rows(); iY++)
	{
		for(int iX = 0; iX < pGrid->Columns(); iX++)
		{
			pPainter->FillRect(iX * iCell, iY * iCell, iCell, iCell, ((iX + iY) & 1) ? COLOR_FIELD_LIGHT : COLOR_FIELD);
			const uint uNow = pGrid->Cell(iX, iY);
			const uint uWas = (this->uState == LIFE_GROWING) ? this->Before.Cell(iX, iY) : uNow;
			if(uNow || uWas)
			{
				this->DrawCell(pPainter, iX, iY, uNow ? uNow : uWas, (uNow && uWas) ? 1.0f : uNow ? fPart : 1.0f - fPart);
			}
		}
	}
	if(this->uState == LIFE_PLAYER)
	{
		if(this->HasAdded())
		{
			this->DrawCell(pPainter, this->Turn.iAddX, this->Turn.iAddY, LIFE_BLUE, 1.0f);
		}
		this->DrawMark(pPainter, this->Advice.iAddX, this->Advice.iAddY, COLOR_ADVICE, false);
		this->DrawMark(pPainter, this->Advice.iTakeX, this->Advice.iTakeY, COLOR_ADVICE, true);
		this->DrawMark(pPainter, this->Turn.iAddX, this->Turn.iAddY, COLOR_MARK, false);
		this->DrawMark(pPainter, this->Turn.iTakeX, this->Turn.iTakeY, COLOR_MARK, true);
	}
	else if(this->uState == LIFE_COMPUTER)
	{
		if(this->Answer.iAddX >= 0)
		{
			this->DrawCell(pPainter, this->Answer.iAddX, this->Answer.iAddY, LIFE_RED, GameMath::Clamp(this->fTime / GROW_TIME, 0.0f, 1.0f));
		}
		this->DrawMark(pPainter, this->Answer.iAddX, this->Answer.iAddY, COLOR_MARK, false);
		this->DrawMark(pPainter, this->Answer.iTakeX, this->Answer.iTakeY, COLOR_MARK, true);
	}
	else if(this->uState >= LIFE_WON)
	{
		this->DrawMessage(pPainter, (this->uState == LIFE_WON) ? "You won!" : (this->uState == LIFE_LOST) ? "Red won" : "A draw",
			(this->uState == LIFE_WON) ? "No red cell is left - F2 starts a new game" : (this->uState == LIFE_LOST) ? "No blue cell is left - F2 starts a new game"
			: "No cell is left - F2 starts a new game");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

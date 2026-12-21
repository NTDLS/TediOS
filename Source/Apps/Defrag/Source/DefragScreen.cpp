////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DEFRAGSCREEN_CPP_
#define _DEFRAGSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Application/API.h"

#include "DefragScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAP_LEFT		2
#define MAP_TOP			2
#define PANEL_HEIGHT	6
#define PANEL_TOP		(this->uHeight - PANEL_HEIGHT - 1)
#define PANEL_WIDTH		38
#define LEGEND_LEFT		(this->uWidth - PANEL_WIDTH - 1)
#define BAR_WIDTH		(PANEL_WIDTH - 4)

#define DRAW_TIME		60		//Milliseconds between two pictures. Drawing takes longer than moving.

//What a cell of the map displays. The letters are drawn as they are.
#define CELL_USED		1
#define CELL_FINISHED	2
#define CELL_UNUSED		3
#define CELL_READING	'r'
#define CELL_WRITING	'W'
#define CELL_BAD		'B'
#define CELL_UNMOVABLE	'X'

//Characters of code page 437.
#define CHAR_USED		254		//A small square.
#define CHAR_UNUSED		176

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *sMethods[] = { "Full Optimization", "Unfragment Files Only" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DefragScreen::DefragScreen(DiskChecker *pChecker, Optimizer *pOptimizer) : Runner(pChecker, pOptimizer, this)
{
	this->pChecker = pChecker;
	this->pOptimizer = pOptimizer;
	this->uMethod = METHOD_FULL;
	this->uColumns = this->uWidth - MAP_LEFT * 2;
	this->uRows = PANEL_TOP - MAP_TOP - 1;
	this->uBlocksPerCell = 1;
	this->pCells = (uchar *)malloc(this->uColumns * this->uRows);
	this->pUsed = (uint *)malloc(this->uColumns * this->uRows * sizeof(uint));
	this->pBad = (bool *)malloc(this->uColumns * this->uRows * sizeof(bool));
	this->uCountedStarts = 0;
	this->uCountedSize = 0;
	this->bStarted = false;
	this->bDone = false;
	this->uStartTime = 0;
	this->uDrawTime = 0;
}

DefragScreen::~DefragScreen(void)
{
	free(this->pCells);
	free(this->pUsed);
	free(this->pBad);
}

const char *DefragScreen::ErrorText(void)
{
	return this->Runner.ErrorText();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DefragScreen::Run(uint uMethod)
{
	if(!this->pCells || !this->pUsed || !this->pBad)
	{
		return RUN_FAILED;
	}
	Console::HideCursor();
	this->uMethod = uMethod;
	this->DrawAll();
	uint uResult = this->Runner.Check(uMethod);
	if(uResult == RUN_DONE)
	{
		uResult = this->Optimize();
	}
	else if(uResult == RUN_PROBLEMS)
	{
		this->ClearButtons();
		this->AddButton("OK");
		this->ShowBox("Problems", "There are problems on this disk, and moving files could make them worse.",
			"Start ScanDisk to repair them, and then Defrag again.", true);
	}

	Keyboard::KillCommand(false); //Or the shell would see it too.
	Console::ShowCursor();
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Asks what to do, and does it.
uint DefragScreen::Optimize(void)
{
	while(true)
	{
		this->DrawAll();
		const uint uButton = this->AskStart();
		if(uButton == 'O')
		{
			break;
		}
		if(uButton != 'C')
		{
			return RUN_STOPPED;
		}
		this->AskMethod();
	}

	this->bStarted = true;
	this->uStartTime = GetTickCount();
	this->DrawAll();
	const uint uResult = this->Runner.Run(this->uMethod);
	this->bDone = (uResult == RUN_DONE);
	this->DrawAll();
	this->ShowEnd(uResult);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Says how the disk is, and what to do about it. Returns the first letter of the button, or 0 to leave.
uint DefragScreen::AskStart(void)
{
	ANALYSIS Now;
	this->pOptimizer->Analyze(&Now);

	char sText[160];
	char sMore[160];
	if(Now.uFragmented == 0)
	{
		snprintf(sText, sizeof(sText), "No file or directory on drive %c is fragmented.", this->pChecker->Drive());
	}
	else{
		snprintf(sText, sizeof(sText), "%u%% of drive %c is not fragmented: %u of %u files and directories are in pieces.",
			(Now.uItems - Now.uFragmented) * 100 / Now.uItems, this->pChecker->Drive(), Now.uFragmented, Now.uItems);
	}
	if(!Optimizer::IsNecessary(&Now, METHOD_FULL))
	{
		strcpy(sMore, "No optimization is necessary.");
	}
	else{
		snprintf(sMore, sizeof(sMore), "Optimization method: %s. %s", sMethods[this->uMethod], (this->uMethod == METHOD_FULL)
			? "It also puts the free space together." : "It is quicker, but leaves gaps between the files.");
	}

	this->ClearButtons();
	if(Optimizer::IsNecessary(&Now, this->uMethod))
	{
		this->AddButton("Optimize");
	}
	if(Optimizer::IsNecessary(&Now, METHOD_FULL))
	{
		this->AddButton("Configure");
	}
	this->AddButton("Exit");
	const uint uButton = this->ShowBox("Recommendation", sText, sMore, true);
	return (uButton == BUTTON_CANCEL) ? 0 : this->sButtons[uButton][0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DefragScreen::AskMethod(void)
{
	this->DrawAll();
	this->ClearButtons();
	this->AddButton(sMethods[METHOD_FULL]);
	this->AddButton(sMethods[METHOD_UNFRAGMENT]);
	this->uSelected = this->uMethod;
	const uint uButton = this->ShowBox("Optimization Method",
		"Full Optimization puts all files in one piece, without free space between them.",
		"Unfragment Files Only puts files in one piece where there is space for it.", true);
	this->uMethod = (uButton == BUTTON_CANCEL) ? this->uMethod : uButton;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DefragScreen::ShowEnd(uint uResult)
{
	char sText[192];
	const char *sMore = NULL;
	ANALYSIS Now;
	switch(uResult)
	{
		case RUN_DONE:
			snprintf(sText, sizeof(sText), "The optimization of drive %c is complete.", this->pChecker->Drive());
			this->pOptimizer->Analyze(&Now);
			sMore = Now.uFragmented ? "Some files are still in pieces: there is no free space that is large enough. Full Optimization can make it."
				: "No file is in pieces any more. The disk was checked afterwards, and there are no problems.";
			break;
		case RUN_STOPPED:
			strcpy(sText, "The optimization was stopped. All files are complete, and it can go on later.");
			break;
		case RUN_PROBLEMS:
			strcpy(sText, "There are problems on the disk. Start ScanDisk to look at them.");
			break;
		default:
			snprintf(sText, sizeof(sText), "The optimization was stopped. %s.", this->Runner.ErrorText());
	}
	Keyboard::KillCommand(false);
	this->ClearButtons();
	this->AddButton("OK");
	this->ShowBox((uResult == RUN_DONE) ? "Finished" : "Stopped", sText, sMore, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DefragScreen::IsStopped(void)
{
	KEYPRESS Key;
	return Keyboard::KillCommand() || (Keyboard::TryGetKey(&Key) && Key.uKey == KEY_ESCAPE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DefragScreen::OnChecking(bool bWaiting)
{
	if(bWaiting || GetTickCount() - this->uDrawTime > DRAW_TIME)
	{
		this->uDrawTime = GetTickCount();
		this->DrawStatus(bWaiting ? "Another application is writing. Waiting..." : "Reading disk information...");
	}
	return !this->IsStopped();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DefragScreen::OnStep(void)
{
	const SFSMOVE *pMove = this->pOptimizer->LastMove();
	if(pMove->uCount && this->uCountedStarts == this->pOptimizer->Starts())
	{
		this->CountMove(pMove->uFrom, pMove->uCount, -1);
		this->CountMove(pMove->uTo, pMove->uCount, 1);
	}
	if(GetTickCount() - this->uDrawTime > DRAW_TIME)
	{
		this->DrawMap();
		if(pMove->uCount)
		{
			this->MarkCells(pMove->uFrom, pMove->uCount, CELL_READING);
			this->MarkCells(pMove->uTo, pMove->uCount, CELL_WRITING);
		}
		this->DrawStatus(pMove->uCount ? "Moving..." : "Waiting...");
		this->uDrawTime = GetTickCount();
	}
	return !this->IsStopped();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool DefragScreen::OnFilesOpen(void)
{
	char sText[128];
	snprintf(sText, sizeof(sText), "An application has a file on drive %c open. Files can only move when it is closed.", this->pChecker->Drive());
	this->ClearButtons();
	this->AddButton("Try Again");
	this->AddButton("Stop");
	const uint uButton = this->ShowBox("File Open", sText, NULL, true);
	this->DrawAll();
	return uButton == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Everything but the boxes.
void DefragScreen::DrawAll(void)
{
	Console::SetColor(WHITE, BLUE);
	Console::Clear();
	Console::SetColor(BLACK, LIGHTGRAY);
	Console::FillLine(0, 0, ' ', this->uWidth);
	printf(2, 0, "Optimize");
	printf(this->uWidth - 12, 0, "Esc = Stop");

	Console::SetColor(WHITE, BLUE);
	DrawFrame(1, PANEL_TOP, PANEL_WIDTH, PANEL_HEIGHT, "Status");
	DrawFrame(LEGEND_LEFT, PANEL_TOP, PANEL_WIDTH, PANEL_HEIGHT, "Legend");
	const uint uX = LEGEND_LEFT + 2;
	printf(uX, PANEL_TOP + 1, "%c - Used", CHAR_USED);
	printf(uX + 18, PANEL_TOP + 1, "%c - Unused", CHAR_UNUSED);
	printf(uX, PANEL_TOP + 2, "r - Reading");
	printf(uX + 18, PANEL_TOP + 2, "W - Writing");
	printf(uX, PANEL_TOP + 3, "B - Bad");
	printf(uX + 18, PANEL_TOP + 3, "X - Unmovable");

	const uint uTotal = this->pChecker->Totals()->uTotalBlocks;
	const uint uMaxCells = this->uColumns * this->uRows;
	this->uBlocksPerCell = (uTotal > uMaxCells) ? (uTotal + uMaxCells - 1) / uMaxCells : 1;
	if(uTotal)
	{
		printf(uX, PANEL_TOP + 4, "Drive %c:  1 cell = %u block(s)", this->pChecker->Drive(), this->uBlocksPerCell);
	}

	memset(this->pCells, 0, uMaxCells);
	this->DrawMap();
	this->DrawStatus("");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DefragScreen::DrawStatus(const char *sStatus)
{
	Console::SetColor(WHITE, RED);
	Console::FillLine(0, this->uHeight - 1, ' ', this->uWidth);
	printf(2, this->uHeight - 1, "%s", sStatus);
	printf(this->uWidth - 15, this->uHeight - 1, "TediOS Defrag");

	const uint uPercent = this->bDone ? 100 : this->bStarted ? this->pOptimizer->Percent() : 0;
	const uint uSeconds = this->bStarted ? (GetTickCount() - this->uStartTime) / 1000 : 0;
	const uint uFilled = uPercent * BAR_WIDTH / 100;
	Console::SetColor(WHITE, BLUE);
	printf(3, PANEL_TOP + 1, "Moved %u blocks", this->pOptimizer->MovedBlocks());
	printf(PANEL_WIDTH - 5, PANEL_TOP + 1, "%3u%%", uPercent);
	Console::FillLine(3, PANEL_TOP + 2, CHAR_BAR, uFilled);
	Console::FillLine(3 + uFilled, PANEL_TOP + 2, CHAR_BAR_EMPTY, BAR_WIDTH - uFilled);
	printf(8, PANEL_TOP + 3, "Elapsed Time: %02u:%02u:%02u", uSeconds / 3600, uSeconds / 60 % 60, uSeconds % 60);
	printf(1 + (PANEL_WIDTH - strlen(sMethods[this->uMethod])) / 2, PANEL_TOP + 4, "%s", sMethods[this->uMethod]);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Draws the cells that are different from what is on the screen.
void DefragScreen::DrawMap(void)
{
	const uint uTotal = this->pChecker->Totals()->uTotalBlocks;
	if(!this->pOptimizer->IsStarted() || this->pChecker->Area() != CHECKAREA_COUNT)
	{
		return; //The disk has not been read yet.
	}
	const uint uFinished = this->bDone ? uTotal : this->bStarted ? this->pOptimizer->Finished() : 0;
	if(!this->CountCells())
	{
		return;
	}

	for(uint uCell = 0; uCell * this->uBlocksPerCell < uTotal; uCell++)
	{
		const uint uFirst = uCell * this->uBlocksPerCell;
		const uint uEnd = (uFirst + this->uBlocksPerCell < uTotal) ? uFirst + this->uBlocksPerCell : uTotal;
		this->DrawCell(uCell, this->pBad[uCell] ? CELL_BAD : (uFirst <= this->pChecker->RootBlock()) ? CELL_UNMOVABLE
			: !this->pUsed[uCell] ? CELL_UNUSED : (uEnd <= uFinished) ? CELL_FINISHED : CELL_USED);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the whole map once after each start of the optimizer, which comes after a check: the disk can have changed then. False if
//	the map can not be read.
bool DefragScreen::CountCells(void)
{
	if(this->uCountedStarts == this->pOptimizer->Starts() && this->uCountedSize == this->uBlocksPerCell)
	{
		return true;
	}
	const uint uTotal = this->pChecker->Totals()->uTotalBlocks;
	const uint uCells = (uTotal + this->uBlocksPerCell - 1) / this->uBlocksPerCell;
	memset(this->pUsed, 0, uCells * sizeof(uint));
	memset(this->pBad, 0, uCells * sizeof(bool));
	for(uint uBlock = 0; uBlock < uTotal; uBlock++)
	{
		const uint uState = this->pOptimizer->BlockState(uBlock);
		this->pUsed[uBlock / this->uBlocksPerCell] += (uState != SFSMAP_FREE);
		this->pBad[uBlock / this->uBlocksPerCell] |= (uState == SFSMAP_BAD);
	}
	if(this->pChecker->Map()->Failed())
	{
		return false;
	}
	this->uCountedStarts = this->pOptimizer->Starts();
	this->uCountedSize = this->uBlocksPerCell;
	return true;
}

//Blocks that became free (-1) or used (1).
void DefragScreen::CountMove(uint uBlock, uint uCount, int iChange)
{
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		this->pUsed[(uBlock + uIndex) / this->uBlocksPerCell] += (uint)iChange;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DefragScreen::MarkCells(uint uBlock, uint uCount, uchar cMark)
{
	for(uint uCell = uBlock / this->uBlocksPerCell; uCell <= (uBlock + uCount - 1) / this->uBlocksPerCell; uCell++)
	{
		this->DrawCell(uCell, cMark);
	}
}

void DefragScreen::DrawCell(uint uCell, uchar cMark)
{
	if(this->pCells[uCell] == cMark)
	{
		return;
	}
	this->pCells[uCell] = cMark;

	uchar cChar = cMark;
	uchar uColor = WHITE;
	switch(cMark)
	{
		case CELL_USED:
			cChar = CHAR_USED;
			break;
		case CELL_FINISHED:
			cChar = CHAR_USED;
			uColor = YELLOW;
			break;
		case CELL_UNUSED:
			cChar = CHAR_UNUSED;
			uColor = LIGHTGRAY;
			break;
		case CELL_BAD:
			uColor = PINK;
			break;
		case CELL_UNMOVABLE:
			uColor = LIGHTGRAY;
			break;
	}
	Console::SetColor(uColor, BLUE);
	Console::GotoXY(MAP_LEFT + uCell % this->uColumns, MAP_TOP + uCell / this->uColumns);
	Console::PutCh(cChar, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

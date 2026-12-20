////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCANSCREEN_CPP_
#define _SCANSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Program/API.h"

#include "ScanScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LEFT			4
#define AREAS_TOP		6
#define RESULT_TOP		(AREAS_TOP + CHECKAREA_COUNT + 1)
#define BUTTONS_Y		(this->uHeight - 5)
#define PROGRESS_Y		(this->uHeight - 2)
#define PROGRESS_WIDTH	50
#define DETAILS_TOP		3

#define BOX_TOP			6
#define BOX_WIDTH		64
#define BOX_LEFT		((this->uWidth - BOX_WIDTH) / 2)

#define SURFACE_TOP		6
#define SURFACE_COLUMNS	50
#define SURFACE_ROWS	11
#define SURFACE_LEGEND	(LEFT + SURFACE_COLUMNS + 3)

//Characters of code page 437.
#define CHAR_DONE		251	//A check mark.
#define CHAR_BUSY		175	//>>
#define CHAR_LINE		196
#define CHAR_BAR		219
#define CHAR_BAR_EMPTY	176
#define CHAR_USED		178
#define CHAR_UNUSED		176
#define CHAR_TOP_LEFT	218
#define CHAR_TOP_RIGHT	191
#define CHAR_BOT_LEFT	192
#define CHAR_BOT_RIGHT	217
#define CHAR_VERTICAL	179

#define NO_BUTTON		0xFFFFFFFFu
#define BUTTON_CANCEL	0xFFFFFFFEu	//Escape or CTRL+C.

static const char *sAreas[CHECKAREA_COUNT] = {
	"Superblock",
	"Block map",
	"Folder structure",
	"Lost and cross-linked blocks",
	"Surface scan"
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ScanScreen::ScanScreen(DiskChecker *pChecker)
{
	this->pChecker = pChecker;
	this->uWidth = Console::Width();
	this->uHeight = Console::Height();
	this->uButtons = 0;
	this->uSelected = 0;
	this->bFixAll = false;
	this->uRepaired = 0;
	this->uBlocksPerCell = 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ScanScreen::Run(void)
{
	Console::HideCursor();
	bool bGoOn = this->Check();
	while(bGoOn)
	{
		switch(this->ShowResult())
		{
			case 'D':
				this->ShowDetails();
				break;
			case 'C':
				this->pChecker->CheckAgain();
				bGoOn = this->Check();
				break;
			case 'S':
				bGoOn = this->ScanSurface();
				break;
			case 'F':
				bGoOn = this->Repair();
				break;
			default:
				bGoOn = false;
		}
	}

	Keyboard::KillCommand(false); //Or the shell would see it too.
	Console::ShowCursor();
	return this->pChecker->ErrorText()[0] == '\0'; //Without an error, the user stopped it.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Checks the disk and shows how far it is. False if the user left or it failed.
bool ScanScreen::Check(void)
{
	char sText[64];
	this->DrawBackground("TediOS ScanDisk");
	snprintf(sText, sizeof(sText), "ScanDisk is now checking the following areas of drive %c:", this->pChecker->Drive());
	this->DrawText(4, WHITE, sText);
	this->ClearButtons();
	this->AddButton("Pause");
	this->AddButton("Exit");
	this->DrawButtons();

	uint uArea = NO_BUTTON;
	uint uPercent = NO_BUTTON;
	uint uResult = CHECK_MORE;
	bool bPaused = false;

	while(uResult == CHECK_MORE || uResult == CHECK_RESTARTED)
	{
		//Drawing is slower than checking, so only do it when something is different.
		if(uArea != this->pChecker->Area())
		{
			uArea = this->pChecker->Area();
			this->DrawAreas();
		}
		if(uPercent != this->pChecker->Percent())
		{
			uPercent = this->pChecker->Percent();
			this->DrawProgress();
		}

		KEYPRESS Key;
		uint uButton = NO_BUTTON;
		if(bPaused)
		{
			uButton = this->WaitForKey(&Key) ? this->HandleKey(&Key) : BUTTON_CANCEL;
		}
		else if(Keyboard::KillCommand())
		{
			uButton = BUTTON_CANCEL;
		}
		else if(Keyboard::TryGetKey(&Key))
		{
			uButton = this->HandleKey(&Key);
		}

		if(uButton == 1 || uButton == BUTTON_CANCEL)
		{
			return false;
		}
		if(uButton == 0)
		{
			bPaused = !bPaused;
			this->ClearButtons();
			this->AddButton(bPaused ? "Continue" : "Pause");
			this->AddButton("Exit");
			this->DrawButtons();
		}
		if(!bPaused)
		{
			uResult = this->pChecker->Step();
			if(uResult == CHECK_RESTARTED)
			{
				this->DrawText(RESULT_TOP, YELLOW, "Another program is writing. The check starts again when it is done.");
			}
		}
	}

	return uResult == CHECK_DONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns the first letter of the button, or 0 to leave.
uint ScanScreen::ShowResult(void)
{
	char sText[96];
	const uint uProblems = this->pChecker->ProblemCount();

	this->DrawBackground("TediOS ScanDisk");
	snprintf(sText, sizeof(sText), "ScanDisk has checked the following areas of drive %c:", this->pChecker->Drive());
	this->DrawText(4, WHITE, sText);
	this->DrawAreas();
	this->DrawProgress();

	if(uProblems == 0)
	{
		snprintf(sText, sizeof(sText), this->uRepaired ? "There are no problems left on drive %c."
			: "ScanDisk did not find any problems on drive %c.", this->pChecker->Drive());
		this->DrawText(RESULT_TOP + 1, WHITE, sText);
	}
	else{
		snprintf(sText, sizeof(sText), this->uRepaired ? "There are still %u problem(s) on drive %c."
			: "ScanDisk found %u problem(s) on drive %c.", uProblems, this->pChecker->Drive());
		this->DrawText(RESULT_TOP + 1, YELLOW, sText);
	}
	if(this->uRepaired)
	{
		snprintf(sText, sizeof(sText), "ScanDisk has repaired %u.", this->uRepaired);
		this->DrawText(RESULT_TOP + 2, WHITE, sText);
	}

	//The button that is most useful now comes first.
	this->ClearButtons();
	if(uProblems)
	{
		this->AddButton("Fix");
	}
	if(this->pChecker->Totals()->uTotalBlocks)
	{
		this->AddButton("Surface Scan");
	}
	this->AddButton("Details");
	this->AddButton("Check Again");
	this->AddButton("Exit");
	this->DrawButtons();

	const uint uButton = this->WaitForButton();
	return (uButton == BUTTON_CANCEL) ? 0 : this->sButtons[uButton][0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ScanScreen::Repair(void)
{
	this->bFixAll = false;
	RepairRun *pRun = new RepairRun(this->pChecker, this);
	const bool bResult = pRun->Run();
	this->uRepaired += pRun->Repaired();
	delete pRun;
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A box over the screen, with two texts and the buttons below it. Returns the button.
uint ScanScreen::ShowBox(const char *sTitle, const char *sText, const char *sMore)
{
	const uint uLeft = BOX_LEFT;
	char sLine[BOX_WIDTH];
	uint uY = BOX_TOP;

	Console::SetColor(BLACK, LIGHTGRAY);
	Console::GotoXY(uLeft, uY);
	Console::PutCh(CHAR_TOP_LEFT, false);
	Console::FillLine(uLeft + 1, uY, CHAR_LINE, BOX_WIDTH - 2);
	Console::PutCh(CHAR_TOP_RIGHT, false);
	printf(uLeft + (BOX_WIDTH - strlen(sTitle) - 2) / 2, uY++, " %s ", sTitle);

	const char *sParts[] = { "", sText, "", sMore, "" };
	for(uint uPart = 0; uPart < sizeof(sParts) / sizeof(sParts[0]); uPart++)
	{
		do {
			CutLine(&sParts[uPart], BOX_WIDTH - 6, sLine);
			Console::GotoXY(uLeft, uY);
			Console::PutCh(CHAR_VERTICAL, false);
			Console::FillLine(uLeft + 1, uY, ' ', BOX_WIDTH - 2);
			Console::PutCh(CHAR_VERTICAL, false);
			printf(uLeft + 3, uY++, "%s", sLine);
		} while(*sParts[uPart] && uY < BUTTONS_Y - 2u);
	}

	Console::GotoXY(uLeft, uY);
	Console::PutCh(CHAR_BOT_LEFT, false);
	Console::FillLine(uLeft + 1, uY, CHAR_LINE, BOX_WIDTH - 2);
	Console::PutCh(CHAR_BOT_RIGHT, false);

	this->DrawButtons();
	return this->WaitForButton();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For RepairRun: what to do with a problem.
uint ScanScreen::Ask(uint uProblem)
{
	const bool bLost = (this->pChecker->GetProblem(uProblem)->uKind == PROBLEM_LOST);
	if(this->bFixAll)
	{
		return Keyboard::KillCommand() ? ANSWER_STOP : ANSWER_SAVE;
	}

	char sTitle[64];
	snprintf(sTitle, sizeof(sTitle), "Problem on drive %c", this->pChecker->Drive());
	this->DrawBackground("TediOS ScanDisk");
	this->ClearButtons();
	if(bLost)
	{
		this->AddButton("Save As Files");
		this->AddButton("Make Free");
		this->AddButton("Don't Fix");
	}
	else{
		this->AddButton("Fix It");
		this->AddButton("Don't Fix It");
		this->AddButton("All");
	}

	const uint uButton = this->ShowBox(sTitle, this->pChecker->GetProblem(uProblem)->sText, this->pChecker->FixText(uProblem));
	if(uButton == BUTTON_CANCEL)
	{
		return ANSWER_STOP;
	}
	if(bLost)
	{
		return (uButton == 0) ? ANSWER_SAVE : (uButton == 1) ? ANSWER_FIX : ANSWER_SKIP;
	}
	this->bFixAll = (uButton == 2);
	return (uButton == 1) ? ANSWER_SKIP : ANSWER_SAVE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ScanScreen::ShowError(uint uProblem, const char *sError)
{
	char sText[128];
	snprintf(sText, sizeof(sText), "This was not repaired: %s.", sError);
	this->DrawBackground("TediOS ScanDisk");
	this->ClearButtons();
	this->AddButton("OK");
	this->ShowBox("Not repaired", this->pChecker->GetProblem(uProblem)->sText, sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ScanScreen::AskRecover(char cDrive, const char *sDisk)
{
	char sText[256];
	snprintf(sText, sizeof(sText), "There is no drive %c. But %s looks like a TediOS disk with a damaged superblock. That is why it has no letter.",
		cDrive, sDisk);

	Console::HideCursor();
	this->DrawBackground("TediOS ScanDisk");
	this->ClearButtons();
	this->AddButton("Fix It");
	this->AddButton("Don't Fix It");
	const bool bResult = (this->ShowBox("Damaged superblock", sText,
		"ScanDisk can make the superblock again from what else is on the disk, and then check it.") == 0);
	Keyboard::KillCommand(false);
	Console::ShowCursor();
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the whole disk. Afterwards the disk is checked again if there are bad blocks, to know whose they are. False if that was stopped.
bool ScanScreen::ScanSurface(void)
{
	SurfaceScan Scan;
	if(!Scan.Start(this->pChecker))
	{
		return true;
	}

	char sText[96];
	this->DrawBackground("TediOS ScanDisk");
	snprintf(sText, sizeof(sText), "ScanDisk is now reading every block of drive %c.", this->pChecker->Drive());
	this->DrawText(4, WHITE, sText);

	const uint uCells = SURFACE_COLUMNS * SURFACE_ROWS;
	this->uBlocksPerCell = (Scan.Total() + uCells - 1) / uCells;
	for(uint uCell = 0; uCell * this->uBlocksPerCell < Scan.Total(); uCell++)
	{
		this->DrawSurfaceCell(&Scan, uCell, false);
	}
	Console::SetColor(WHITE, BLUE);
	printf(SURFACE_LEGEND, SURFACE_TOP, "%c in use", CHAR_USED);
	printf(SURFACE_LEGEND, SURFACE_TOP + 1, "%c free", CHAR_UNUSED);
	printf(SURFACE_LEGEND, SURFACE_TOP + 2, "B bad");
	printf(SURFACE_LEGEND, SURFACE_TOP + 4, "%u block(s)", this->uBlocksPerCell);
	printf(SURFACE_LEGEND, SURFACE_TOP + 5, "for each");

	this->ClearButtons();
	this->AddButton("Pause");
	this->AddButton("Stop");
	this->DrawButtons();

	bool bPaused = false;
	bool bMore = true;
	uint uCell = 0;
	uint uPercent = NO_BUTTON;
	while(bMore)
	{
		KEYPRESS Key;
		uint uButton = NO_BUTTON;
		if(bPaused)
		{
			uButton = this->WaitForKey(&Key) ? this->HandleKey(&Key) : BUTTON_CANCEL;
		}
		else if(Keyboard::KillCommand())
		{
			uButton = BUTTON_CANCEL;
		}
		else if(Keyboard::TryGetKey(&Key))
		{
			uButton = this->HandleKey(&Key);
		}
		if(uButton == 1 || uButton == BUTTON_CANCEL)
		{
			Keyboard::KillCommand(false);
			break;
		}
		if(uButton == 0)
		{
			bPaused = !bPaused;
			this->ClearButtons();
			this->AddButton(bPaused ? "Continue" : "Pause");
			this->AddButton("Stop");
			this->DrawButtons();
		}
		if(bPaused)
		{
			continue;
		}

		bMore = Scan.Step();
		while((uCell + 1) * this->uBlocksPerCell <= Scan.Position() || (Scan.Position() == Scan.Total() && uCell * this->uBlocksPerCell < Scan.Total()))
		{
			this->DrawSurfaceCell(&Scan, uCell++, true);
		}
		const uint uNow = (uint)((ui64)Scan.Position() * 100 / Scan.Total());
		if(uNow != uPercent)
		{
			uPercent = uNow;
			this->DrawProgress(uPercent);
		}
	}

	if(bMore || Scan.Failed() || !this->pChecker->SetBadBlocks(Scan.BadBlocks(), Scan.BadCount()) || Scan.BadCount() == 0)
	{
		return true;
	}
	this->pChecker->CheckAgain();
	return this->Check();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One character of the map, for uBlocksPerCell blocks. The ones that have been read are brighter.
void ScanScreen::DrawSurfaceCell(SurfaceScan *pScan, uint uCell, bool bDone)
{
	const uint uFirst = uCell * this->uBlocksPerCell;
	uint uEnd = uFirst + this->uBlocksPerCell;
	uEnd = (uEnd > pScan->Total()) ? pScan->Total() : uEnd;

	bool bUsed = false;
	bool bBad = false;
	for(uint uBlock = uFirst; uBlock < uEnd; uBlock++)
	{
		const uint uState = this->pChecker->BlockState(uBlock);
		bBad = bBad || uState == SFSMAP_BAD;
		bUsed = bUsed || (uState != SFSMAP_FREE && uState != SFSMAP_BAD);
	}
	//The list is in order, and the last ones are the new ones.
	for(uint uIndex = pScan->BadCount(); bDone && uIndex > 0 && pScan->BadBlocks()[uIndex - 1] >= uFirst; uIndex--)
	{
		bBad = bBad || pScan->BadBlocks()[uIndex - 1] < uEnd;
	}

	Console::SetColor(bBad ? PINK : bDone ? YELLOW : LIGHTGRAY, BLUE);
	Console::GotoXY(LEFT + uCell % SURFACE_COLUMNS, SURFACE_TOP + uCell / SURFACE_COLUMNS);
	Console::PutCh(bBad ? 'B' : bUsed ? CHAR_USED : CHAR_UNUSED, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The numbers of the disk and the problems, with the arrow keys to see all of them.
void ScanScreen::ShowDetails(void)
{
	char sTitle[64];
	snprintf(sTitle, sizeof(sTitle), "TediOS ScanDisk: details of drive %c:", this->pChecker->Drive());
	const uint uRows = this->uHeight - DETAILS_TOP - 3;
	uint uTop = 0;

	this->DrawBackground(sTitle);
	while(true)
	{
		const uint uLines = this->DrawDetails(uTop, uRows);
		const uint uLast = (uLines > uRows) ? uLines - uRows : 0;
		this->DrawText(this->uHeight - 2, YELLOW, uLast
			? "Up, Down, Page Up and Page Down show the rest. Any other key goes back." : "Any key goes back.");

		KEYPRESS Key;
		if(!this->WaitForKey(&Key))
		{
			return;
		}
		switch(Key.uKey)
		{
			case KEY_ARROWUP:	uTop = uTop ? uTop - 1 : 0; break;
			case KEY_ARROWDOWN:	uTop++; break;
			case KEY_PAGEUP:	uTop = (uTop > uRows) ? uTop - uRows : 0; break;
			case KEY_PAGEDOWN:	uTop += uRows; break;
			case KEY_HOME:		uTop = 0; break;
			case KEY_END:		uTop = uLast; break;
			default:
				return;
		}
		uTop = (uTop > uLast) ? uLast : uTop;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Draws the lines from uTop on. Returns how many there are.
uint ScanScreen::DrawDetails(uint uTop, uint uRows)
{
	const CHECKTOTALS *pTotals = this->pChecker->Totals();
	char sText[128];
	char sSize[32];
	uint uLine = 0;

	if(pTotals->uTotalBlocks)
	{
		FriendlySize(pTotals->uFreeBlocks * pTotals->uBlockSize, sSize, sizeof(sSize), 1);
		snprintf(sText, sizeof(sText), "%u files and %u folders. %s free.", pTotals->uFiles, pTotals->uFolders, sSize);
		uLine = this->DrawWrapped(sText, uLine, uTop, uRows);
		snprintf(sText, sizeof(sText), "%u blocks of %u bytes: %u in use, %u free, %u bad, %u lost.", pTotals->uTotalBlocks,
			pTotals->uBlockSize, pTotals->uUsedBlocks, pTotals->uFreeBlocks, pTotals->uBadBlocks, pTotals->uLostBlocks);
		uLine = this->DrawWrapped(sText, uLine, uTop, uRows);
		uLine = this->DrawWrapped("", uLine, uTop, uRows);
	}

	const uint uDescribed = this->pChecker->DescribedProblems();
	for(uint uIndex = 0; uIndex < uDescribed; uIndex++)
	{
		uLine = this->DrawWrapped(this->pChecker->GetProblem(uIndex)->sText, uLine, uTop, uRows);
	}
	if(this->pChecker->ProblemCount() > uDescribed)
	{
		snprintf(sText, sizeof(sText), "And %u more.", this->pChecker->ProblemCount() - uDescribed);
		uLine = this->DrawWrapped(sText, uLine, uTop, uRows);
	}
	if(this->pChecker->ProblemCount() == 0)
	{
		uLine = this->DrawWrapped("There are no problems.", uLine, uTop, uRows);
	}

	for(uint uY = uLine; uY < uTop + uRows; uY++)
	{
		this->DrawText(DETAILS_TOP + uY - uTop, WHITE, "");
	}
	return uLine;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Draws a text on as many lines as it needs. uLine is its first line, the return value is the line after it.
uint ScanScreen::DrawWrapped(const char *sText, uint uLine, uint uTop, uint uRows)
{
	char sLine[256];
	uint uIndent = 0;
	do {
		memset(sLine, ' ', uIndent);
		CutLine(&sText, this->uWidth - LEFT * 2 - uIndent, sLine + uIndent);
		if(uLine >= uTop && uLine < uTop + uRows)
		{
			this->DrawText(DETAILS_TOP + uLine - uTop, WHITE, sLine);
		}
		uLine++;
		uIndent = 2;
	} while(*sText);
	return uLine;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes the next line of at most uMax characters from a text. sLine must have room for one more.
uint ScanScreen::CutLine(const char **sText, uint uMax, char *sLine)
{
	uint uLength = strlen(*sText);
	if(uLength > uMax)
	{
		//Break at the last space that fits, or in the middle of a very long name.
		uLength = uMax;
		while(uLength && (*sText)[uLength] != ' ')
		{
			uLength--;
		}
		uLength = uLength ? uLength : uMax;
	}
	memcpy(sLine, *sText, uLength);
	sLine[uLength] = '\0';

	*sText += uLength;
	while(**sText == ' ')
	{
		(*sText)++;
	}
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ScanScreen::DrawBackground(const char *sTitle)
{
	Console::SetColor(WHITE, BLUE);
	Console::Clear();
	this->DrawText(1, WHITE, sTitle);
	Console::FillLine(1, 2, CHAR_LINE, this->uWidth - 2);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Replaces a whole line.
void ScanScreen::DrawText(ushort uY, uchar uColor, const char *sText)
{
	const uint uLength = strlen(sText);
	Console::SetColor(uColor, BLUE);
	Console::GotoXY(LEFT, uY);
	for(uint uX = LEFT; uX < (uint)this->uWidth - 1; uX++)
	{
		Console::PutCh((uX - LEFT < uLength) ? sText[uX - LEFT] : ' ', false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A check mark for an area that is fine, and an X for one with problems.
void ScanScreen::DrawAreas(void)
{
	const uint uCurrent = this->pChecker->Area();
	for(uint uArea = 0; uArea < CHECKAREA_COUNT; uArea++)
	{
		const uint uProblems = this->pChecker->ProblemCount(uArea);
		uchar cMark = ' ';
		uchar uColor = LIGHTGRAY;
		if(uProblems)
		{
			cMark = 'X';
			uColor = PINK;
		}
		else if(this->pChecker->IsChecked(uArea))
		{
			cMark = CHAR_DONE;
			uColor = WHITE;
		}
		else if(uCurrent == CHECKAREA_COUNT)
		{
			cMark = '-'; //Damage in another area stopped the check, or the surface has not been scanned.
		}
		else if(uArea == uCurrent)
		{
			cMark = CHAR_BUSY;
			uColor = YELLOW;
		}

		this->DrawText(AREAS_TOP + uArea, (uArea <= uCurrent) ? WHITE : LIGHTGRAY, "");
		Console::SetColor(uColor, BLUE);
		Console::GotoXY(LEFT + 2, AREAS_TOP + uArea);
		Console::PutCh(cMark, false);
		Console::SetColor((uArea <= uCurrent) ? WHITE : LIGHTGRAY, BLUE);
		printf(LEFT + 5, AREAS_TOP + uArea, "%s", sAreas[uArea]);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ScanScreen::DrawProgress(void)
{
	this->DrawProgress(this->pChecker->Percent());
}

void ScanScreen::DrawProgress(uint uPercent)
{
	const uint uDone = uPercent * PROGRESS_WIDTH / 100;

	Console::SetColor(YELLOW, BLUE);
	Console::FillLine(LEFT, PROGRESS_Y, CHAR_BAR, uDone);
	Console::FillLine(LEFT + uDone, PROGRESS_Y, CHAR_BAR_EMPTY, PROGRESS_WIDTH - uDone);
	printf(LEFT + PROGRESS_WIDTH + 2, PROGRESS_Y, "%u%% complete   ", uPercent);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first one that is added is selected.
void ScanScreen::ClearButtons(void)
{
	this->uButtons = 0;
	this->uSelected = 0;
}

void ScanScreen::AddButton(const char *sText)
{
	this->sButtons[this->uButtons++] = sText;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ScanScreen::DrawButtons(void)
{
	this->DrawText(BUTTONS_Y, WHITE, "");
	ushort uX = LEFT;
	for(uint uButton = 0; uButton < this->uButtons; uButton++)
	{
		const bool bSelected = (uButton == this->uSelected);
		const uchar uBack = bSelected ? LIGHTGRAY : BLUE;
		Console::SetColor(bSelected ? BLACK : WHITE, uBack);
		printf(uX, BUTTONS_Y, "< %s >", this->sButtons[uButton]);

		//Its first letter also chooses it.
		Console::SetColor(bSelected ? RED : YELLOW, uBack);
		Console::GotoXY(uX + 2, BUTTONS_Y);
		Console::PutCh(this->sButtons[uButton][0], false);
		uX += strlen(this->sButtons[uButton]) + 4 + 2;
	}
	Console::SetColor(WHITE, BLUE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns the button that the key chooses, BUTTON_CANCEL or NO_BUTTON.
uint ScanScreen::HandleKey(const KEYPRESS *pKey)
{
	switch(pKey->uKey)
	{
		case KEY_ESCAPE:
			return BUTTON_CANCEL;
		case KEY_RETURN:
		case KEY_SPACE:
			return this->uSelected;
		case KEY_ARROWLEFT:
			this->uSelected = (this->uSelected + this->uButtons - 1) % this->uButtons;
			this->DrawButtons();
			return NO_BUTTON;
		case KEY_ARROWRIGHT:
			this->uSelected = (this->uSelected + 1) % this->uButtons;
			this->DrawButtons();
			return NO_BUTTON;
		case KEY_TAB:
			this->uSelected = (this->uSelected + ((pKey->uModifiers & KEYMOD_SHIFT) ? this->uButtons - 1 : 1)) % this->uButtons;
			this->DrawButtons();
			return NO_BUTTON;
	}

	for(uint uButton = 0; pKey->cCharacter && uButton < this->uButtons; uButton++)
	{
		if(ToUpper((char)pKey->cCharacter) == this->sButtons[uButton][0])
		{
			return uButton;
		}
	}
	return NO_BUTTON;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ScanScreen::WaitForButton(void)
{
	while(true)
	{
		KEYPRESS Key;
		if(!this->WaitForKey(&Key))
		{
			return BUTTON_CANCEL;
		}
		const uint uButton = this->HandleKey(&Key);
		if(uButton != NO_BUTTON)
		{
			return uButton;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//False if CTRL+C came. Keyboard::GetKey() would go on waiting then.
bool ScanScreen::WaitForKey(KEYPRESS *pOut)
{
	while(!Keyboard::KillCommand())
	{
		if(Keyboard::TryGetKey(pOut))
		{
			return true;
		}
		Sleep(20);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

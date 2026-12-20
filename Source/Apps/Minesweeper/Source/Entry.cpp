////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MINESWEEPER_ENTRY_CPP_
#define _MINESWEEPER_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Minesweeper, with the three usual sizes and the best time for each.

        MINESWEEPER           Starts with the size that was played last.
        MINESWEEPER <number>  Every game has the same mines, when it starts with the same cell.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "MinesView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LEVEL_COUNT		3

static const struct {
	const char *sMenu;
	const char *sName;
	const char *sBest;		//The name in the file of the best times.
	int iWidth;
	int iHeight;
	int iMines;
} gLevels[LEVEL_COUNT] = {
	{ "&Beginner", "Beginner", "best_beginner", 9, 9, 10 },
	{ "&Intermediate", "Intermediate", "best_intermediate", 16, 16, 40 },
	{ "&Expert", "Expert", "best_expert", 30, 16, 99 }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MinesForm : public Form {
public:
	//uSeed is 0 for other mines every time.
	MinesForm(uint uSeed) : Saved("Minesweeper")
	{
		this->uSeed = uSeed;
		this->SetText("Minesweeper");
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMaximize(false);

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New", this, &MinesForm::OnNew)->SetShortcut(KEY_F2, 0);
		pGame->AddSeparator();
		for(int iLevel = 0; iLevel < LEVEL_COUNT; iLevel++)
		{
			this->pLevelItems[iLevel] = pGame->Add(gLevels[iLevel].sMenu, this, &MinesForm::OnLevel);
		}
		pGame->AddSeparator();
		pGame->Add("Best &times...", this, &MinesForm::OnBestTimes);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &MinesForm::OnExit);
		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&How to play", this, &MinesForm::OnHelp)->SetShortcut(KEY_F1, 0);
		pHelp->AddSeparator();
		pHelp->Add("&About " TOS_APP_NAME, this, &MinesForm::OnAbout);
		this->SetMainMenu(&this->Bar);

		this->View.NewGame.Add(this, &MinesForm::OnNew);
		this->View.GameOver.Add(this, &MinesForm::OnGameOver);
		this->Add(&this->View);
		this->View.Focus();
		this->SetLevel(GameMath::Clamp(this->Saved.Get("level", 0), 0, LEVEL_COUNT - 1));
	}

private:
	//Starts a game of another size, and makes the form fit around it.
	void SetLevel(int iLevel)
	{
		this->iLevel = iLevel;
		for(int iItem = 0; iItem < LEVEL_COUNT; iItem++)
		{
			this->pLevelItems[iItem]->SetChecked(iItem == iLevel);
		}
		this->OnNew(NULL);
		const int iWidth = this->View.NeededWidth();
		const int iHeight = this->View.NeededHeight();
		this->View.SetBounds(0, MAINMENU_HEIGHT, iWidth, iHeight);
		this->SetClientSize(iWidth, iHeight + MAINMENU_HEIGHT);
	}

	void OnNew(Component *pSender)
	{
		this->View.StartGame(gLevels[this->iLevel].iWidth, gLevels[this->iLevel].iHeight, gLevels[this->iLevel].iMines,
			this->uSeed ? this->uSeed : this->Dice.Next());
	}

	void OnLevel(Component *pSender)
	{
		for(int iLevel = 0; iLevel < LEVEL_COUNT; iLevel++)
		{
			if(pSender == this->pLevelItems[iLevel])
			{
				this->SetLevel(iLevel);
				this->Saved.Set("level", iLevel);
				this->Saved.Save();
				break;
			}
		}
	}

	//Keeps the time if it is the best one of this size.
	void OnGameOver(Component *pSender)
	{
		if(this->View.State() != MINES_WON)
		{
			return;
		}
		const int iSeconds = this->View.Seconds();
		const int iBest = this->Saved.Get(gLevels[this->iLevel].sBest, -1);
		char sText[128];
		if(iBest < 0 || iSeconds < iBest)
		{
			this->Saved.Set(gLevels[this->iLevel].sBest, iSeconds);
			this->Saved.Save();
			snprintf(sText, sizeof(sText), "You won in %d seconds, the best time for %s!", iSeconds, gLevels[this->iLevel].sName);
		}
		else{
			snprintf(sText, sizeof(sText), "You won in %d seconds. The best time is %d.", iSeconds, iBest);
		}
		MessageBox::Show(this, sText, "Minesweeper", MB_OK, ICON_INFORMATION);
	}

	void OnBestTimes(Component *pSender)
	{
		char sText[256];
		sText[0] = '\0';
		for(int iLevel = 0; iLevel < LEVEL_COUNT; iLevel++)
		{
			const int iBest = this->Saved.Get(gLevels[iLevel].sBest, -1);
			char sTime[32];
			snprintf(sTime, sizeof(sTime), "%d seconds", iBest);
			const int iLength = strlen(sText);
			snprintf(sText + iLength, sizeof(sText) - iLength, "%s%s: %s", iLevel ? "\n" : "", gLevels[iLevel].sName,
				(iBest < 0) ? "none yet" : sTime);
		}
		MessageBox::Show(this, sText, "Best times");
	}

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnHelp(Component *pSender)
	{
		MessageBox::Show(this, "Open every cell without a mine. A number says how many mines are\n"
			"next to it.\n\n"
			"Left button   Open a cell. On a number that has all its flags:\n"
			"              open the other cells around it.\n"
			"Right button  Set or remove a flag.\n"
			"Arrows, Space and F do the same with the keyboard.", "How to play");
	}

	void OnExit(Component *pSender) { this->Close(); }

	MinesView View;
	MainMenu Bar;
	MenuItem *pLevelItems[LEVEL_COUNT];
	int iLevel;				//In gLevels.
	AppSettings Saved;
	Random Dice;
	uint uSeed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	MinesForm Main((uint)atoi(GetArguments()));
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

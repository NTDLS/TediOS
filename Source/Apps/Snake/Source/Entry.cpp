////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SNAKE_ENTRY_CPP_
#define _SNAKE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Snake: an example of a game that draws all the time, see GameView. SnakeGame has the rules, and SnakeView the drawing.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "SnakeView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SPEED_COUNT		3

static const struct {
	const char *sMenu;
	const char *sBest;		//The name in the file of the high scores.
} gSpeeds[SPEED_COUNT] = {
	{ "&Slow", "best_slow" },
	{ "&Normal", "best_normal" },
	{ "&Fast", "best_fast" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SnakeForm : public Form {
public:
	SnakeForm(void) : Saved("Snake")
	{
		this->SetText("Snake");
		this->iSpeed = GameMath::Clamp(this->Saved.Get("speed", 1), 0, SPEED_COUNT - 1);
		this->bWalls = this->Saved.Get("walls", 1) != 0;

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New", this, &SnakeForm::OnNew)->SetShortcut(KEY_F2, 0);
		pGame->Add("&Pause", this, &SnakeForm::OnPause);
		pGame->AddSeparator();
		for(int iItem = 0; iItem < SPEED_COUNT; iItem++)
		{
			this->pSpeedItems[iItem] = pGame->Add(gSpeeds[iItem].sMenu, this, &SnakeForm::OnSpeed);
		}
		pGame->AddSeparator();
		this->pWallsItem = pGame->Add("&Walls", this, &SnakeForm::OnWalls);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &SnakeForm::OnExit);

		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&About " TOS_APP_NAME, this, &SnakeForm::OnAbout);

		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->iLengthPanel = this->Status.AddPanel(112);
		this->iBestPanel = this->Status.AddPanel(112);
		this->SetClientSize(SNAKE_VIEW_WIDTH, SNAKE_VIEW_HEIGHT + MAINMENU_HEIGHT + STATUSBAR_HEIGHT);
		this->SetMinimumSize(SNAKE_VIEW_WIDTH / 2, SNAKE_VIEW_HEIGHT / 2);

		this->View.SetBounds(0, MAINMENU_HEIGHT, SNAKE_VIEW_WIDTH, SNAKE_VIEW_HEIGHT);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.ScoreChanged.Add(this, &SnakeForm::OnScore);
		this->View.GameOver.Add(this, &SnakeForm::OnGameOver);
		this->Add(&this->View);
		this->View.Focus();
		this->OnNew(NULL);
		this->View.Start();
	}

private:
	void OnNew(Component *pSender)
	{
		for(int iItem = 0; iItem < SPEED_COUNT; iItem++)
		{
			this->pSpeedItems[iItem]->SetChecked(iItem == this->iSpeed);
		}
		this->pWallsItem->SetChecked(this->bWalls);
		this->View.NewGame(this->iSpeed, this->bWalls);
	}

	void OnPause(Component *pSender) { this->View.Pause(); }
	void OnExit(Component *pSender) { this->Close(); }

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}


	//Both settings only change with a new game.
	void SaveSettings(void)
	{
		this->Saved.Set("speed", this->iSpeed);
		this->Saved.Set("walls", this->bWalls);
		this->Saved.Save();
		this->OnNew(NULL);
	}

	void OnSpeed(Component *pSender)
	{
		for(int iItem = 0; iItem < SPEED_COUNT; iItem++)
		{
			if(pSender == this->pSpeedItems[iItem])
			{
				this->iSpeed = iItem;
			}
		}
		this->SaveSettings();
	}

	void OnWalls(Component *pSender)
	{
		this->bWalls = !this->bWalls;
		this->SaveSettings();
	}

	void OnScore(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "Score %d", this->View.Score());
		this->Status.SetText(sText);
		snprintf(sText, sizeof(sText), "Length %d", this->View.Length());
		this->Status.SetPanelText(this->iLengthPanel, sText);
		snprintf(sText, sizeof(sText), "Best %d", GameMath::Max(this->Saved.Get(gSpeeds[this->iSpeed].sBest), this->View.Score()));
		this->Status.SetPanelText(this->iBestPanel, sText);
	}

	void OnGameOver(Component *pSender)
	{
		if(this->View.Score() > this->Saved.Get(gSpeeds[this->iSpeed].sBest))
		{
			this->Saved.Set(gSpeeds[this->iSpeed].sBest, this->View.Score());
			this->Saved.Save();
			this->Status.SetText("A new high score!");
		}
	}

	SnakeView View;
	MainMenu Bar;
	StatusBar Status;
	MenuItem *pSpeedItems[SPEED_COUNT];
	MenuItem *pWallsItem;
	int iLengthPanel;
	int iBestPanel;
	int iSpeed;
	bool bWalls;
	AppSettings Saved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	SnakeForm *pMain = new SnakeForm(); //Too large for the stack.
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIFEGENESIS_ENTRY_CPP_
#define _LIFEGENESIS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Life Genesis: Conway's Life as a game against the computer, and a generator to watch patterns.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "LifeView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PATTERNS	12
#define SPEED_COUNT		3

static const char *gLevelNames[LIFE_LEVELS] = { "&Easy", "H&ard", "&Very hard" };
static const char *gSpeedNames[SPEED_COUNT] = { "S&low", "&Normal", "&Fast" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class LifeForm : public Form {
public:
	LifeForm(void) : Saved("LifeGenesis")
	{
		this->bCounted = false;
		this->SetText("Life Genesis");
		this->SetMinimumSize(LIFE_VIEW_WIDTH / 2, LIFE_VIEW_HEIGHT / 2);
		this->SetClientSize(LIFE_VIEW_WIDTH, MAINMENU_HEIGHT + LIFE_VIEW_HEIGHT + STATUSBAR_HEIGHT);

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New", this, &LifeForm::OnNew)->SetShortcut(KEY_F2, 0);
		pGame->Add("&Hint", this, &LifeForm::OnHint)->SetShortcut(KEY_H, 0);
		pGame->AddSeparator();
		for(int iItem = 0; iItem < LIFE_LEVELS; iItem++)
		{
			this->pLevelItems[iItem] = pGame->Add(gLevelNames[iItem], this, &LifeForm::OnLevel);
		}
		pGame->AddSeparator();
		pGame->Add("&Statistics...", this, &LifeForm::OnStatistics);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &LifeForm::OnExit);
		pGame->Opening.Add(this, &LifeForm::OnMenuOpening);

		ContextMenu *pLife = this->Bar.Add("&Life");
		this->pRunItem = pLife->Add("&Go", this, &LifeForm::OnRun);
		this->pRunItem->SetShortcut(KEY_SPACE, 0);
		pLife->Add("&One generation", this, &LifeForm::OnStep)->SetShortcut(KEY_F3, 0);
		pLife->AddSeparator();
		pLife->Add("&Clear", this, &LifeForm::OnClear);
		pLife->Add("&Random cells", this, &LifeForm::OnRandom)->SetShortcut(KEY_R, 0);
		pLife->AddSeparator();
		for(int iItem = 0; iItem < SPEED_COUNT; iItem++)
		{
			this->pSpeedItems[iItem] = pLife->Add(gSpeedNames[iItem], this, &LifeForm::OnSpeed);
		}
		pLife->Opening.Add(this, &LifeForm::OnMenuOpening);

		ContextMenu *pPatterns = this->Bar.Add("&Patterns");
		this->iPatterns = GameMath::Min(LifeView::PatternCount(), MAX_PATTERNS);
		for(int iItem = 0; iItem < this->iPatterns; iItem++)
		{
			this->pPatternItems[iItem] = pPatterns->Add(LifeView::PatternName(iItem), this, &LifeForm::OnPattern);
		}
		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&How to play", this, &LifeForm::OnHelp)->SetShortcut(KEY_F1, 0);
		pHelp->AddSeparator();
		pHelp->Add("&About " TOS_APP_NAME, this, &LifeForm::OnAbout);
		this->SetMainMenu(&this->Bar);

		this->SetStatusBar(&this->Status);
		this->iBluePanel = this->Status.AddPanel(88);
		this->iRedPanel = this->Status.AddPanel(88);
		this->iGenerationPanel = this->Status.AddPanel(144);

		this->iSpeed = GameMath::Clamp(this->Saved.Get("speed", 1), 0, SPEED_COUNT - 1);
		this->View.SetSpeed(this->iSpeed);
		this->View.SetBounds(0, MAINMENU_HEIGHT, LIFE_VIEW_WIDTH, LIFE_VIEW_HEIGHT);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.Changed.Add(this, &LifeForm::OnChanged);
		this->Add(&this->View);
		this->View.Focus();
		this->View.NewGame(GameMath::Clamp(this->Saved.Get("level", 0), 0, LIFE_LEVELS - 1));
		this->View.Start();
	}

private:
	void OnNew(Component *pSender)
	{
		this->bCounted = false;
		this->View.NewGame(this->View.Level());
	}

	void OnChanged(Component *pSender)
	{
		const uint uState = this->View.State();
		char sText[40];
		snprintf(sText, sizeof(sText), "Blue %d", this->View.Blue());
		this->Status.SetPanelText(this->iBluePanel, sText);
		snprintf(sText, sizeof(sText), "Red %d", this->View.Red());
		this->Status.SetPanelText(this->iRedPanel, sText);
		snprintf(sText, sizeof(sText), "Generation %d", this->View.Generation());
		this->Status.SetPanelText(this->iGenerationPanel, sText);

		const char *sHelp = "";
		switch(uState)
		{
			case LIFE_FREE: sHelp = this->View.IsAlive() ? "Space stops it." : "Draw with both mouse buttons. Space starts it."; break;
			case LIFE_PLAYER:
				sHelp = (this->View.HasAdded() && this->View.HasTaken()) ? "Click again or press Space to go on."
					: this->View.HasAdded() ? "Click a red cell to take it away." : this->View.HasTaken() ? "Click an empty square for a new cell."
					: "You are blue. Add a cell, and take a red one away.";
				break;
			case LIFE_COMPUTER: sHelp = "The turn of the computer."; break;
			case LIFE_GROWING: sHelp = "The next generation."; break;
			default: this->CountGame(uState); break;
		}
		this->Status.SetText(sHelp);
	}

	//The event can come more than once after the end.
	void CountGame(uint uState)
	{
		if(!this->bCounted)
		{
			this->bCounted = true;
			this->AddTo((uState == LIFE_WON) ? "won" : (uState == LIFE_LOST) ? "lost" : "draw");
		}
	}

	void AddTo(const char *sResult)
	{
		char sKey[APPSETTINGS_NAME_SIZE];
		snprintf(sKey, sizeof(sKey), "%s_%d", sResult, this->View.Level());
		this->Saved.Set(sKey, this->Saved.Get(sKey) + 1);
		this->Saved.Save();
	}

	void OnMenuOpening(Component *pSender)
	{
		for(int iItem = 0; iItem < LIFE_LEVELS; iItem++)
		{
			this->pLevelItems[iItem]->SetChecked(iItem == this->View.Level());
		}
		for(int iItem = 0; iItem < SPEED_COUNT; iItem++)
		{
			this->pSpeedItems[iItem]->SetChecked(iItem == this->iSpeed);
		}
	}

	//Starts a new game.
	void OnLevel(Component *pSender)
	{
		for(int iItem = 0; iItem < LIFE_LEVELS; iItem++)
		{
			if(pSender == this->pLevelItems[iItem])
			{
				this->bCounted = false;
				this->Saved.Set("level", iItem);
				this->Saved.Save();
				this->View.NewGame(iItem);
			}
		}
	}

	//Space is for both: it ends the turn, and it starts and stops the generator.
	void OnRun(Component *pSender)
	{
		if(this->View.State() == LIFE_FREE)
		{
			this->View.SetRunning(!this->View.IsAlive());
		}
		else{
			this->View.EndTurn();
		}
	}

	void OnStep(Component *pSender)
	{
		this->View.SetRunning(false);
		this->View.OneStep();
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
		this->View.SetSpeed(this->iSpeed);
		this->Saved.Set("speed", this->iSpeed);
		this->Saved.Save();
	}

	void OnPattern(Component *pSender)
	{
		for(int iItem = 0; iItem < this->iPatterns; iItem++)
		{
			if(pSender == this->pPatternItems[iItem])
			{
				this->View.SetPattern(iItem);
			}
		}
	}

	void OnRandom(Component *pSender)
	{
		this->View.FillRandom();
		this->View.SetRunning(true);
	}

	void OnClear(Component *pSender)
	{
		this->View.SetRunning(false);
		this->View.Clear();
	}

	void OnStatistics(Component *pSender)
	{
		char sText[200];
		sText[0] = '\0';
		for(int iLevel = 0; iLevel < LIFE_LEVELS; iLevel++)
		{
			static const char *gNames[LIFE_LEVELS] = { "Easy", "Hard", "Very hard" };
			static const char *gResults[3] = { "won", "lost", "draw" };
			int iCounts[3];
			for(int iResult = 0; iResult < 3; iResult++)
			{
				char sKey[APPSETTINGS_NAME_SIZE];
				snprintf(sKey, sizeof(sKey), "%s_%d", gResults[iResult], iLevel);
				iCounts[iResult] = this->Saved.Get(sKey);
			}
			const int iLength = strlen(sText);
			snprintf(sText + iLength, sizeof(sText) - iLength, "%s: %d won, %d lost, %d drawn\n", gNames[iLevel], iCounts[0], iCounts[1], iCounts[2]);
		}
		MessageBox::Show(this, sText, "Statistics");
	}

	void OnHint(Component *pSender) { this->View.Hint(); }
	void OnExit(Component *pSender) { this->Close(); }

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
		MessageBox::Show(this, "Cells live and die: one with two or three neighbors stays alive, and an\n"
			"empty square with exactly three gets a new cell, in the color that most\n"
			"of them have.\n\n"
			"You are blue and the computer is red. In your turn, click an empty square\n"
			"for a new blue cell and a red cell to take it away, then click again or\n"
			"press Space. The computer does the same, and the next generation comes.\n"
			"You win when no red cell is left. H displays a good turn. On Very hard, the\n"
			"computer sees your turn before it decides.\n\n"
			"The menus Life and Patterns are the generator, where the cells live on\n"
			"their own. Draw with the left and the right mouse button, and start and\n"
			"stop it with Space. F2 goes back to the game.", "How to play");
	}

	LifeView View;
	MainMenu Bar;
	StatusBar Status;
	MenuItem *pLevelItems[LIFE_LEVELS];
	MenuItem *pSpeedItems[SPEED_COUNT];
	MenuItem *pPatternItems[MAX_PATTERNS];
	MenuItem *pRunItem;
	int iPatterns;
	int iBluePanel;
	int iRedPanel;
	int iGenerationPanel;
	int iSpeed;
	bool bCounted;				//This game is in the statistics.
	AppSettings Saved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	LifeForm *pMain = new LifeForm(); //Too large for the stack.
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

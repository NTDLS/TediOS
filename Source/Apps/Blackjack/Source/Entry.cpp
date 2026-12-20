////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLACKJACK_ENTRY_CPP_
#define _BLACKJACK_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Blackjack, with a coach who knows the basic strategy and how to count cards. The money is only points.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "BlackjackView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUTTON_COUNT	7
#define BUTTON_WIDTH	92
#define BUTTON_GAP		12
#define BAR_HEIGHT		48

#define BUTTON_DEAL		2		//The index in gButtons.
#define BUTTON_ACTION	3		//The first of the ACTION_*, in the same order.

static const struct {
	const char *sText;
	uint uKey;
} gButtons[BUTTON_COUNT] = {
	{ "Bet -10", KEY_ARROWDOWN },
	{ "Bet +10", KEY_ARROWUP },
	{ "Deal", KEY_F2 },
	{ "Hit", KEY_H },
	{ "Stay", KEY_S },
	{ "Double", KEY_D },
	{ "Split", KEY_P }
};

static const int gDecks[] = { 1, 2, 4, 6, 8 };
#define DECK_CHOICES	((int)(sizeof(gDecks) / sizeof(gDecks[0])))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class BlackjackForm : public Form {
public:
	BlackjackForm(void) : View(&this->Rules), Saved("Blackjack")
	{
		this->iSession = 0;
		this->bCoach = this->Saved.Get("coach", 0) != 0;
		this->bCount = this->Saved.Get("count", 0) != 0;
		this->Rules.SetDecks(this->Saved.Get("decks", 6));
		this->SetText("Blackjack");
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMaximize(false);
		this->SetClientSize(BLACKJACK_WIDTH, MAINMENU_HEIGHT + BLACKJACK_HEIGHT + BAR_HEIGHT + STATUSBAR_HEIGHT);

		//The menu has the same as the buttons, for the keys.
		ContextMenu *pGame = this->Bar.Add("&Game");
		for(int iButton = 0; iButton < BUTTON_COUNT; iButton++)
		{
			this->pItems[iButton] = pGame->Add(gButtons[iButton].sText, this, &BlackjackForm::OnButton);
			this->pItems[iButton]->SetShortcut(gButtons[iButton].uKey, 0);
		}
		pGame->AddSeparator();
		pGame->Add("&Reset the winnings", this, &BlackjackForm::OnReset);
		pGame->Add("E&xit", this, &BlackjackForm::OnExit);

		ContextMenu *pOptions = this->Bar.Add("&Options");
		this->pCoachItem = pOptions->Add("&Teach the basic strategy", this, &BlackjackForm::OnCoach);
		this->pCountItem = pOptions->Add("Display the &count", this, &BlackjackForm::OnCount);
		pOptions->AddSeparator();
		for(int iItem = 0; iItem < DECK_CHOICES; iItem++)
		{
			char sText[24];
			snprintf(sText, sizeof(sText), "&%d deck%s", gDecks[iItem], (gDecks[iItem] == 1) ? "" : "s");
			this->pDeckItems[iItem] = pOptions->Add(sText, this, &BlackjackForm::OnDecks);
		}
		pOptions->Opening.Add(this, &BlackjackForm::OnOptionsOpening);
		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&How to play", this, &BlackjackForm::OnHelp)->SetShortcut(KEY_F1, 0);
		pHelp->AddSeparator();
		pHelp->Add("&About " TOS_APP_NAME, this, &BlackjackForm::OnAbout);
		this->SetMainMenu(&this->Bar);

		this->SetStatusBar(&this->Status);
		this->iBetPanel = this->Status.AddPanel(88);
		this->iSessionPanel = this->Status.AddPanel(136);
		this->iTotalPanel = this->Status.AddPanel(136);

		this->View.SetBounds(0, MAINMENU_HEIGHT, BLACKJACK_WIDTH, BLACKJACK_HEIGHT);
		this->View.DealerMoved.Add(this, &BlackjackForm::OnDealerMoved);
		this->Add(&this->View);
		const int iLeft = (BLACKJACK_WIDTH - BUTTON_COUNT * (BUTTON_WIDTH + BUTTON_GAP) + BUTTON_GAP) / 2;
		for(int iButton = 0; iButton < BUTTON_COUNT; iButton++)
		{
			Button *pButton = &this->Buttons[iButton];
			pButton->SetText(gButtons[iButton].sText);
			pButton->SetBounds(iLeft + iButton * (BUTTON_WIDTH + BUTTON_GAP), MAINMENU_HEIGHT + BLACKJACK_HEIGHT + 10, BUTTON_WIDTH, BAR_HEIGHT - 20);
			pButton->Click.Add(this, &BlackjackForm::OnButton);
			this->Add(pButton);
		}
		this->View.Focus();
	}

	int Run(void)
	{
		if(!this->View.LoadCards())
		{
			char sText[160];
			snprintf(sText, sizeof(sText), "The pictures of the cards, AppData\\Blackjack\\Cards.png:\n%s", this->View.ErrorText());
			MessageBox::Show(NULL, sText, "Blackjack", MB_OK, ICON_ERROR);
			return 1;
		}
		this->View.SetShowCount(this->bCount);
		this->ShowState("Choose your bet, then Deal.");
		return Application::Run(this);
	}

private:
	//After every change: the buttons that can be used, the numbers and what to do.
	void ShowState(const char *sText)
	{
		const uint uPhase = this->Rules.Phase();
		for(int iButton = 0; iButton < BUTTON_COUNT; iButton++)
		{
			const bool bEnabled = (iButton < BUTTON_ACTION) ? uPhase == PHASE_BET : this->Rules.Can((uint)(iButton - BUTTON_ACTION));
			this->Buttons[iButton].SetEnabled(bEnabled);
			this->pItems[iButton]->SetEnabled(bEnabled);
		}
		char sNumber[40];
		snprintf(sNumber, sizeof(sNumber), "Bet %d", this->Rules.Bet());
		this->Status.SetPanelText(this->iBetPanel, sNumber);
		snprintf(sNumber, sizeof(sNumber), "Session %d", this->iSession);
		this->Status.SetPanelText(this->iSessionPanel, sNumber);
		snprintf(sNumber, sizeof(sNumber), "All %d", this->Saved.Get("winnings"));
		this->Status.SetPanelText(this->iTotalPanel, sNumber);
		this->Status.SetText(sText);
		this->View.Refresh();
	}

	//The end of a deal, or what comes next. sBefore is what the coach says about the last decision.
	void ShowTurn(const char *sBefore)
	{
		char sText[120];
		if(this->Rules.Phase() == PHASE_BET)
		{
			const int iWon = this->Rules.Won();
			this->iSession += iWon;
			this->Saved.Set("winnings", this->Saved.Get("winnings") + iWon);
			this->Saved.Save();
			if(iWon)
			{
				snprintf(sText, sizeof(sText), "%sYou %s %d.", sBefore, (iWon > 0) ? "win" : "lose", GameMath::Abs(iWon));
			}
			else{
				snprintf(sText, sizeof(sText), "%sNobody wins.", sBefore);
			}
		}
		else{
			snprintf(sText, sizeof(sText), "%s%s", sBefore, (this->Rules.Phase() == PHASE_DEALER) ? "The dealer plays." : "Your turn.");
		}
		this->ShowState(sText);
	}

	void OnButton(Component *pSender)
	{
		int iButton = 0;
		while(pSender != &this->Buttons[iButton] && pSender != this->pItems[iButton])
		{
			iButton++;
		}
		if(iButton < BUTTON_DEAL)
		{
			this->Rules.ChangeBet(iButton ? BLACKJACK_BET_STEP : -BLACKJACK_BET_STEP);
			this->ShowState("Choose your bet, then Deal.");
		}
		else if(iButton == BUTTON_DEAL)
		{
			this->Rules.Deal();
			this->ShowTurn(this->Rules.WasShuffled() ? "The cards were shuffled. " : "");
		}
		else{
			static const char *gBook[] = { "hit", "stay", "double", "split" };
			const uint uAction = (uint)(iButton - BUTTON_ACTION);
			const uint uAdvice = this->Rules.Advice();
			char sCoach[64];
			sCoach[0] = '\0';
			if(this->bCoach && uAction != uAdvice)
			{
				snprintf(sCoach, sizeof(sCoach), "Better: %s. ", gBook[uAdvice]);
			}
			else if(this->bCoach)
			{
				strcpy(sCoach, "Right! ");
			}
			this->Rules.Do(uAction);
			this->ShowTurn(sCoach);
		}
	}

	void OnDealerMoved(Component *pSender)
	{
		if(this->Rules.Phase() == PHASE_BET)
		{
			this->ShowTurn("");
		}
	}

	void OnOptionsOpening(Component *pSender)
	{
		this->pCoachItem->SetChecked(this->bCoach);
		this->pCountItem->SetChecked(this->bCount);
		for(int iItem = 0; iItem < DECK_CHOICES; iItem++)
		{
			this->pDeckItems[iItem]->SetChecked(gDecks[iItem] == this->Rules.Decks());
			this->pDeckItems[iItem]->SetEnabled(this->Rules.Phase() == PHASE_BET);
		}
	}

	void OnCoach(Component *pSender)
	{
		this->bCoach = !this->bCoach;
		this->Saved.Set("coach", this->bCoach);
		this->Saved.Save();
	}

	void OnCount(Component *pSender)
	{
		this->bCount = !this->bCount;
		this->Saved.Set("count", this->bCount);
		this->Saved.Save();
		this->View.SetShowCount(this->bCount);
	}

	void OnDecks(Component *pSender)
	{
		for(int iItem = 0; iItem < DECK_CHOICES; iItem++)
		{
			if(pSender == this->pDeckItems[iItem])
			{
				this->Rules.SetDecks(gDecks[iItem]);
				this->Saved.Set("decks", gDecks[iItem]);
				this->Saved.Save();
				this->ShowState("New cards are in the shoe.");
			}
		}
	}

	void OnReset(Component *pSender)
	{
		this->iSession = 0;
		this->Saved.Set("winnings", 0);
		this->Saved.Save();
		this->ShowState("The winnings are 0 again.");
	}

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
		MessageBox::Show(this, "Get closer to 21 than the dealer, without going over it. Jacks, queens\n"
			"and kings are 10, and an ace is 1 or 11.\n\n"
			"Hit takes a card and Stay ends your hand. Double doubles the bet for\n"
			"exactly one more card. Split makes two hands of two equal cards.\n\n"
			"The dealer takes cards up to 16. An ace with a 10 is a blackjack, and\n"
			"pays 3 to 2. Equal hands win nothing.\n\n"
			"In the menu Options, the coach says after each decision if it was the\n"
			"best one. The count goes up with low cards and down with high ones:\n"
			"when it is high, the cards that are left are good for you.", "How to play");
	}

	BlackjackGame Rules;		//Before the view, which uses it.
	BlackjackView View;
	Button Buttons[BUTTON_COUNT];
	MainMenu Bar;
	StatusBar Status;
	MenuItem *pItems[BUTTON_COUNT];
	MenuItem *pCoachItem;
	MenuItem *pCountItem;
	MenuItem *pDeckItems[DECK_CHOICES];
	int iBetPanel;
	int iSessionPanel;
	int iTotalPanel;
	int iSession;
	bool bCoach;
	bool bCount;
	AppSettings Saved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	BlackjackForm *pMain = new BlackjackForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

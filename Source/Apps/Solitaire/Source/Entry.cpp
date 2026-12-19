////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOLITAIRE_ENTRY_CPP_
#define _SOLITAIRE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Solitaire: Klondike, with one or three cards at a time.

        SOLITAIRE           Starts with any game.
        SOLITAIRE <number>  Starts with this game: the same number always has the same cards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "TableView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_GAME_NUMBER		999999

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SolitaireForm : public Form {
public:
	SolitaireForm(void) : Saved("Solitaire")
	{
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMaximize(false);
		this->iDrawCount = (this->Saved.Get("draw", 1) == 3) ? 3 : 1;

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New", this, &SolitaireForm::OnNew)->SetShortcut(KEY_F2, 0);
		pGame->Add("&Same game again", this, &SolitaireForm::OnAgain);
		pGame->Add("Game n&umber...", this, &SolitaireForm::OnNumber)->SetShortcut(KEY_G, KEYMOD_CTRL);
		pGame->AddSeparator();
		this->pDrawOne = pGame->Add("Draw &one card", this, &SolitaireForm::OnDrawCount);
		this->pDrawThree = pGame->Add("Draw &three cards", this, &SolitaireForm::OnDrawCount);
		pGame->AddSeparator();
		pGame->Add("Stat&istics...", this, &SolitaireForm::OnStatistics);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &SolitaireForm::OnExit);

		ContextMenu *pMove = this->Bar.Add("&Move");
		this->pUndo = pMove->Add("&Undo", this, &SolitaireForm::OnUndo);
		this->pUndo->SetShortcut(KEY_Z, KEYMOD_CTRL);
		pMove->Add("&Draw", this, &SolitaireForm::OnDraw)->SetShortcut(KEY_SPACE, 0);
		pMove->Add("All to the &foundations", this, &SolitaireForm::OnMoveUp)->SetShortcut(KEY_F, KEYMOD_CTRL);
		pMove->Opening.Add(this, &SolitaireForm::OnMoveOpening);

		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&How to play", this, &SolitaireForm::OnHelp)->SetShortcut(KEY_F1, 0);

		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->iScorePanel = this->Status.AddPanel(112);
		this->iTimePanel = this->Status.AddPanel(72);
		this->SetClientSize(TABLE_WIDTH, TABLE_HEIGHT + MAINMENU_HEIGHT + STATUSBAR_HEIGHT);
		this->Table.SetBounds(0, MAINMENU_HEIGHT, TABLE_WIDTH, TABLE_HEIGHT);
		this->Table.Changed.Add(this, &SolitaireForm::OnChanged);
		this->Table.Won.Add(this, &SolitaireForm::OnWon);
		this->Add(&this->Table);
		this->Table.Focus();

		this->Clock.Tick.Add(this, &SolitaireForm::OnClock);
		this->Clock.Start();
	}

	//Deals the first game. False if the pictures of the cards are missing.
	bool Start(int iNumber)
	{
		if(!this->Table.LoadCards())
		{
			char sText[160];
			snprintf(sText, sizeof(sText), "The pictures of the cards, AppData\\Solitaire\\Cards.png:\n%s", this->Table.Cards()->ErrorText());
			MessageBox::Show(NULL, sText, "Solitaire", MB_OK, ICON_ERROR);
			return false;
		}
		this->StartGame((iNumber > 0) ? iNumber : this->AnyNumber());
		return true;
	}

private:
	int AnyNumber(void) { return this->Dice.Range(1, MAX_GAME_NUMBER); }

	void StartGame(int iNumber)
	{
		this->iNumber = iNumber;
		this->bCounted = false;
		char sTitle[40];
		snprintf(sTitle, sizeof(sTitle), "Solitaire - Game %d", iNumber);
		this->SetText(sTitle);
		this->pDrawOne->SetChecked(this->iDrawCount == 1);
		this->pDrawThree->SetChecked(this->iDrawCount == 3);
		this->Table.Deal((uint)iNumber, this->iDrawCount);
	}

	void ShowTime(void)
	{
		char sText[32];
		const int iSeconds = this->Table.Seconds();
		snprintf(sText, sizeof(sText), "%d:%02d", iSeconds / 60, iSeconds % 60);
		this->Status.SetPanelText(this->iTimePanel, sText);
	}

	//A card was moved: the score, and the first move makes it a game that counts.
	void OnChanged(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "Score %d", this->Table.Game()->Score());
		this->Status.SetPanelText(this->iScorePanel, sText);
		snprintf(sText, sizeof(sText), "%d moves", this->Table.Game()->Moves());
		this->Status.SetText(sText);
		this->ShowTime();
		if(!this->bCounted && this->Table.Game()->Moves() > 0)
		{
			this->bCounted = true;
			this->Saved.Set("played", this->Saved.Get("played") + 1);
			this->Saved.Save();
		}
	}

	//Keeps the score and the time when they are the best so far. The cards jump meanwhile, so there is no message box.
	void OnWon(Component *pSender)
	{
		const int iScore = this->Table.Game()->Score();
		const int iSeconds = this->Table.Seconds();
		const bool bBestTime = iSeconds < this->Saved.Get("best_time", 1000000);
		this->Saved.Set("won", this->Saved.Get("won") + 1);
		this->Saved.Set("best_score", GameMath::Max(iScore, this->Saved.Get("best_score")));
		if(bBestTime)
		{
			this->Saved.Set("best_time", iSeconds);
		}
		this->Saved.Save();
		this->Status.SetText(bBestTime ? "You won, in the best time so far! F2 starts a new game." : "You won! F2 starts a new game.");
	}

	void OnClock(Component *pSender) { this->ShowTime(); }
	void OnNew(Component *pSender) { this->StartGame(this->AnyNumber()); }
	void OnAgain(Component *pSender) { this->StartGame(this->iNumber); }
	void OnUndo(Component *pSender) { this->Table.Undo(); }
	void OnDraw(Component *pSender) { this->Table.Draw(); }
	void OnMoveUp(Component *pSender) { this->Table.MoveAllUp(); }
	void OnExit(Component *pSender) { this->Close(); }
	void OnMoveOpening(Component *pSender) { this->pUndo->SetEnabled(this->Table.Game()->CanUndo() && !this->Table.Game()->IsWon()); }

	void OnNumber(Component *pSender)
	{
		char sNumber[12];
		snprintf(sNumber, sizeof(sNumber), "%d", this->iNumber);
		if(InputBox::Show(this, "Game number", "A number from 1 to 999999:", sNumber, sizeof(sNumber)))
		{
			const int iNumber = atoi(sNumber);
			if(iNumber < 1 || iNumber > MAX_GAME_NUMBER)
			{
				MessageBox::Show(this, "There is no game with that number.", "Game number", MB_OK, ICON_WARNING);
				return;
			}
			this->StartGame(iNumber);
		}
	}

	//Another number of cards only makes sense from the start: deals the same game again.
	void OnDrawCount(Component *pSender)
	{
		const int iCount = (pSender == this->pDrawThree) ? 3 : 1;
		if(iCount != this->iDrawCount)
		{
			this->iDrawCount = iCount;
			this->Saved.Set("draw", iCount);
			this->Saved.Save();
			this->StartGame(this->iNumber);
		}
	}

	void OnStatistics(Component *pSender)
	{
		const int iPlayed = this->Saved.Get("played");
		const int iWon = this->Saved.Get("won");
		const int iTime = this->Saved.Get("best_time", 0);
		char sText[200];
		snprintf(sText, sizeof(sText), "Games played: %d\nGames won: %d (%d%%)\nBest score: %d\nBest time: %d:%02d", iPlayed, iWon,
			iPlayed ? iWon * 100 / iPlayed : 0, this->Saved.Get("best_score"), iTime / 60, iTime % 60);
		MessageBox::Show(this, sText, "Statistics");
	}

	void OnHelp(Component *pSender)
	{
		MessageBox::Show(this, "Build each suit on its place at the top right, from the ace to the king.\n\n"
			"The columns go down, with red on black and black on red. Drag a card\n"
			"with all cards on top of it. Only a king goes on an empty column.\n\n"
			"Click the cards at the top left for the next ones. A double click puts\n"
			"a card on its suit. Space draws, Ctrl+Z takes back a move.", "How to play");
	}

	TableView Table;
	MainMenu Bar;
	StatusBar Status;
	Timer Clock;
	MenuItem *pDrawOne;
	MenuItem *pDrawThree;
	MenuItem *pUndo;
	int iScorePanel;
	int iTimePanel;
	int iNumber;			//Of this game.
	int iDrawCount;
	bool bCounted;			//This game is in the statistics.
	GameData Saved;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ProgramMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	SolitaireForm *pMain = new SolitaireForm(); //Too large for the stack.
	const int iResult = pMain->Start(atoi(GetArguments())) ? Application::Run(pMain) : 1;
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

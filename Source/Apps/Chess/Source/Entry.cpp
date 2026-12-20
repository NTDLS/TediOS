////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHESS_ENTRY_CPP_
#define _CHESS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Chess, against the computer or for two players.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "ChessView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *gLevelNames[CHESS_LEVELS] = { "&Beginner", "&Easy", "&Medium", "&Hard" };

static const struct {
	const char *sText;
	uint uComputer;				//The side it plays.
} gSides[] = {
	{ "Play &white", SIDE_BLACK },
	{ "Play blac&k", SIDE_WHITE },
	{ "&Two players", SIDE_NONE }
};
#define SIDE_COUNT		((int)(sizeof(gSides) / sizeof(gSides[0])))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ChessForm : public Form {
public:
	ChessForm(void) : Saved("Chess")
	{
		this->iSide = GameMath::Clamp(this->Saved.Get("side", 0), 0, SIDE_COUNT - 1);
		this->bCounted = false;
		this->SetText("Chess");
		this->SetMinimumSize(420, 340);
		this->SetClientSize(CHESS_VIEW_WIDTH, MAINMENU_HEIGHT + CHESS_VIEW_HEIGHT + STATUSBAR_HEIGHT);

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New", this, &ChessForm::OnNew)->SetShortcut(KEY_F2, 0);
		pGame->AddSeparator();
		for(int iItem = 0; iItem < SIDE_COUNT; iItem++)
		{
			this->pSideItems[iItem] = pGame->Add(gSides[iItem].sText, this, &ChessForm::OnSide);
		}
		pGame->AddSeparator();
		pGame->Add("&Statistics...", this, &ChessForm::OnStatistics);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &ChessForm::OnExit);
		pGame->Opening.Add(this, &ChessForm::OnMenuOpening);

		ContextMenu *pLevel = this->Bar.Add("&Level");
		for(int iItem = 0; iItem < CHESS_LEVELS; iItem++)
		{
			this->pLevelItems[iItem] = pLevel->Add(gLevelNames[iItem], this, &ChessForm::OnLevel);
		}
		pLevel->Opening.Add(this, &ChessForm::OnMenuOpening);

		ContextMenu *pMove = this->Bar.Add("&Move");
		pMove->Add("&Take back", this, &ChessForm::OnTakeBack)->SetShortcut(KEY_Z, KEYMOD_CTRL);
		pMove->Add("&Hint", this, &ChessForm::OnHint)->SetShortcut(KEY_H, 0);
		pMove->Add("&Flip the board", this, &ChessForm::OnFlip)->SetShortcut(KEY_F, 0);
		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&How to play", this, &ChessForm::OnHelp)->SetShortcut(KEY_F1, 0);
		pHelp->AddSeparator();
		pHelp->Add("&About " TOS_APP_NAME, this, &ChessForm::OnAbout);
		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->iLevelPanel = this->Status.AddPanel(112);

		this->View.SetBounds(0, MAINMENU_HEIGHT, CHESS_VIEW_WIDTH, CHESS_VIEW_HEIGHT);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.Changed.Add(this, &ChessForm::OnChanged);
		this->Add(&this->View);
		this->View.Focus();
	}

	int Run(void)
	{
		if(!this->View.LoadPieces())
		{
			char sText[160];
			snprintf(sText, sizeof(sText), "The pictures of the pieces, AppData\\Chess\\Pieces.png:\n%s", this->View.ErrorText());
			MessageBox::Show(NULL, sText, "Chess", MB_OK, ICON_ERROR);
			return 1;
		}
		this->View.SetLevel(GameMath::Clamp(this->Saved.Get("level", 1), 0, CHESS_LEVELS - 1));
		this->OnNew(NULL);
		this->View.Start();
		return Application::Run(this);
	}

private:
	void OnNew(Component *pSender)
	{
		this->bCounted = false;
		this->View.NewGame(gSides[this->iSide].uComputer, this->View.Level());
	}

	//Whose turn it is, or how the game ended.
	void OnChanged(Component *pSender)
	{
		static const char *gEnds[] = { "", "", "Stalemate: a draw.", "A draw: 50 moves without a pawn or a capture.",
			"A draw: the same position for the third time.", "A draw: nobody can win with these pieces." };
		const uint uState = this->View.State();
		const bool bBlack = this->View.Side() == SIDE_BLACK;
		const bool bAlone = this->View.Computer() == SIDE_NONE;
		char sText[96];
		if(uState == STATE_CHECKMATE)
		{
			const bool bPlayerWon = this->View.Side() == this->View.Computer();
			snprintf(sText, sizeof(sText), "Checkmate! %s", bAlone ? (bBlack ? "White wins." : "Black wins.") : bPlayerWon ? "You win." : "The computer wins.");
			this->CountGame(bPlayerWon ? "won" : "lost");
		}
		else if(uState != STATE_PLAYING)
		{
			strcpy(sText, gEnds[uState]);
			this->CountGame("draw");
		}
		else if(this->View.IsThinking())
		{
			strcpy(sText, "The computer thinks...");
		}
		else{
			snprintf(sText, sizeof(sText), "%s%s", bAlone ? (bBlack ? "Black to move." : "White to move.") : "Your move.", this->View.InCheck() ? " Check!" : "");
		}
		this->Status.SetText(sText);
		this->Status.SetPanelText(this->iLevelPanel, bAlone ? "Two players" : gLevelNames[this->View.Level()] + 1);
	}

	//Once for each game against the computer. Taking back the last move does not count it again.
	void CountGame(const char *sResult)
	{
		if(this->bCounted || this->View.Computer() == SIDE_NONE)
		{
			return;
		}
		this->bCounted = true;
		char sKey[APPSETTINGS_NAME_SIZE];
		snprintf(sKey, sizeof(sKey), "%s_%d", sResult, this->View.Level());
		this->Saved.Set(sKey, this->Saved.Get(sKey) + 1);
		this->Saved.Save();
	}

	void OnMenuOpening(Component *pSender)
	{
		for(int iItem = 0; iItem < SIDE_COUNT; iItem++)
		{
			this->pSideItems[iItem]->SetChecked(iItem == this->iSide);
		}
		for(int iItem = 0; iItem < CHESS_LEVELS; iItem++)
		{
			this->pLevelItems[iItem]->SetChecked(iItem == this->View.Level());
		}
	}

	//Starts a new game.
	void OnSide(Component *pSender)
	{
		for(int iItem = 0; iItem < SIDE_COUNT; iItem++)
		{
			if(pSender == this->pSideItems[iItem])
			{
				this->iSide = iItem;
			}
		}
		this->Saved.Set("side", this->iSide);
		this->Saved.Save();
		this->OnNew(NULL);
	}

	//Also in the middle of a game.
	void OnLevel(Component *pSender)
	{
		for(int iItem = 0; iItem < CHESS_LEVELS; iItem++)
		{
			if(pSender == this->pLevelItems[iItem])
			{
				this->View.SetLevel(iItem);
			}
		}
		this->Saved.Set("level", this->View.Level());
		this->Saved.Save();
		this->OnChanged(NULL);
	}

	void OnStatistics(Component *pSender)
	{
		char sText[256];
		strcpy(sText, "Against the computer:\n");
		for(int iLevel = 0; iLevel < CHESS_LEVELS; iLevel++)
		{
			static const char *gResults[3] = { "won", "lost", "draw" };
			int iCounts[3];
			for(int iResult = 0; iResult < 3; iResult++)
			{
				char sKey[APPSETTINGS_NAME_SIZE];
				snprintf(sKey, sizeof(sKey), "%s_%d", gResults[iResult], iLevel);
				iCounts[iResult] = this->Saved.Get(sKey);
			}
			const int iLength = strlen(sText);
			snprintf(sText + iLength, sizeof(sText) - iLength, "\n%s: %d won, %d lost, %d drawn", gLevelNames[iLevel] + 1, iCounts[0], iCounts[1], iCounts[2]);
		}
		MessageBox::Show(this, sText, "Statistics");
	}

	void OnTakeBack(Component *pSender) { this->View.TakeBack(); }
	void OnHint(Component *pSender) { this->View.Hint(); }
	void OnFlip(Component *pSender) { this->View.Flip(); }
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
		MessageBox::Show(this, "Drag a piece, or click it and then the square where it goes. The dots\n"
			"display where it can go.\n\n"
			"To castle, move the king two squares towards the rook. A pawn that\n"
			"gets to the other side becomes the piece that you choose.\n\n"
			"Ctrl+Z takes back your last move with the answer to it, H displays a\n"
			"good move and F turns the board around. The level can be changed at\n"
			"any time. On Hard, the computer thinks for 4 seconds.", "How to play");
	}

	ChessView View;
	MainMenu Bar;
	StatusBar Status;
	MenuItem *pSideItems[SIDE_COUNT];
	MenuItem *pLevelItems[CHESS_LEVELS];
	int iLevelPanel;
	int iSide;					//The index in gSides.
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
	ChessForm *pMain = new ChessForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

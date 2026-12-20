////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MAZE_ENTRY_CPP_
#define _MAZE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Maze: find the key and the way out, seen through the eyes of the player. MazeMap has the walls, MazeWorld the rules,
        MazeRenderer the drawing, and MazeView the keyboard, the mouse and the display.

        MAZE            Starts with any maze.
        MAZE <number>   Starts with this one: the same number always has the same levels.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Game/Game.h"
#include "MazeView.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_MAZE_NUMBER		999999

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MazeForm : public Form {
public:
	MazeForm(void) : Saved("Maze")
	{
		this->SetText("Maze");

		ContextMenu *pGame = this->Bar.Add("&Game");
		pGame->Add("&New", this, &MazeForm::OnNew)->SetShortcut(KEY_F2, 0);
		pGame->Add("&Same maze again", this, &MazeForm::OnAgain)->SetShortcut(KEY_F3, 0);
		pGame->AddSeparator();
		this->pMapItem = pGame->Add("&Map", this, &MazeForm::OnMap);
		pGame->AddSeparator();
		pGame->Add("E&xit", this, &MazeForm::OnExit);
		pGame->Opening.Add(this, &MazeForm::OnOpening);

		ContextMenu *pHelp = this->Bar.Add("&Help");
		pHelp->Add("&About " TOS_APP_NAME, this, &MazeForm::OnAbout);

		this->SetMainMenu(&this->Bar);
		this->SetStatusBar(&this->Status);
		this->iFramesPanel = this->Status.AddPanel(72);
		this->SetClientSize(MAZE_VIEW_WIDTH, MAZE_VIEW_HEIGHT + MAINMENU_HEIGHT + STATUSBAR_HEIGHT);
		this->SetMinimumSize(MAZE_VIEW_WIDTH / 2, MAZE_VIEW_HEIGHT / 2);
		this->View.SetBounds(0, MAINMENU_HEIGHT, MAZE_VIEW_WIDTH, MAZE_VIEW_HEIGHT);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.GameOver.Add(this, &MazeForm::OnProgress);
		this->View.LevelDone.Add(this, &MazeForm::OnProgress);
		this->Add(&this->View);
		this->View.Focus();

		this->Second.Tick.Add(this, &MazeForm::OnSecond);
		this->Second.Start();
	}

	//Displays the first maze. False if the pictures are missing.
	bool Start(int iNumber)
	{
		if(!this->View.Load())
		{
			char sText[160];
			snprintf(sText, sizeof(sText), "The pictures in AppData\\Maze:\n%s", this->View.ErrorText());
			MessageBox::Show(NULL, sText, "Maze", MB_OK, ICON_ERROR);
			return false;
		}
		this->StartGame((iNumber > 0) ? iNumber : this->AnyNumber());
		this->View.Start();
		return true;
	}

private:
	int AnyNumber(void) { return this->Dice.Range(1, MAX_MAZE_NUMBER); }

	void StartGame(int iNumber)
	{
		this->iNumber = iNumber;
		this->View.NewGame((uint)iNumber);
		this->ShowBest();
	}

	void ShowBest(void)
	{
		char sText[80];
		snprintf(sText, sizeof(sText), "Maze %d - best score %d, best level %d", this->iNumber, this->Saved.Get("best_score"),
			this->Saved.Get("best_level", 1));
		this->Status.SetText(sText);
	}

	//After every level and at the end, so that a score is not lost when the window is closed.
	void OnProgress(Component *pSender)
	{
		MazeWorld *pWorld = this->View.World();
		if(pWorld->Score() > this->Saved.Get("best_score") || pWorld->Level() > this->Saved.Get("best_level", 1))
		{
			this->Saved.Set("best_score", GameMath::Max(pWorld->Score(), this->Saved.Get("best_score")));
			this->Saved.Set("best_level", GameMath::Max(pWorld->Level(), this->Saved.Get("best_level", 1)));
			this->Saved.Save();
			this->ShowBest();
		}
	}

	void OnSecond(Component *pSender)
	{
		char sText[16];
		snprintf(sText, sizeof(sText), "%d fps", this->View.FramesPerSecond());
		this->Status.SetPanelText(this->iFramesPanel, sText);
	}

	void OnNew(Component *pSender) { this->StartGame(this->AnyNumber()); }
	void OnAgain(Component *pSender) { this->StartGame(this->iNumber); }
	void OnMap(Component *pSender) { this->View.ToggleMap(); }
	void OnOpening(Component *pSender) { this->pMapItem->SetChecked(this->View.IsMapShown()); }
	void OnExit(Component *pSender) { this->Close(); }

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}


	MazeView View;
	MainMenu Bar;
	StatusBar Status;
	Timer Second;
	MenuItem *pMapItem;
	int iFramesPanel;
	int iNumber;			//Of this maze.
	AppSettings Saved;
	Random Dice;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	MazeForm *pMain = new MazeForm(); //Too large for the stack.
	const int iResult = pMain->Start(atoi(GetArguments())) ? Application::Run(pMain) : 1;
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

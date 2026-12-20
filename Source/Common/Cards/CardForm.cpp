////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CARDS_CARDFORM_CPP_
#define _CARDS_CARDFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of CardForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "CardForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NO_BEST_TIME	1000000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CardForm::CardForm(const CARDFORM *pInfo, CardGame *pRules) : Table(pRules, pInfo->iWidth, pInfo->iHeight), Saved(pInfo->sName)
{
	this->pInfo = pInfo;
	this->pRules = pRules;
	this->pClick = NULL;
	this->iNumber = 1;
	this->iOption = 0;
	this->bCounted = false;
	this->SetBorderStyle(FORMBORDER_FIXED);
	this->SetCanMaximize(false);

	ContextMenu *pGame = this->Bar.Add("&Game");
	pGame->Add("&New", this, &CardForm::OnNew)->SetShortcut(KEY_F2, 0);
	pGame->Add("&Same game again", this, &CardForm::OnAgain);
	pGame->Add("Game n&umber...", this, &CardForm::OnNumber)->SetShortcut(KEY_G, KEYMOD_CTRL);
	pGame->AddSeparator();
	for(int iItem = 0; iItem < pInfo->iOptions; iItem++)
	{
		this->pOptionItems[iItem] = pGame->Add(pInfo->pOptions[iItem].sMenu, this, &CardForm::OnChooseOption);
		if(this->Saved.Get(pInfo->sOption, pInfo->pOptions[0].iValue) == pInfo->pOptions[iItem].iValue)
		{
			this->iOption = iItem;
		}
	}
	if(pInfo->iOptions)
	{
		pGame->AddSeparator();
	}
	pGame->Add("S&tatistics...", this, &CardForm::OnStatistics);
	pGame->AddSeparator();
	pGame->Add("E&xit", this, &CardForm::OnExit);

	ContextMenu *pMove = this->Bar.Add("&Move");
	this->pUndo = pMove->Add("&Undo", this, &CardForm::OnUndo);
	this->pUndo->SetShortcut(KEY_Z, KEYMOD_CTRL);
	if(pInfo->sClick)
	{
		this->pClick = pMove->Add(pInfo->sClick, this, &CardForm::OnClickPile);
		this->pClick->SetShortcut(KEY_SPACE, 0);
	}
	if(pInfo->bMoveUp)
	{
		pMove->Add("All to the &foundations", this, &CardForm::OnMoveUp)->SetShortcut(KEY_F, KEYMOD_CTRL);
	}
	pMove->Opening.Add(this, &CardForm::OnMoveOpening);

	this->pHelpMenu = this->Bar.Add("&Help");
	this->pHelpMenu->Add("&How to play", this, &CardForm::OnHelp)->SetShortcut(KEY_F1, 0);

	this->SetMainMenu(&this->Bar);
	this->SetStatusBar(&this->Status);
	this->iScorePanel = this->Status.AddPanel(112);
	this->iTimePanel = this->Status.AddPanel(72);
	this->SetClientSize(pInfo->iWidth, pInfo->iHeight + MAINMENU_HEIGHT + STATUSBAR_HEIGHT);
	this->Table.SetBounds(0, MAINMENU_HEIGHT, pInfo->iWidth, pInfo->iHeight);
	this->Table.Changed.Add(this, &CardForm::OnChanged);
	this->Table.Won.Add(this, &CardForm::OnWon);
	this->Add(&this->Table);
	this->Table.Focus();

	this->Clock.Tick.Add(this, &CardForm::OnClock);
	this->Clock.Start();
}

int CardForm::Run(void)
{
	if(!this->Table.LoadCards(this->pInfo->sName))
	{
		char sText[160];
		snprintf(sText, sizeof(sText), "The pictures of the cards, AppData\\%s\\Cards.png:\n%s", this->pInfo->sName, this->Table.ErrorText());
		MessageBox::Show(NULL, sText, this->pInfo->sTitle, MB_OK, ICON_ERROR);
		return 1;
	}
	const int iNumber = atoi(GetArguments());
	this->StartGame((iNumber > 0) ? iNumber : this->AnyNumber());
	return Application::Run(this);
}

const char *CardForm::Key(const char *sName)
{
	snprintf(this->sKey, sizeof(this->sKey), "%s%s", this->pInfo->iOptions ? this->pInfo->pOptions[this->iOption].sPrefix : "", sName);
	return this->sKey;
}

void CardForm::StartGame(int iNumber)
{
	this->iNumber = iNumber;
	this->bCounted = false;
	char sTitle[64];
	snprintf(sTitle, sizeof(sTitle), "%s - Game %d", this->pInfo->sTitle, iNumber);
	this->SetText(sTitle);
	for(int iItem = 0; iItem < this->pInfo->iOptions; iItem++)
	{
		this->pOptionItems[iItem]->SetChecked(iItem == this->iOption);
	}
	if(this->pInfo->iOptions)
	{
		this->OnOption(this->pInfo->pOptions[this->iOption].iValue);
	}
	this->Table.Deal((uint)iNumber);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CardForm::ShowTime(void)
{
	char sText[32];
	const int iSeconds = this->Table.Seconds();
	snprintf(sText, sizeof(sText), "%d:%02d", iSeconds / 60, iSeconds % 60);
	this->Status.SetPanelText(this->iTimePanel, sText);
}

void CardForm::StatusText(char *sOut, uint uSize)
{
	snprintf(sOut, uSize, (this->pRules->Moves() == 1) ? "%d move" : "%d moves", this->pRules->Moves());
}

//A card was moved: the score, and the first move makes it a game that counts.
void CardForm::OnChanged(Component *pSender)
{
	char sText[128];
	snprintf(sText, sizeof(sText), "Score %d", this->pRules->Score());
	this->Status.SetPanelText(this->iScorePanel, sText);
	if(!this->pRules->IsWon() && this->pRules->IsLost())
	{
		strcpy(sText, "No moves are left. F2 starts a new game, Ctrl+Z takes back a move.");
	}
	else{
		this->StatusText(sText, sizeof(sText));
	}
	this->Status.SetText(sText);
	this->ShowTime();
	if(!this->bCounted && this->pRules->Moves() > 0)
	{
		this->bCounted = true;
		this->Saved.Set(this->Key("played"), this->Saved.Get(this->Key("played")) + 1);
		this->Saved.Save();
	}
}

//Keeps the score and the time when they are the best so far. The cards jump meanwhile, so there is no message box.
void CardForm::OnWon(Component *pSender)
{
	const int iSeconds = this->Table.Seconds();
	const bool bBestTime = iSeconds < this->Saved.Get(this->Key("best_time"), NO_BEST_TIME);
	const int iWon = this->Saved.Get(this->Key("won"));
	if(!iWon || this->pRules->Score() > this->Saved.Get(this->Key("best_score")))
	{
		this->Saved.Set(this->Key("best_score"), this->pRules->Score());
	}
	this->Saved.Set(this->Key("won"), iWon + 1);
	if(bBestTime)
	{
		this->Saved.Set(this->Key("best_time"), iSeconds);
	}
	this->Saved.Save();
	this->Status.SetText(bBestTime ? "You won, in the best time so far! F2 starts a new game." : "You won! F2 starts a new game.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CardForm::OnNumber(Component *pSender)
{
	char sNumber[12];
	snprintf(sNumber, sizeof(sNumber), "%d", this->iNumber);
	if(InputBox::Show(this, "Game number", "A number from 1 to 999999:", sNumber, sizeof(sNumber)))
	{
		const int iNumber = atoi(sNumber);
		if(iNumber < 1 || iNumber > CARDFORM_MAX_NUMBER)
		{
			MessageBox::Show(this, "There is no game with that number.", "Game number", MB_OK, ICON_WARNING);
			return;
		}
		this->StartGame(iNumber);
	}
}

//Another way to play only makes sense from the start: deals the same game again.
void CardForm::OnChooseOption(Component *pSender)
{
	for(int iItem = 0; iItem < this->pInfo->iOptions; iItem++)
	{
		if(pSender == this->pOptionItems[iItem] && iItem != this->iOption)
		{
			this->iOption = iItem;
			this->Saved.Set(this->pInfo->sOption, this->pInfo->pOptions[iItem].iValue);
			this->Saved.Save();
			this->StartGame(this->iNumber);
			return;
		}
	}
}

void CardForm::OnStatistics(Component *pSender)
{
	const int iPlayed = this->Saved.Get(this->Key("played"));
	const int iWon = this->Saved.Get(this->Key("won"));
	const int iScore = this->Saved.Get(this->Key("best_score"));
	const int iTime = this->Saved.Get(this->Key("best_time"));
	char sText[200];
	snprintf(sText, sizeof(sText), "Games played: %d\nGames won: %d (%d%%)\nBest score: %d\nBest time: %d:%02d", iPlayed, iWon,
		iPlayed ? iWon * 100 / iPlayed : 0, iScore, iTime / 60, iTime % 60);
	MessageBox::Show(this, sText, "Statistics");
}

void CardForm::OnMoveOpening(Component *pSender)
{
	this->pUndo->SetEnabled(this->pRules->CanUndo() && !this->pRules->IsWon());
	if(this->pClick)
	{
		this->pClick->SetEnabled(this->pRules->CanClick(this->pInfo->iClickPile) && !this->pRules->IsWon());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

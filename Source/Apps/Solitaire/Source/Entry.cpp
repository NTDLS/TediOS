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
#include "../../../Common/Cards/Cards.h"
#include "Klondike.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const CARDOPTION gOptions[] = {
	{ "Draw &one card", 1, "" },
	{ "Draw &three cards", 3, "" }
};

static const CARDFORM gSolitaire = {
	"Solitaire", "Solitaire",
	"Build each suit on its place at the top right, from the ace to the king.\n\n"
	"The columns go down, with red on black and black on red. Drag a card\n"
	"with all cards on top of it. Only a king goes on an empty column.\n\n"
	"Click the cards at the top left for the next ones. A double click puts\n"
	"a card on its suit. Space draws, Ctrl+Z takes back a move.",
	TABLE_WIDTH(7), 570,
	"draw", gOptions, 2,
	"&Draw", PILE_STOCK, true
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SolitaireForm : public CardForm {
public:
	SolitaireForm(void) : CardForm(&gSolitaire, &this->Rules)
	{
		this->pHelpMenu->AddSeparator();
		this->pHelpMenu->Add("&About " TOS_APP_NAME, this, &SolitaireForm::OnAbout);

		this->Table.SetPlace(PILE_STOCK, TABLE_GAP, TABLE_GAP, FRAME_EMPTY);
		this->Table.SetPlace(PILE_WASTE, TABLE_GAP + TABLE_STEP, TABLE_GAP, FRAME_EMPTY);
		this->Table.SetFan(PILE_WASTE);
		for(int iSuit = 0; iSuit < 4; iSuit++)
		{
			this->Table.SetPlace(PILE_FOUNDATION + iSuit, TABLE_GAP + (3 + iSuit) * TABLE_STEP, TABLE_GAP, FRAME_FOUNDATION + iSuit);
			this->Table.SetGoal(PILE_FOUNDATION + iSuit);
		}
		for(int iColumn = 0; iColumn < 7; iColumn++)
		{
			this->Table.SetPlace(PILE_COLUMN + iColumn, TABLE_GAP + iColumn * TABLE_STEP, 2 * TABLE_GAP + CARD_HEIGHT, FRAME_EMPTY);
			this->Table.SetColumn(PILE_COLUMN + iColumn, gSolitaire.iHeight - TABLE_GAP);
		}
	}

protected:
	virtual void OnOption(int iValue) { this->Rules.SetDrawCount(iValue); }

private:
	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	Klondike Rules;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	SolitaireForm *pMain = new SolitaireForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

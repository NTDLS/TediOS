////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SPIDER_ENTRY_CPP_
#define _SPIDER_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Spider Solitaire, with one, two or four suits.

        SPIDER           Starts with any game.
        SPIDER <number>  Starts with this game: the same number always has the same cards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Cards/Cards.h"
#include "SpiderGame.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const CARDOPTION gOptions[] = {
	{ "&One suit", 1, "one_" },
	{ "&Two suits", 2, "two_" },
	{ "&Four suits", 4, "four_" }
};

static const CARDFORM gSpider = {
	"Spider", "Spider Solitaire",
	"Put all cards of a suit in order, from the king down to the ace. A\n"
	"complete suit leaves the table. Eight of them win the game.\n\n"
	"A card goes on the next higher one of any suit, but only cards of the\n"
	"same suit can move together. Any card goes on an empty column.\n\n"
	"Click the cards at the top left or press Space for a new card on every\n"
	"column. No column may be empty then.\n\n"
	"The score starts at 500. A move costs 1, and a suit brings 100.",
	TABLE_WIDTH(10), 600,
	"suits", gOptions, 3,
	"&Deal", PILE_STOCK, false
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SpiderForm : public CardForm {
public:
	SpiderForm(void) : CardForm(&gSpider, &this->Rules)
	{
		this->pHelpMenu->AddSeparator();
		this->pHelpMenu->Add("&About " TOS_APP_NAME, this, &SpiderForm::OnAbout);

		this->Table.SetPlace(PILE_STOCK, TABLE_GAP, TABLE_GAP, FRAME_EMPTY);
		for(int iPile = 0; iPile < 8; iPile++)
		{
			this->Table.SetPlace(PILE_FOUNDATION + iPile, TABLE_GAP + (2 + iPile) * TABLE_STEP, TABLE_GAP, FRAME_EMPTY);
			this->Table.SetGoal(PILE_FOUNDATION + iPile);
		}
		for(int iColumn = 0; iColumn < 10; iColumn++)
		{
			this->Table.SetPlace(PILE_COLUMN + iColumn, TABLE_GAP + iColumn * TABLE_STEP, 2 * TABLE_GAP + CARD_HEIGHT, FRAME_EMPTY);
			this->Table.SetColumn(PILE_COLUMN + iColumn, gSpider.iHeight - TABLE_GAP);
		}
	}

protected:
	virtual void OnOption(int iValue) { this->Rules.SetSuits(iValue); }

	virtual void StatusText(char *sOut, uint uSize)
	{
		snprintf(sOut, uSize, "%d moves, %d of 8 suits, %d more deals", this->Rules.Moves(), this->Rules.Complete(), this->Rules.Count(PILE_STOCK) / 10);
	}

private:
	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	SpiderGame Rules;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	SpiderForm *pMain = new SpiderForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

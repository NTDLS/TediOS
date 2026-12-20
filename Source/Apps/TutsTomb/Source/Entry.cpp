////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TUTSTOMB_ENTRY_CPP_
#define _TUTSTOMB_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tut's Tomb: a game for one player, with a pyramid to clear.

        TUTSTOMB           Starts with any game.
        TUTSTOMB <number>  Starts with this game: the same number always has the same cards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Cards/Cards.h"
#include "PyramidGame.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ROW_STEP		54
#define PYRAMID_TOP		30

static const CARDOPTION gOptions[] = {
	{ "Draw &one card", 1, "one_" },
	{ "Draw &three cards", 3, "three_" }
};

static const CARDFORM gTutsTomb = {
	"TutsTomb", "Tut's Tomb",
	"Clear the pyramid.\n\n"
	"Two cards that are 13 together are removed: click one and then the\n"
	"other, or drag it there. An ace is 1, a jack 11 and a queen 12. A king\n"
	"is 13 already, so click only that. No other card may cover them.\n\n"
	"Click the stock at the top left or press Space for more cards. The last\n"
	"one of those can be used too. They only come back when you draw three\n"
	"cards at a time.\n\n"
	"A match brings 13 points, and a card of the stock costs 1.",
	TABLE_WIDTH(7), PYRAMID_TOP + 6 * ROW_STEP + CARD_HEIGHT + TABLE_GAP,
	"draw", gOptions, 2,
	"&Draw", PILE_STOCK, false
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TutsTombForm : public CardForm {
public:
	TutsTombForm(void) : CardForm(&gTutsTomb, &this->Rules)
	{
		this->pHelpMenu->AddSeparator();
		this->pHelpMenu->Add("&About " TOS_APP_NAME, this, &TutsTombForm::OnAbout);

		for(int iCard = 0; iCard < PYRAMID_CARDS; iCard++)
		{
			int iRow;
			int iColumn;
			PyramidGame::Place(iCard, &iRow, &iColumn);
			this->Table.SetPlace(PILE_PYRAMID + iCard, (gTutsTomb.iWidth - CARD_WIDTH - iRow * TABLE_STEP) / 2 + iColumn * TABLE_STEP,
				PYRAMID_TOP + iRow * ROW_STEP, FRAME_NONE);
		}
		this->Table.SetPlace(PILE_STOCK, TABLE_GAP, TABLE_GAP, FRAME_EMPTY);
		this->Table.SetPlace(PILE_WASTE, TABLE_GAP + CARD_WIDTH + 8, TABLE_GAP, FRAME_EMPTY);
		this->Table.SetFan(PILE_WASTE);
		this->Table.SetPlace(PILE_DONE, gTutsTomb.iWidth - CARD_WIDTH - TABLE_GAP, TABLE_GAP, FRAME_EMPTY);
		this->Table.SetGoal(PILE_DONE);
	}

protected:
	virtual void OnOption(int iValue) { this->Rules.SetDrawCount(iValue); }

	virtual void StatusText(char *sOut, uint uSize)
	{
		snprintf(sOut, uSize, "%d cards left, %d in the stock", this->Rules.Left(), this->Rules.Count(PILE_STOCK));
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

	PyramidGame Rules;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	TutsTombForm *pMain = new TutsTombForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

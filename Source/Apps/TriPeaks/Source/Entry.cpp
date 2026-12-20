////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TRIPEAKS_ENTRY_CPP_
#define _TRIPEAKS_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TriPeaks: a game for one player, with three peaks to clear.

        TRIPEAKS           Starts with any game.
        TRIPEAKS <number>  Starts with this game: the same number always has the same cards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Cards/Cards.h"
#include "TriPeaksGame.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HALF_CARD		42	//Between the middle of a card and the one that covers it.
#define ROW_STEP		56

static const CARDFORM gTriPeaks = {
	"TriPeaks", "TriPeaks",
	"Clear the three peaks.\n\n"
	"Click a card that no other card covers, if it is one higher or one\n"
	"lower than the card at the bottom: a 7 goes on a 6 or an 8. The suit\n"
	"does not matter. An ace goes on a 2 and on a king, and they on an ace.\n\n"
	"When nothing fits, click the stock next to it or press Space.\n\n"
	"The first card of a streak is worth 1, the second one 2, and so on. A\n"
	"card of the stock costs 5 and ends the streak. The top of a peak\n"
	"brings 15 more, and the last one 30.",
	2 * TABLE_GAP + 18 * HALF_CARD + CARD_WIDTH, 3 * ROW_STEP + 2 * CARD_HEIGHT + 4 * TABLE_GAP,
	NULL, NULL, 0,
	"&Next card", PILE_STOCK, false
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TriPeaksForm : public CardForm {
public:
	TriPeaksForm(void) : CardForm(&gTriPeaks, &this->Rules)
	{
		this->pHelpMenu->AddSeparator();
		this->pHelpMenu->Add("&About " TOS_APP_NAME, this, &TriPeaksForm::OnAbout);

		for(int iCard = 0; iCard < PEAK_CARDS; iCard++)
		{
			int iRow;
			int iHalves;
			TriPeaksGame::Place(iCard, &iRow, &iHalves);
			this->Table.SetPlace(PILE_PEAK + iCard, TABLE_GAP + iHalves * HALF_CARD, TABLE_GAP + iRow * ROW_STEP, FRAME_NONE);
		}
		const int iMiddle = gTriPeaks.iWidth / 2;
		const int iY = gTriPeaks.iHeight - CARD_HEIGHT - TABLE_GAP;
		this->Table.SetPlace(PILE_STOCK, iMiddle - CARD_WIDTH - TABLE_GAP / 2, iY, FRAME_EMPTY);
		this->Table.SetPlace(PILE_WASTE, iMiddle + TABLE_GAP / 2, iY, FRAME_EMPTY);
		this->Table.SetGoal(PILE_WASTE);
	}

protected:
	virtual void StatusText(char *sOut, uint uSize)
	{
		snprintf(sOut, uSize, "%d cards left, %d in the stock, streak %d", this->Rules.Left(), this->Rules.Count(PILE_STOCK), this->Rules.Streak());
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

	TriPeaksGame Rules;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	TriPeaksForm *pMain = new TriPeaksForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

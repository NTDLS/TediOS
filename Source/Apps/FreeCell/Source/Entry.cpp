////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FREECELL_ENTRY_CPP_
#define _FREECELL_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FreeCell: a game for one player, where all cards can be seen from the start.

        FREECELL           Starts with any game.
        FREECELL <number>  Starts with this game: the same number always has the same cards, also in Windows.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Cards/Cards.h"
#include "FreeCell.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const CARDFORM gFreeCell = {
	"FreeCell", "FreeCell",
	"Build each suit on its place at the top right, from the ace to the king.\n\n"
	"The columns go down, with red on black and black on red. Any card goes\n"
	"on an empty column. The four places at the top left hold one card each.\n\n"
	"Drag a card, or click it and then where it goes. Several cards in order\n"
	"go together, if there are enough empty places to move them one by one.\n"
	"A double click puts a card on its suit, or else in an empty place.\n\n"
	"Cards that nothing needs any more go up by themselves. The numbers of\n"
	"the games are those of Windows, and nearly all of them can be won.",
	TABLE_WIDTH(8) + TABLE_GAP, 600,
	NULL, NULL, 0,
	NULL, 0, true
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FreeCellForm : public CardForm {
public:
	FreeCellForm(void) : CardForm(&gFreeCell, &this->Rules)
	{
		this->pHelpMenu->AddSeparator();
		this->pHelpMenu->Add("&About " TOS_APP_NAME, this, &FreeCellForm::OnAbout);

		for(int iPile = 0; iPile < 4; iPile++)
		{
			this->Table.SetPlace(PILE_CELL + iPile, TABLE_GAP + iPile * TABLE_STEP, TABLE_GAP, FRAME_EMPTY);
			//A little apart from the cells.
			this->Table.SetPlace(PILE_FOUNDATION + iPile, 2 * TABLE_GAP + (4 + iPile) * TABLE_STEP, TABLE_GAP, FRAME_FOUNDATION + iPile);
			this->Table.SetGoal(PILE_FOUNDATION + iPile);
		}
		for(int iColumn = 0; iColumn < 8; iColumn++)
		{
			this->Table.SetPlace(PILE_COLUMN + iColumn, TABLE_GAP + TABLE_GAP / 2 + iColumn * TABLE_STEP, 2 * TABLE_GAP + CARD_HEIGHT, FRAME_EMPTY);
			this->Table.SetColumn(PILE_COLUMN + iColumn, gFreeCell.iHeight - TABLE_GAP);
		}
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

	FreeCell Rules;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	FreeCellForm *pMain = new FreeCellForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

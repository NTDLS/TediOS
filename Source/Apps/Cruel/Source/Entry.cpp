////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CRUEL_ENTRY_CPP_
#define _CRUEL_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cruel: a game for one player, with twelve stacks that are dealt again and again.

        CRUEL           Starts with any game.
        CRUEL <number>  Starts with this game: the same number always has the same cards.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Cards/Cards.h"
#include "Cruel.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ROW_HEIGHT		(CARD_HEIGHT + 92)	//Of the stacks, with the cards below each other.

static const CARDFORM gCruel = {
	"Cruel", "Cruel",
	"Build each suit on its ace at the top, up to the king.\n\n"
	"Only the card on top of a stack can move: to its suit, or on the next\n"
	"higher card of the same suit on another stack. Nothing goes on an\n"
	"empty stack.\n\n"
	"When nothing goes any more, click the circle at the top right or press\n"
	"Space: the stacks are picked up in order and dealt again in fours. The\n"
	"game is lost when no card can move right after that.",
	TABLE_WIDTH(6), 3 * TABLE_GAP + CARD_HEIGHT + 2 * ROW_HEIGHT,
	NULL, NULL, 0,
	"&Deal again", PILE_DEAL, true
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CruelForm : public CardForm {
public:
	CruelForm(void) : CardForm(&gCruel, &this->Rules)
	{
		this->pHelpMenu->AddSeparator();
		this->pHelpMenu->Add("&About " TOS_APP_NAME, this, &CruelForm::OnAbout);

		for(int iSuit = 0; iSuit < 4; iSuit++)
		{
			this->Table.SetPlace(PILE_FOUNDATION + iSuit, TABLE_GAP + iSuit * TABLE_STEP, TABLE_GAP, FRAME_FOUNDATION + iSuit);
			this->Table.SetGoal(PILE_FOUNDATION + iSuit);
		}
		this->Table.SetPlace(PILE_DEAL, TABLE_GAP + 5 * TABLE_STEP, TABLE_GAP, FRAME_EMPTY);
		for(int iStack = 0; iStack < 12; iStack++)
		{
			const int iY = 2 * TABLE_GAP + CARD_HEIGHT + (iStack / 6) * ROW_HEIGHT;
			this->Table.SetPlace(PILE_STACK + iStack, TABLE_GAP + (iStack % 6) * TABLE_STEP, iY, FRAME_EMPTY);
			this->Table.SetColumn(PILE_STACK + iStack, iY + ROW_HEIGHT - 6);
		}
	}

protected:
	virtual void StatusText(char *sOut, uint uSize)
	{
		snprintf(sOut, uSize, "%d moves, deal %d", this->Rules.Moves(), this->Rules.Deals());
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

	Cruel Rules;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	CruelForm *pMain = new CruelForm(); //Too large for the stack.
	const int iResult = pMain->Run();
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

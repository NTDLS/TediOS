////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLACKJACK_BLACKJACKVIEW_H_
#define _BLACKJACK_BLACKJACKVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    BlackjackView: the table with the cards of the dealer and the player. It only draws: the window has the buttons.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Game/Game.h"
#include "../../../Common/Cards/CardTable.h"
#include "BlackjackGame.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BLACKJACK_WIDTH			760
#define BLACKJACK_HEIGHT		440

class BlackjackView : public GameView {
public:
	BlackjackView(BlackjackGame *pRules);

	bool LoadCards(void);			//False: ErrorText() says why.
	const char *ErrorText(void) const { return this->Pictures.ErrorText(); }

	void Refresh(void);				//After every change of the game. Lets the dealer play when it is the time for that.
	void SetShowCount(bool bShow);

	EventHandler DealerMoved;

protected:
	virtual void OnUpdate(float fSeconds);
	virtual void OnRender(Painter *pPainter);

private:
	void DrawHand(Painter *pPainter, const BLACKJACKHAND *pHand, int iMiddle, int iY, int iWidth, bool bHidden);
	void DrawHands(Painter *pPainter);
	void DrawShoe(Painter *pPainter);

	BlackjackGame *pRules;
	SpriteSheet Pictures;
	bool bShowCount;
	float fWait;					//Seconds, until the dealer takes the next card.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BLACKJACK_BLACKJACKVIEW_CPP_
#define _BLACKJACK_BLACKJACKVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of BlackjackView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "BlackjackView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEALER_Y			36
#define HANDS_Y				246
#define CARD_STEP			22		//Between the cards of a hand.
#define DEALER_WAIT			0.6f

#define COLOR_LINE			RGB(70, 150, 100)
#define COLOR_LABEL			RGB(215, 235, 220)
#define COLOR_CURRENT		RGB(255, 225, 90)
#define COLOR_LOSS			RGB(255, 150, 130)
#define COLOR_CHIP			RGB(200, 45, 45)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

BlackjackView::BlackjackView(BlackjackGame *pRules)
{
	this->pRules = pRules;
	this->bShowCount = false;
	this->fWait = 0.0f;
	this->SetResolution(BLACKJACK_WIDTH, BLACKJACK_HEIGHT);
}

bool BlackjackView::LoadCards(void)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Blackjack", "Cards.png", sPath);
	return this->Pictures.Load(sPath, CARD_WIDTH, CARD_HEIGHT);
}

void BlackjackView::SetShowCount(bool bShow)
{
	this->bShowCount = bShow;
	this->RenderNow();
}

//It only runs during the turn of the dealer.
void BlackjackView::Refresh(void)
{
	if(this->pRules->Phase() == PHASE_DEALER && !this->IsRunning())
	{
		this->fWait = DEALER_WAIT;
		this->Start();
	}
	this->RenderNow();
}

void BlackjackView::OnUpdate(float fSeconds)
{
	this->fWait -= fSeconds;
	if(this->fWait <= 0.0f)
	{
		this->fWait = DEALER_WAIT;
		this->pRules->DealerStep();
		if(this->pRules->Phase() != PHASE_DEALER)
		{
			this->Stop();
			this->RenderNow();
		}
		this->DealerMoved.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//Around iMiddle. The cards get closer when they would be wider than iWidth. bHidden is for the second card of the dealer.
void BlackjackView::DrawHand(Painter *pPainter, const BLACKJACKHAND *pHand, int iMiddle, int iY, int iWidth, bool bHidden)
{
	const int iSteps = GameMath::Max(pHand->iCount - 1, 1);
	const int iStep = GameMath::Min(CARD_STEP, (iWidth - CARD_WIDTH) / iSteps);
	const int iX = iMiddle - (CARD_WIDTH + iStep * (pHand->iCount - 1)) / 2;
	for(int iCard = 0; iCard < pHand->iCount; iCard++)
	{
		this->Pictures.Draw(pPainter, (bHidden && iCard == 1) ? FRAME_BACK : pHand->iCards[iCard], iX + iCard * iStep, iY);
	}
}

void BlackjackView::DrawHands(Painter *pPainter)
{
	static const char *gResults[] = { "", "Lost", "Bust", "Push", "Won", "Blackjack!" };
	const int iHands = this->pRules->HandCount();
	const int iWidth = BLACKJACK_WIDTH / iHands;
	char sText[48];
	for(int iHand = 0; iHand < iHands; iHand++)
	{
		const BLACKJACKHAND *pHand = this->pRules->Hand(iHand);
		const int iMiddle = iWidth * iHand + iWidth / 2;
		this->DrawHand(pPainter, pHand, iMiddle, HANDS_Y, iWidth - 8, false);

		bool bSoft;
		const int iTotal = BlackjackGame::Total(pHand, &bSoft);
		const bool bCurrent = iHand == this->pRules->Current();
		snprintf(sText, sizeof(sText), "%s%d", (bSoft && iTotal < 21) ? "soft " : "", iTotal);
		pPainter->DrawTextAligned(Rect(iWidth * iHand, HANDS_Y - 26, iWidth, Painter::LineHeight()), sText, bCurrent ? COLOR_CURRENT : COLOR_LABEL, TEXTALIGN_CENTER);
		if(bCurrent && iHands > 1)
		{
			pPainter->FillTriangle(iMiddle - 8, HANDS_Y - 40, iMiddle + 8, HANDS_Y - 40, iMiddle, HANDS_Y - 30, COLOR_CURRENT);
		}

		//The bet as a chip.
		const int iY = HANDS_Y + CARD_HEIGHT + 34;
		pPainter->FillCircle(iMiddle - 34, iY, 16, RGB(245, 245, 240));
		pPainter->FillCircle(iMiddle - 34, iY, 14, COLOR_CHIP);
		pPainter->FillCircle(iMiddle - 34, iY, 9, RGB(245, 245, 240));
		snprintf(sText, sizeof(sText), "%d", pHand->iBet);
		pPainter->DrawText(iMiddle - 12, iY - Painter::LineHeight() / 2, sText, COLOR_LABEL);
		const bool bLoss = pHand->uResult == RESULT_LOST || pHand->uResult == RESULT_BUST;
		pPainter->DrawText(iMiddle + 20, iY - Painter::LineHeight() / 2, gResults[pHand->uResult], bLoss ? COLOR_LOSS : COLOR_CURRENT);
	}
}

//A line for every four cards that are left, and the count.
void BlackjackView::DrawShoe(Painter *pPainter)
{
	const int iAll = this->pRules->Decks() * CARD_COUNT / 4;
	const int iLeft = (this->pRules->CardsLeft() + 3) / 4;
	const int iX = BLACKJACK_WIDTH - 16 - iAll;
	pPainter->FillRect(iX - 4, 12, iAll + 8, 26, RGB(60, 35, 25));
	for(int iLine = 0; iLine < iLeft; iLine++)
	{
		pPainter->FillRect(iX + iAll - 1 - iLine, 15, 1, 20, (iLine & 1) ? RGB(255, 255, 253) : RGB(150, 150, 160));
	}
	if(this->bShowCount)
	{
		char sText[64];
		const int iTrue = this->pRules->TrueCount10();
		snprintf(sText, sizeof(sText), "Count %d", this->pRules->Count());
		pPainter->DrawText(16, 12, sText, COLOR_LABEL);
		snprintf(sText, sizeof(sText), "True count %s%d.%d", (iTrue < 0) ? "-" : "", GameMath::Abs(iTrue) / 10, GameMath::Abs(iTrue) % 10);
		pPainter->DrawText(16, 12 + Painter::LineHeight(), sText, COLOR_LABEL);
	}
}

void BlackjackView::OnRender(Painter *pPainter)
{
	pPainter->FillRect(0, 0, BLACKJACK_WIDTH, BLACKJACK_HEIGHT, COLOR_TABLE);
	pPainter->DrawTextAligned(Rect(0, 178, BLACKJACK_WIDTH, Painter::LineHeight()), "Blackjack pays 3 to 2 - the dealer stays on 17", COLOR_LINE, TEXTALIGN_CENTER);
	this->DrawShoe(pPainter);

	const BLACKJACKHAND *pDealer = this->pRules->Dealer();
	if(!pDealer->iCount)
	{
		const int iMiddle = BLACKJACK_WIDTH / 2;
		this->Pictures.Draw(pPainter, FRAME_EMPTY, iMiddle - CARD_WIDTH / 2, DEALER_Y);
		this->Pictures.Draw(pPainter, FRAME_EMPTY, iMiddle - CARD_WIDTH / 2, HANDS_Y);
		return;
	}
	const bool bHidden = !this->pRules->IsHoleShown();
	this->DrawHand(pPainter, pDealer, BLACKJACK_WIDTH / 2, DEALER_Y, BLACKJACK_WIDTH / 2, bHidden);
	char sText[32];
	if(bHidden)
	{
		strcpy(sText, "Dealer");
	}
	else{
		snprintf(sText, sizeof(sText), "Dealer %d", BlackjackGame::Total(pDealer));
	}
	pPainter->DrawTextAligned(Rect(0, DEALER_Y - 24, BLACKJACK_WIDTH, Painter::LineHeight()), sText, COLOR_LABEL, TEXTALIGN_CENTER);
	this->DrawHands(pPainter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

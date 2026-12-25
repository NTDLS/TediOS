////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_TESTPICTURE_CPP_
#define _RDPSERV_TESTPICTURE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TestPicture.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "TestPicture.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			20
#define TEXT_TOP		60
#define STATE_TOP		90
#define STATE_WIDTH		420
#define STATE_LINE		22
#define STATE_LINES		3
#define BARS_TOP		170
#define BAR_HEIGHT		50
#define DOT_SIZE		5

static const uint gBars[] = { RGB(255, 255, 255), RGB(255, 255, 0), RGB(0, 255, 255), RGB(0, 255, 0), RGB(255, 0, 255), RGB(255, 0, 0),
	RGB(0, 0, 255), RGB(0, 0, 0) };
#define BARS			(sizeof(gBars) / sizeof(gBars[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TestPicture::TestPicture(void)
{
	this->sTyped[0] = '\0';
	this->uTyped = 0;
	this->iMouseX = 0;
	this->iMouseY = 0;
	this->uClicks = 0;
}

void TestPicture::Draw(Surface *pSurface, const Font *pFont, const Font *pLargeFont, const RDPCLIENT *pClient) const
{
	char sText[160];
	const int iWidth = pSurface->Width() - 2 * MARGIN;
	pSurface->FillRect(0, 0, pSurface->Width(), pSurface->Height(), COLOR_FACE);
	pSurface->DrawRect(0, 0, pSurface->Width(), pSurface->Height(), COLOR_SELECT); //Its edges can be seen if nothing is cut off.
	pSurface->DrawText(pLargeFont, MARGIN, MARGIN, "TediOS Remote Desktop", COLOR_TEXT);
	snprintf(sText, sizeof(sText), "%s sees %d x %d pixels with %u bits.", *pClient->sName ? pClient->sName : "This client",
		pSurface->Width(), pSurface->Height(), pClient->uBits);
	pSurface->DrawText(pFont, MARGIN, TEXT_TOP, sText, COLOR_TEXT);

	for(uint uBar = 0; uBar < BARS; uBar++)
	{
		const int iStart = iWidth * uBar / BARS;
		pSurface->FillRect(MARGIN + iStart, BARS_TOP, iWidth * (uBar + 1) / BARS - iStart, BAR_HEIGHT, gBars[uBar]);
	}
	for(int iColumn = 0; iColumn < iWidth; iColumn++) //From dark to light: red, green, blue and gray.
	{
		const uint uLight = iColumn * 255 / iWidth;
		for(int iRow = 0; iRow < 4; iRow++)
		{
			const uint uColor = (iRow == 3) ? RGB(uLight, uLight, uLight) : uLight << (16 - iRow * 8);
			pSurface->FillRect(MARGIN + iColumn, BARS_TOP + (iRow + 1) * BAR_HEIGHT, 1, BAR_HEIGHT, uColor);
		}
	}
}

void TestPicture::Handle(const INPUTEVENT *pEvent, Surface *pSurface)
{
	if(pEvent->uType == INPUT_MOUSE)
	{
		this->iMouseX = pEvent->iX;
		this->iMouseY = pEvent->iY;
		if(pEvent->bLeft)
		{
			this->uClicks++;
			pSurface->FillRect(pEvent->iX - DOT_SIZE / 2, pEvent->iY - DOT_SIZE / 2, DOT_SIZE, DOT_SIZE, COLOR_ERROR);
		}
	}
	else if(pEvent->cCharacter == '\b')
	{
		this->uTyped -= this->uTyped ? 1 : 0;
	}
	else if(pEvent->cCharacter >= ' ')
	{
		if(this->uTyped + 1 == TYPED_SIZE)
		{
			memmove(this->sTyped, this->sTyped + 1, --this->uTyped);
		}
		this->sTyped[this->uTyped++] = pEvent->cCharacter;
	}
	this->sTyped[this->uTyped] = '\0';
}

void TestPicture::DrawState(Surface *pSurface, const Font *pFont, const Preferences *pPrefs) const
{
	char sClock[PREFERENCES_TEXT_SIZE];
	char sText[PREFERENCES_TEXT_SIZE + 32];
	SystemTime Now;
	GetTime(&Now);
	pPrefs->FormatTime(&Now, true, sClock, sizeof(sClock));
	pSurface->FillRect(MARGIN, STATE_TOP, STATE_WIDTH, STATE_LINE * STATE_LINES, COLOR_FACE);
	pSurface->DrawText(pFont, MARGIN, STATE_TOP, sClock, COLOR_TEXT);
	snprintf(sText, sizeof(sText), "Mouse: %d, %d. Clicks: %u", this->iMouseX, this->iMouseY, this->uClicks);
	pSurface->DrawText(pFont, MARGIN, STATE_TOP + STATE_LINE, sText, COLOR_TEXT);
	snprintf(sText, sizeof(sText), "Typed: %s", this->sTyped);
	pSurface->DrawText(pFont, MARGIN, STATE_TOP + 2 * STATE_LINE, sText, COLOR_TEXT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

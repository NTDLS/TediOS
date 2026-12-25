////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_LOGINSCREEN_CPP_
#define _RDPSERV_LOGINSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LoginScreen.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/TweetNaCl/NaCl.h"
#include "LoginScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PANEL_WIDTH		360
#define PANEL_HEIGHT	190
#define PANEL_MARGIN	20
#define TITLE_TOP		16
#define LABEL_TOP		60
#define BOX_TOP			82
#define BOX_HEIGHT		26
#define MESSAGE_TOP		116
#define BUTTON_WIDTH	90
#define BUTTON_HEIGHT	28
#define DOT_SIZE		6
#define DOT_STEP		10
#define CURSOR_HEIGHT	16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LoginScreen::LoginScreen(void)
{
	this->sPassword[0] = '\0';
	this->uLength = 0;
	this->sMessage = "";
	this->bError = false;
}

LoginScreen::~LoginScreen(void)
{
	WipeBytes(this->sPassword, sizeof(this->sPassword));
}

void LoginScreen::SetMessage(const char *sText, bool bIsError)
{
	this->sMessage = sText;
	this->bError = bIsError;
	if(bIsError)
	{
		WipeBytes(this->sPassword, sizeof(this->sPassword));
		this->uLength = 0;
	}
}

//The panel is in the middle.
void LoginScreen::Place(const Surface *pSurface, int *pX, int *pY) const
{
	*pX = (pSurface->Width() - PANEL_WIDTH) / 2;
	*pY = (pSurface->Height() - PANEL_HEIGHT) / 2;
}

void LoginScreen::Draw(Surface *pSurface, const Font *pFont, const Font *pLargeFont) const
{
	int iX, iY;
	this->Place(pSurface, &iX, &iY);
	pSurface->FillRect(iX, iY, PANEL_WIDTH, PANEL_HEIGHT, COLOR_FACE);
	pSurface->DrawRect(iX, iY, PANEL_WIDTH, PANEL_HEIGHT, COLOR_FRAME);
	pSurface->DrawText(pLargeFont, iX + PANEL_MARGIN, iY + TITLE_TOP, "TediOS", COLOR_TEXT);
	pSurface->DrawText(pFont, iX + PANEL_MARGIN, iY + LABEL_TOP, "Password for Remote Desktop:", COLOR_TEXT);

	const int iBoxWidth = PANEL_WIDTH - 2 * PANEL_MARGIN;
	pSurface->FillRect(iX + PANEL_MARGIN, iY + BOX_TOP, iBoxWidth, BOX_HEIGHT, COLOR_CONTENT);
	pSurface->DrawRect(iX + PANEL_MARGIN, iY + BOX_TOP, iBoxWidth, BOX_HEIGHT, COLOR_SELECT);
	const uint uRoom = (iBoxWidth - 2 * DOT_STEP) / DOT_STEP;
	const uint uDots = (this->uLength < uRoom) ? this->uLength : uRoom;
	const int iDots = iX + PANEL_MARGIN + DOT_SIZE;
	for(uint uDot = 0; uDot < uDots; uDot++)
	{
		pSurface->FillRect(iDots + uDot * DOT_STEP, iY + BOX_TOP + (BOX_HEIGHT - DOT_SIZE) / 2, DOT_SIZE, DOT_SIZE, COLOR_TEXT);
	}
	pSurface->FillRect(iDots + uDots * DOT_STEP, iY + BOX_TOP + (BOX_HEIGHT - CURSOR_HEIGHT) / 2, 1, CURSOR_HEIGHT, COLOR_TEXT);

	pSurface->DrawText(pFont, iX + PANEL_MARGIN, iY + MESSAGE_TOP, this->sMessage, this->bError ? COLOR_ERROR : COLOR_TEXT);
	const int iButtonX = iX + PANEL_WIDTH - PANEL_MARGIN - BUTTON_WIDTH;
	const int iButtonY = iY + PANEL_HEIGHT - PANEL_MARGIN - BUTTON_HEIGHT;
	pSurface->FillRect(iButtonX, iButtonY, BUTTON_WIDTH, BUTTON_HEIGHT, COLOR_BUTTON);
	pSurface->DrawRect(iButtonX, iButtonY, BUTTON_WIDTH, BUTTON_HEIGHT, COLOR_SELECT);
	pSurface->DrawText(pFont, iButtonX + (BUTTON_WIDTH - pFont->TextWidth("Log in")) / 2, iButtonY + (BUTTON_HEIGHT - pFont->Height()) / 2,
		"Log in", COLOR_TEXT);
}

bool LoginScreen::Handle(const INPUTEVENT *pEvent, const Surface *pSurface)
{
	if(pEvent->Input.uType == SCREENINPUT_MOUSE)
	{
		int iX, iY;
		this->Place(pSurface, &iX, &iY);
		const int iInX = pEvent->Input.iX - (iX + PANEL_WIDTH - PANEL_MARGIN - BUTTON_WIDTH);
		const int iInY = pEvent->Input.iY - (iY + PANEL_HEIGHT - PANEL_MARGIN - BUTTON_HEIGHT);
		return pEvent->bClick && this->uLength > 0 && iInX >= 0 && iInY >= 0 && iInX < BUTTON_WIDTH && iInY < BUTTON_HEIGHT;
	}
	if(!pEvent->cCharacter)
	{
		return false;
	}
	if(pEvent->cCharacter == '\r')
	{
		return this->uLength > 0;
	}
	if(pEvent->cCharacter == '\b')
	{
		this->uLength -= this->uLength ? 1 : 0;
	}
	else if(pEvent->cCharacter == 27)
	{
		this->uLength = 0;
	}
	else if(pEvent->cCharacter >= ' ' && this->uLength < SERVICE_MAX_PASSWORD)
	{
		this->sPassword[this->uLength++] = pEvent->cCharacter;
	}
	this->sPassword[this->uLength] = '\0';
	this->SetMessage("", false);
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_STATUSBAR_CPP_
#define _FORMS_STATUSBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    StatusBar, see StatusBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "StatusBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

StatusBar::StatusBar(void)
{
	this->iPanelCount = 0;
	this->iHeight = STATUSBAR_HEIGHT;
	this->SetBackColor(COLOR_FACE);
}

StatusBar::~StatusBar(void)
{
	for(int iPanel = 0; iPanel < this->iPanelCount; iPanel++)
	{
		free(this->sPanelTexts[iPanel]);
	}
}

int StatusBar::AddPanel(int iWidth)
{
	if(this->iPanelCount >= STATUSBAR_MAX_PANELS)
	{
		return -1;
	}
	this->iPanelWidths[this->iPanelCount] = iWidth;
	this->sPanelTexts[this->iPanelCount] = NULL;
	this->Invalidate();
	return this->iPanelCount++;
}

void StatusBar::SetPanelText(int iPanel, const char *sText)
{
	if(iPanel < 0 || iPanel >= this->iPanelCount)
	{
		return;
	}
	sText = sText ? sText : "";
	if(this->sPanelTexts[iPanel] && strcmp(this->sPanelTexts[iPanel], sText) == 0)
	{
		return;
	}
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
		free(this->sPanelTexts[iPanel]);
		this->sPanelTexts[iPanel] = sCopy;
		this->Invalidate();
	}
}

const char *StatusBar::PanelText(int iPanel)
{
	return (iPanel >= 0 && iPanel < this->iPanelCount && this->sPanelTexts[iPanel]) ? this->sPanelTexts[iPanel] : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void StatusBar::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	pPainter->FillRect(0, 0, this->iWidth, 1, COLOR_BORDER);
	const int iTextY = (this->iHeight - Painter::LineHeight()) / 2 + 1;
	int iRight = this->iWidth - 4;
	for(int iPanel = this->iPanelCount - 1; iPanel >= 0; iPanel--)
	{
		const int iLeft = iRight - this->iPanelWidths[iPanel];
		pPainter->FillRect(iLeft, 4, 1, this->iHeight - 7, COLOR_BORDER);
		pPainter->DrawTextFit(iLeft + 6, iTextY, this->PanelText(iPanel), this->ForeColor(), this->iPanelWidths[iPanel] - 8);
		iRight = iLeft;
	}
	pPainter->DrawTextFit(6, iTextY, this->Text(), this->ForeColor(), iRight - 10);
}

void StatusBar::OnTextChanged(void)
{
	this->Invalidate();
	Control::OnTextChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

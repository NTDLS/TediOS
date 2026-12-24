////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PANEL_CPP_
#define _FORMS_PANEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Panel, see Panel.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Panel.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Panel::Panel(void)
{
	this->uBorder = PANELBORDER_NONE;
	this->iWidth = 200;
	this->iHeight = 100;
}

Rect Panel::ClientRect(void)
{
	switch(this->uBorder)
	{
		case PANELBORDER_LINE:
			return Rect(1, 1, this->iWidth - 2, this->iHeight - 2);
		case PANELBORDER_GROUP:
			return Rect(6, Painter::LineHeight() + 2, this->iWidth - 12, this->iHeight - Painter::LineHeight() - 8);
	}
	return Rect(0, 0, this->iWidth, this->iHeight);
}

void Panel::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	if(this->uBorder == PANELBORDER_LINE)
	{
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
	}
	else if(this->uBorder == PANELBORDER_GROUP)
	{
		const int iLineY = Painter::LineHeight() / 2;
		pPainter->DrawRect(0, iLineY, this->iWidth, this->iHeight - iLineY, RGB(204, 204, 204));
		const char *sText = this->Text();
		if(*sText)
		{
			const int iTextWidth = Painter::TextWidth(sText);
			pPainter->FillRect(6, 0, iTextWidth + 8, Painter::LineHeight(), this->BackColor());
			pPainter->DrawText(10, 0, sText, this->Enabled() ? this->ForeColor() : COLOR_GRAY_TEXT);
		}
	}
}

void Panel::OnTextChanged(void)
{
	this->Invalidate();
	Control::OnTextChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

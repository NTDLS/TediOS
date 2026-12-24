///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LABEL_CPP_
#define _FORMS_LABEL_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Label.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../String.H"
#include "Label.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Label::Label(void)
{
	this->bAutoSize = true;
	this->uAlign = TEXTALIGN_LEFT;
	this->iWidth = 0;
	this->iHeight = Painter::LineHeight();
}

void Label::SetAutoSize(bool bAutoSize)
{
	this->bAutoSize = bAutoSize;
	this->Fit();
}

void Label::SetTextAlign(uint uAlign)
{
	this->uAlign = uAlign;
	this->Invalidate();
}

void Label::Fit(void)
{
	if(!this->bAutoSize)
	{
		return;
	}
	int iWidth = 0;
	int iLines = 0;
	for(const char *sLine = this->Text(); sLine; iLines++)
	{
		const int iLineWidth = Painter::TextWidth(sLine);
		iWidth = (iLineWidth > iWidth) ? iLineWidth : iWidth;
		const int iEnd = IndexOf(sLine, '\n');
		sLine = (iEnd >= 0) ? sLine + iEnd + 1 : NULL;
	}
	this->SetSize(iWidth, iLines * Painter::LineHeight());
}

void Label::OnFontChanged(void)
{
	this->Fit();
	Control::OnFontChanged();
}

void Label::OnTextChanged(void)
{
	this->Fit();
	Control::OnTextChanged();
}

void Label::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const uint uColor = this->Enabled() ? this->ForeColor() : COLOR_GRAY_TEXT;
	int iY = 0;
	for(const char *sLine = this->Text(); sLine; iY += Painter::LineHeight())
	{
		pPainter->DrawTextAligned(Rect(0, iY, this->iWidth, Painter::LineHeight()), sLine, uColor, this->uAlign);
		const int iEnd = IndexOf(sLine, '\n');
		sLine = (iEnd >= 0) ? sLine + iEnd + 1 : NULL;
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

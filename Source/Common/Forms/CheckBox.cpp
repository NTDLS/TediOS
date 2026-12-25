////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CHECKBOX_CPP_
#define _FORMS_CHECKBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CheckBox, see CheckBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "CheckBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BOX_SIZE	14
#define TEXT_GAP	6

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CheckBox::CheckBox(void)
{
	this->bChecked = false;
	this->bAutoSize = true;
	this->iHeight = 22;
	this->SetTabStop(true);
	this->Fit();
}

void CheckBox::SetChecked(bool bChecked)
{
	if(bChecked != this->bChecked)
	{
		this->bChecked = bChecked;
		this->Invalidate();
		this->CheckedChanged.Raise(this);
	}
}

void CheckBox::SetAutoSize(bool bAutoSize)
{
	this->bAutoSize = bAutoSize;
	this->Fit();
}

void CheckBox::Fit(void)
{
	if(this->bAutoSize)
	{
		this->SetSize(BOX_SIZE + TEXT_GAP + Painter::TextWidth(this->Text()) + 4, this->iHeight);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CheckBox::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const bool bEnabled = this->Enabled();
	const bool bHot = bEnabled && (this->IsMouseOver() || this->IsPressed());
	const int iBoxY = (this->iHeight - BOX_SIZE) / 2;
	pPainter->FillRect(0, iBoxY, BOX_SIZE, BOX_SIZE, this->IsPressed() ? COLOR_BUTTON_PRESSED : bHot ? COLOR_BUTTON_HOT : COLOR_WINDOW);
	pPainter->DrawRect(0, iBoxY, BOX_SIZE, BOX_SIZE, bHot ? COLOR_SELECT : COLOR_CHECK_BORDER);
	if(this->bChecked)
	{
		//A check mark of two lines, three pixels thick.
		const uint uMark = bEnabled ? COLOR_TEXT : COLOR_GRAY_TEXT;
		for(int iThick = 0; iThick < 2; iThick++)
		{
			pPainter->DrawLine(3, iBoxY + 6 + iThick, 5, iBoxY + 8 + iThick, uMark);
			pPainter->DrawLine(5, iBoxY + 8 + iThick, 10, iBoxY + 3 + iThick, uMark);
		}
	}
	const int iTextX = BOX_SIZE + TEXT_GAP;
	const int iTextY = (this->iHeight - Painter::LineHeight()) / 2;
	pPainter->DrawTextFit(iTextX, iTextY, this->Text(), bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT, this->iWidth - iTextX);
	if(this->ShowsFocus())
	{
		pPainter->DrawFocusRect(iTextX - 2, iTextY - 1, Painter::TextWidth(this->Text()) + 4, Painter::LineHeight() + 2, COLOR_TEXT);
	}
}

void CheckBox::OnClick(void)
{
	this->SetChecked(!this->bChecked);
	Control::OnClick();
}

bool CheckBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_SPACE && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->PerformClick();
		return true;
	}
	return false;
}

void CheckBox::OnMouseEnter(void)
{
	this->Invalidate();
}

void CheckBox::OnMouseLeave(void)
{
	this->Invalidate();
}

void CheckBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Invalidate();
}

void CheckBox::OnFontChanged(void)
{
	this->Fit();
	Control::OnFontChanged();
}

void CheckBox::OnTextChanged(void)
{
	this->Fit();
	this->Invalidate();
	Control::OnTextChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

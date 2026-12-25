///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_BUTTON_CPP_
#define _FORMS_BUTTON_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Button.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Button.h"
#include "Form.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IMAGE_GAP			8		//Between the picture and the text.

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Button::Button(void)
{
	this->iWidth = 88;
	this->iHeight = 26;
	this->SetTabStop(true);
	this->iDialogResult = 0;
	this->pImage = NULL;
}

void Button::SetImage(const Image *pImage)
{
	this->pImage = pImage;
	this->Invalidate();
}

int Button::ContentWidth(void)
{
	const int iTextWidth = Painter::MnemonicWidth(this->Text());
	return iTextWidth + (this->pImage ? this->pImage->Width() + (iTextWidth ? IMAGE_GAP : 0) : 0);
}

bool Button::OnMnemonic(char cLetter)
{
	if(cLetter && Painter::MnemonicOf(this->Text()) == cLetter)
	{
		this->PerformClick();
		return true;
	}
	return false;
}

void Button::OnClick(void)
{
	Control::OnClick();
	Form *pForm = this->iDialogResult ? this->FindForm() : NULL;
	if(pForm)
	{
		pForm->SetDialogResult(this->iDialogResult);
	}
}

void Button::OnPaint(Painter *pPainter)
{
	const bool bEnabled = this->Enabled();
	const bool bPressed = bEnabled && this->IsPressed();
	const bool bHot = bEnabled && this->IsMouseOver();

	const uint uBack = bPressed ? COLOR_BUTTON_PRESSED : bHot ? COLOR_BUTTON_HOT : COLOR_BUTTON;
	const bool bFocused = this->ShowsFocus();
	const uint uBorder = (bEnabled && (bPressed || bHot || bFocused)) ? COLOR_SELECT : COLOR_BUTTON_BORDER;
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, uBack);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, uBorder);
	if(bFocused)
	{
		pPainter->DrawRect(1, 1, this->iWidth - 2, this->iHeight - 2, uBorder);
	}
	//A "&" underlines the letter after it, like "&Yes".
	int iX = (this->iWidth - this->ContentWidth()) / 2;
	if(this->pImage)
	{
		pPainter->DrawImage(iX, (this->iHeight - this->pImage->Height()) / 2, this->pImage, bEnabled ? 255 : 128);
		iX += this->pImage->Width() + IMAGE_GAP;
	}
	pPainter->DrawMnemonic(iX, (this->iHeight - Painter::LineHeight()) / 2, this->Text(),
		bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT);
}

void Button::OnMouseEnter(void)
{
	this->Invalidate();
}

void Button::OnMouseLeave(void)
{
	this->Invalidate();
}

void Button::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Invalidate();
}

bool Button::OnKeyDown(const KEYPRESS *pKey)
{
	if((pKey->uKey == KEY_SPACE || pKey->uKey == KEY_RETURN) && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->PerformClick();
		return true;
	}
	return false;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

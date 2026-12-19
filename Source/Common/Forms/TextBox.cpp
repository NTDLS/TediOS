////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTBOX_CPP_
#define _FORMS_TEXTBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "TextBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXT_MARGIN		4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextBox::TextBox(void)
{
	this->iWidth = 160;
	this->iHeight = 24;
	this->iCaret = 0;
	this->iAnchor = 0;
	this->iScroll = 0;
	this->uMaxLength = 255;
	this->bReadOnly = false;
	this->bEditing = false;
	this->cPassword = 0;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_WINDOW);
}

void TextBox::SetMaxLength(uint uMaxLength)
{
	this->uMaxLength = uMaxLength;
}

void TextBox::SetReadOnly(bool bReadOnly)
{
	this->bReadOnly = bReadOnly;
	this->Invalidate();
}

void TextBox::SetPasswordChar(char cPassword)
{
	this->cPassword = cPassword;
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int TextBox::Length(void)
{
	return strlen(this->Text());
}

int TextBox::VisibleChars(void)
{
	const int iChars = (this->iWidth - 2 * TEXT_MARGIN) / CHAR_WIDTH;
	return (iChars > 1) ? iChars : 1;
}

void TextBox::Select(int iStart, int iLength)
{
	const int iTextLength = this->Length();
	iStart = (iStart < 0) ? 0 : (iStart > iTextLength) ? iTextLength : iStart;
	int iEnd = iStart + iLength;
	iEnd = (iEnd < 0) ? 0 : (iEnd > iTextLength) ? iTextLength : iEnd;
	this->iAnchor = iStart;
	this->iCaret = iEnd;
	this->ScrollToCaret();
	this->Invalidate();
}

void TextBox::SelectAll(void)
{
	this->Select(0, this->Length());
}

int TextBox::SelectionStart(void)
{
	return (this->iCaret < this->iAnchor) ? this->iCaret : this->iAnchor;
}

int TextBox::SelectionLength(void)
{
	return (this->iCaret < this->iAnchor) ? this->iAnchor - this->iCaret : this->iCaret - this->iAnchor;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextBox::MoveCaret(int iTo, bool bSelect)
{
	const int iTextLength = this->Length();
	this->iCaret = (iTo < 0) ? 0 : (iTo > iTextLength) ? iTextLength : iTo;
	if(!bSelect)
	{
		this->iAnchor = this->iCaret;
	}
	this->ScrollToCaret();
	this->Invalidate();
}

void TextBox::ScrollToCaret(void)
{
	const int iVisible = this->VisibleChars();
	if(this->iCaret < this->iScroll)
	{
		this->iScroll = this->iCaret;
	}
	else if(this->iCaret > this->iScroll + iVisible)
	{
		this->iScroll = this->iCaret - iVisible;
	}
	//No empty room at the end while there is text before the start.
	const int iMostScroll = this->Length() - iVisible;
	if(this->iScroll > iMostScroll)
	{
		this->iScroll = (iMostScroll > 0) ? iMostScroll : 0;
	}
}

int TextBox::CharAt(int iX)
{
	const int iOffset = iX - TEXT_MARGIN + CHAR_WIDTH / 2;
	const int iChar = this->iScroll + ((iOffset < 0) ? -1 : iOffset / CHAR_WIDTH);
	const int iTextLength = this->Length();
	return (iChar < 0) ? 0 : (iChar > iTextLength) ? iTextLength : iChar;
}

void TextBox::Replace(const char *sText, int iLength)
{
	const int iStart = this->SelectionStart();
	const int iSelected = this->SelectionLength();
	const int iTextLength = this->Length();
	const int iRoom = (int)this->uMaxLength - (iTextLength - iSelected);
	iLength = (iLength > iRoom) ? iRoom : iLength;
	iLength = (iLength < 0) ? 0 : iLength;
	if(iLength == 0 && iSelected == 0)
	{
		return;
	}

	char *sNew = (char *)malloc(iTextLength - iSelected + iLength + 1);
	if(!sNew)
	{
		return;
	}
	const char *sOld = this->Text();
	memcpy(sNew, sOld, iStart);
	memcpy(sNew + iStart, sText, iLength);
	strcpy(sNew + iStart + iLength, sOld + iStart + iSelected);

	this->iCaret = this->iAnchor = iStart + iLength;
	this->bEditing = true;
	this->SetText(sNew);
	this->bEditing = false;
	free(sNew);
	this->ScrollToCaret();
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TextBox::OnTextChanged(void)
{
	if(!this->bEditing)
	{
		this->iCaret = this->iAnchor = this->Length();
		this->iScroll = 0;
		this->ScrollToCaret();
	}
	Control::OnTextChanged();
}

void TextBox::OnResize(void)
{
	this->ScrollToCaret();
	Control::OnResize();
}

void TextBox::OnPaint(Painter *pPainter)
{
	const bool bEnabled = this->Enabled();
	const bool bFocused = this->ShowsFocus();
	const uint uFore = bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT;
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, (bEnabled && !this->bReadOnly) ? this->BackColor() : COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);

	const char *sText = this->Text();
	const int iTextLength = strlen(sText);
	const int iSelectStart = this->SelectionStart();
	const int iSelectEnd = iSelectStart + this->SelectionLength();
	const int iY = (this->iHeight - LINE_HEIGHT) / 2;
	for(int iChar = this->iScroll; iChar < iTextLength; iChar++)
	{
		const int iX = TEXT_MARGIN + (iChar - this->iScroll) * CHAR_WIDTH;
		if(iX + CHAR_WIDTH > this->iWidth - 2)
		{
			break;
		}
		const bool bSelected = (iChar >= iSelectStart && iChar < iSelectEnd);
		if(bSelected)
		{
			pPainter->FillRect(iX, iY, CHAR_WIDTH, LINE_HEIGHT, bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
		}
		const char sChar[2] = { this->cPassword ? this->cPassword : sText[iChar], 0 };
		pPainter->DrawText(iX, iY, sChar, (bSelected && bFocused) ? COLOR_SELECT_TEXT : uFore);
	}
	if(bFocused)
	{
		pPainter->FillRect(TEXT_MARGIN + (this->iCaret - this->iScroll) * CHAR_WIDTH, iY, 1, LINE_HEIGHT, uFore);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextBox::OnKeyDown(const KEYPRESS *pKey)
{
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	const char *sText = this->Text();
	const int iTextLength = strlen(sText);
	if(pKey->uModifiers & KEYMOD_ALT)
	{
		return false;
	}

	switch(pKey->uKey)
	{
		case KEY_ARROWLEFT:
			if(!bShift && this->SelectionLength())
			{
				this->MoveCaret(this->SelectionStart(), false);
			}
			else if(bCtrl)
			{
				int iTo = this->iCaret;
				while(iTo > 0 && sText[iTo - 1] == ' ')
				{
					iTo--;
				}
				while(iTo > 0 && sText[iTo - 1] != ' ')
				{
					iTo--;
				}
				this->MoveCaret(iTo, bShift);
			}
			else{
				this->MoveCaret(this->iCaret - 1, bShift);
			}
			return true;
		case KEY_ARROWRIGHT:
			if(!bShift && this->SelectionLength())
			{
				this->MoveCaret(this->SelectionStart() + this->SelectionLength(), false);
			}
			else if(bCtrl)
			{
				int iTo = this->iCaret;
				while(iTo < iTextLength && sText[iTo] != ' ')
				{
					iTo++;
				}
				while(iTo < iTextLength && sText[iTo] == ' ')
				{
					iTo++;
				}
				this->MoveCaret(iTo, bShift);
			}
			else{
				this->MoveCaret(this->iCaret + 1, bShift);
			}
			return true;
		case KEY_HOME:
			this->MoveCaret(0, bShift);
			return true;
		case KEY_END:
			this->MoveCaret(iTextLength, bShift);
			return true;
		case KEY_BACKSPACE:
			if(!this->bReadOnly && (this->SelectionLength() || this->iCaret > 0))
			{
				if(!this->SelectionLength())
				{
					this->iAnchor = this->iCaret - 1;
				}
				this->Replace("", 0);
			}
			return true;
		case KEY_DELETE:
			if(!this->bReadOnly && (this->SelectionLength() || this->iCaret < iTextLength))
			{
				if(!this->SelectionLength())
				{
					this->iAnchor = this->iCaret + 1;
				}
				this->Replace("", 0);
			}
			return true;
		case KEY_RETURN:
		case KEY_TAB:
		case KEY_ESCAPE:
			return false; //For the form.
	}

	if(bCtrl)
	{
		if(pKey->uKey == KEY_A)
		{
			this->SelectAll();
			return true;
		}
		return false;
	}
	const char cCharacter = pKey->cCharacter;
	if((byte)cCharacter >= 32 && cCharacter != 127)
	{
		if(!this->bReadOnly)
		{
			this->Replace(&cCharacter, 1);
		}
		return true;
	}
	return false;
}

void TextBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->MoveCaret(this->CharAt(pMouse->iX), (pMouse->uModifiers & KEYMOD_SHIFT) != 0);
	}
}

void TextBox::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if((pMouse->uButtons & MOUSEBUTTON_LEFT) && this->Focused())
	{
		this->MoveCaret(this->CharAt(pMouse->iX), true);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTBOX_CPP_
#define _FORMS_TEXTBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API/Clipboard.h"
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
	this->pEditMenu = NULL;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
}

TextBox::~TextBox(void)
{
	delete this->pEditMenu;
}

ContextMenu *TextBox::ClickMenu(void)
{
	if(this->GetContextMenu() || !this->Focus())
	{
		return this->GetContextMenu();
	}
	if(!this->pEditMenu)
	{
		this->pEditMenu = new EditMenu(this);
	}
	return this->pEditMenu;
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
	this->ScrollToCaret();
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int TextBox::Length(void)
{
	return strlen(this->Text());
}

int TextBox::WidthOf(int iChar)
{
	return Painter::CharWidth(this->cPassword ? this->cPassword : this->Text()[iChar]);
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
	const int iRoom = this->iWidth - 2 * TEXT_MARGIN;
	if(this->iCaret < this->iScroll)
	{
		this->iScroll = this->iCaret;
	}
	int iBefore = 0;
	for(int iChar = this->iScroll; iChar < this->iCaret; iChar++)
	{
		iBefore += this->WidthOf(iChar);
	}
	while(iBefore > iRoom && this->iScroll < this->iCaret)
	{
		iBefore -= this->WidthOf(this->iScroll++);
	}
	//No empty room at the end while there is text before the start.
	const int iTextLength = this->Length();
	int iShown = 0;
	for(int iChar = this->iScroll; iChar < iTextLength && iShown <= iRoom; iChar++)
	{
		iShown += this->WidthOf(iChar);
	}
	while(this->iScroll > 0 && iShown + this->WidthOf(this->iScroll - 1) <= iRoom)
	{
		iShown += this->WidthOf(--this->iScroll);
	}
}

int TextBox::CharAt(int iX)
{
	const int iTextLength = this->Length();
	int iChar = this->iScroll;
	if(iX < 0)
	{
		return (iChar > 0) ? iChar - 1 : 0; //Scrolls while the mouse selects.
	}
	int iLeft = TEXT_MARGIN;
	while(iChar < iTextLength && iX >= iLeft + this->WidthOf(iChar) / 2)
	{
		iLeft += this->WidthOf(iChar++);
	}
	return iChar;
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

bool TextBox::CanPaste(void)
{
	return !this->bReadOnly && Clipboard::HasText();
}

void TextBox::Copy(void)
{
	if(this->CanCopy())
	{
		(void)Clipboard::SetText(this->Text() + this->SelectionStart(), this->SelectionLength());
	}
}

void TextBox::Cut(void)
{
	if(this->CanCut())
	{
		this->Copy();
		this->Replace("", 0);
	}
}

//The first line of the clipboard that is not empty. Tabs become spaces.
void TextBox::Paste(void)
{
	uint uLength;
	char *pText = this->bReadOnly ? NULL : Clipboard::GetText(&uLength);
	if(!pText)
	{
		return;
	}
	uint uUsed = 0;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const char cChar = pText[uChar];
		if((cChar == '\n' || cChar == '\r') && uUsed)
		{
			break;
		}
		if((byte)cChar >= ' ' && cChar != 127)
		{
			pText[uUsed++] = cChar;
		}
		else if(cChar == '\t')
		{
			pText[uUsed++] = ' ';
		}
	}
	if(uUsed)
	{
		this->Replace(pText, uUsed);
	}
	free(pText);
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

void TextBox::OnFontChanged(void)
{
	this->ScrollToCaret();
	Control::OnFontChanged();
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
	const int iLineHeight = Painter::LineHeight();
	const int iY = (this->iHeight - iLineHeight) / 2;
	int iX = TEXT_MARGIN;
	int iCaretX = TEXT_MARGIN;
	for(int iChar = this->iScroll; iChar < iTextLength; iChar++)
	{
		const int iCharWidth = this->WidthOf(iChar);
		if(iX + iCharWidth > this->iWidth - 2)
		{
			break;
		}
		const bool bSelected = (iChar >= iSelectStart && iChar < iSelectEnd);
		if(bSelected)
		{
			pPainter->FillRect(iX, iY, iCharWidth, iLineHeight, bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
		}
		const char sChar[2] = { this->cPassword ? this->cPassword : sText[iChar], 0 };
		pPainter->DrawText(iX, iY, sChar, (bSelected && bFocused) ? COLOR_SELECT_TEXT : uFore);
		iX += iCharWidth;
		iCaretX = (iChar < this->iCaret) ? iX : iCaretX;
	}
	if(bFocused)
	{
		pPainter->FillRect(iCaretX, iY, 1, iLineHeight, uFore);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TextBox::TakesKey(const KEYPRESS *pKey)
{
	switch(pKey->uKey)
	{
		case KEY_INSERT:
		case KEY_DELETE:
		case KEY_BACKSPACE:
		case KEY_HOME:
		case KEY_END:
			return !(pKey->uModifiers & KEYMOD_ALT);
		case KEY_A:
		case KEY_X:
		case KEY_C:
		case KEY_V:
			return (pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT)) == KEYMOD_CTRL;
	}
	return false;
}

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
		case KEY_INSERT:
			if(bCtrl)
			{
				this->Copy();
			}
			else if(bShift)
			{
				this->Paste();
			}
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
			if(bShift)
			{
				this->Cut();
				return true;
			}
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
		switch(pKey->uKey)
		{
			case KEY_A:		this->SelectAll(); return true;
			case KEY_X:		this->Cut(); return true;
			case KEY_C:		this->Copy(); return true;
			case KEY_V:		this->Paste(); return true;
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

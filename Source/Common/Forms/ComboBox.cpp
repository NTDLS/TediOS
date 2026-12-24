////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COMBOBOX_CPP_
#define _FORMS_COMBOBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ComboBox, see ComboBox.h. The open list is a form of its own, without a frame, above the other windows.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "ComboBox.h"
#include "ListBox.h"
#include "Form.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ARROW_WIDTH		20
#define REOPEN_TIME		250		//Milliseconds after the list closed in which a click does not open it again.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ComboPopup : public Form {
public:
	ComboPopup(ComboBox *pCombo)
	{
		this->pCombo = pCombo;
		this->SetBorderStyle(FORMBORDER_NONE);
		this->SetShowInTaskbar(false);
		this->SetLayer(WINDOW_TOPMOST);
		this->SetMinimumSize(1, 1);
		this->List.SetBounds(0, 0, 100, 100);
		this->List.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->List.Click.Add(this, &ComboPopup::OnListClick);
		this->List.ItemActivated.Add(this, &ComboPopup::OnListClick);
		this->Add(&this->List);
		this->Deactivated.Add(this, &ComboPopup::OnDeactivated);
	}

	ListBox List;

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_ESCAPE || pKey->uKey == KEY_F4 || (pKey->uKey == KEY_ARROWUP && (pKey->uModifiers & KEYMOD_ALT)))
		{
			this->pCombo->CloseList();
			return true;
		}
		if(pKey->uKey == KEY_TAB)
		{
			this->OnListClick(NULL); //Like Windows: Tab takes the item that is selected.
			return true;
		}
		return false;
	}

private:
	void OnListClick(Component *pSender)
	{
		const int iIndex = this->List.SelectedIndex();
		this->pCombo->CloseList();
		if(iIndex >= 0)
		{
			this->pCombo->Chosen(iIndex);
		}
	}

	void OnDeactivated(Component *pSender)
	{
		this->pCombo->CloseList();
	}

	ComboBox *pCombo;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ComboBox::ComboBox(void)
{
	this->iSelected = -1;
	this->uClosedAt = 0;
	this->iWidth = 160;
	this->iHeight = 24;
	this->SetTabStop(true);
	this->pPopup = new ComboPopup(this);
}

ComboBox::~ComboBox(void)
{
	this->CloseList();
	delete this->pPopup;
}

ListBox *ComboBox::Items(void)
{
	return &this->pPopup->List;
}

int ComboBox::Add(const char *sText, void *pTag, uint uIcon)
{
	this->Invalidate();
	return this->Items()->Add(sText, pTag, uIcon);
}

void ComboBox::Remove(int iIndex)
{
	this->Items()->Remove(iIndex);
	if(iIndex == this->iSelected)
	{
		this->iSelected = -1;
		this->Invalidate();
		this->SelectedIndexChanged.Raise(this);
	}
	else if(iIndex < this->iSelected)
	{
		this->iSelected--;
	}
}

void ComboBox::Clear(void)
{
	this->Items()->Clear();
	this->SetSelectedIndex(-1);
	this->Invalidate();
}

int ComboBox::Count(void)
{
	return this->Items()->Count();
}

const char *ComboBox::ItemText(int iIndex)
{
	return this->Items()->ItemText(iIndex);
}

void *ComboBox::ItemTag(int iIndex)
{
	return this->Items()->ItemTag(iIndex);
}

int ComboBox::IndexOf(const char *sText)
{
	return this->Items()->IndexOf(sText);
}

void ComboBox::SetSelectedIndex(int iIndex)
{
	iIndex = (iIndex < -1 || iIndex >= this->Count()) ? -1 : iIndex;
	if(iIndex != this->iSelected)
	{
		this->iSelected = iIndex;
		this->Invalidate();
		this->SelectedIndexChanged.Raise(this);
	}
}

void ComboBox::Chosen(int iIndex)
{
	this->SetSelectedIndex(iIndex);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ComboBox::IsOpen(void)
{
	return this->pPopup->IsOpen();
}

void ComboBox::Open(void)
{
	Form *pForm = this->FindForm();
	if(this->IsOpen() || !pForm || !pForm->IsOpen() || !this->Count())
	{
		return;
	}
	ListBox *pList = this->Items();
	const int iRows = (this->Count() < COMBOBOX_MAX_ROWS) ? this->Count() : COMBOBOX_MAX_ROWS;
	const int iHeight = iRows * pList->RowHeight() + 2;
	const int iLeft = pForm->Left() + this->WindowX();
	int iTop = pForm->Top() + this->WindowY() + this->iHeight;
	const Rect rWork = Application::WorkArea();
	if(iTop + iHeight > rWork.Bottom())
	{
		iTop = pForm->Top() + this->WindowY() - iHeight; //Above it, where there is no room below.
	}
	this->pPopup->SetBounds(iLeft, iTop, this->iWidth, iHeight);
	pList->SetBounds(0, 0, this->iWidth, iHeight);
	pList->SetSelectedIndex(this->iSelected);
	ApplicationLoop::SetPopupOwner(pForm);
	if(!this->pPopup->Show())
	{
		ApplicationLoop::SetPopupOwner(NULL);
		return;
	}
	pList->Focus();
	this->Invalidate();
}

void ComboBox::CloseList(void)
{
	if(this->IsOpen())
	{
		this->pPopup->Close();
		this->uClosedAt = GetTickCount();
		ApplicationLoop::SetPopupOwner(NULL);
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ComboBox::OnPaint(Painter *pPainter)
{
	const bool bEnabled = this->Enabled();
	const bool bHot = bEnabled && (this->IsMouseOver() || this->IsOpen());
	const bool bFocused = this->ShowsFocus() || this->IsOpen();
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, bEnabled ? COLOR_WINDOW : COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, (bHot || bFocused) ? COLOR_SELECT : COLOR_BORDER);

	const int iArrowX = this->iWidth - ARROW_WIDTH;
	pPainter->FillRect(iArrowX, 1, ARROW_WIDTH - 1, this->iHeight - 2, bHot ? COLOR_BUTTON_HOT : COLOR_WINDOW);
	const uint uArrow = bEnabled ? RGB(64, 64, 64) : COLOR_GRAY_TEXT;
	const int iArrowY = this->iHeight / 2 - 2;
	for(int iLine = 0; iLine < 4; iLine++)
	{
		pPainter->FillRect(iArrowX + 6 + iLine, iArrowY + iLine, 8 - 2 * iLine, 1, uArrow);
	}

	const Rect rText = Rect(3, 3, iArrowX - 5, this->iHeight - 6);
	uint uText = bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT;
	if(this->ShowsFocus() && !this->IsOpen())
	{
		pPainter->FillRect(rText, COLOR_SELECT);
		uText = COLOR_SELECT_TEXT;
	}
	pPainter->DrawTextFit(rText.iX + 3, (this->iHeight - Painter::LineHeight()) / 2, this->SelectedText(), uText, rText.iWidth - 6);
}

void ComboBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	if(this->IsOpen())
	{
		this->CloseList();
	}
	else if(GetTickCount() - this->uClosedAt > REOPEN_TIME)
	{
		this->Open();
	}
}

void ComboBox::OnMouseEnter(void)
{
	this->Invalidate();
}

void ComboBox::OnMouseLeave(void)
{
	this->Invalidate();
}

bool ComboBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_F4 || (pKey->uKey == KEY_ARROWDOWN && (pKey->uModifiers & KEYMOD_ALT)))
	{
		this->Open();
		return true;
	}
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	const int iLast = this->Count() - 1;
	switch(pKey->uKey)
	{
		case KEY_ARROWUP:
			this->SetSelectedIndex((this->iSelected > 0) ? this->iSelected - 1 : 0);
			return true;
		case KEY_ARROWDOWN:
			this->SetSelectedIndex((this->iSelected < iLast) ? this->iSelected + 1 : iLast);
			return true;
		case KEY_HOME:
			this->SetSelectedIndex(0);
			return true;
		case KEY_END:
			this->SetSelectedIndex(iLast);
			return true;
	}
	return false;
}

bool ComboBox::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->Focused() || !this->Count())
	{
		return false;
	}
	int iNew = this->iSelected + pMouse->iWheel;
	iNew = (iNew < 0) ? 0 : (iNew >= this->Count()) ? this->Count() - 1 : iNew;
	this->SetSelectedIndex(iNew);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

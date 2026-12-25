////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LISTBOX_CPP_
#define _FORMS_LISTBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ListBox, see ListBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "ListBox.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXT_LEFT		4
#define DETAIL_GAP		16		//Between the text and the detail.
#define ICON_GAP		4

#define SELECT_ONLY			0		//Only this item.
#define SELECT_RANGE		1		//From the anchor to this item, and nothing else.
#define SELECT_RANGE_ADD	2		//From the anchor to this item, and the others stay.
#define SELECT_TOGGLE		3		//This item is added or removed.
#define SELECT_CURRENT		4		//It only becomes the current item.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ListBox::ListBox(void)
{
	this->pItems = NULL;
	this->iCount = 0;
	this->iCapacity = 0;
	this->iSelected = -1;
	this->iTop = 0;
	this->bBorder = true;
	this->bAlignUnits = false;
	this->iUnitWidth = -1;
	this->bDragging = false;
	this->iDropIndex = -1;
	this->bMultiSelect = false;
	this->iAnchor = -1;
	this->bClickPending = false;
	this->bClickDeselects = false;
	this->iWidth = 160;
	this->iHeight = 120;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
	this->Bar.Scroll.Add(this, &ListBox::OnScroll);
	this->Bar.SetVisible(false);
	Control::Add(&this->Bar);
	this->Layout();
}

ListBox::~ListBox(void)
{
	//Without the events: the form that handles them may be gone already.
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		free(this->pItems[iIndex].sText);
		free(this->pItems[iIndex].sDetail);
	}
	free(this->pItems);
}

char *ListBox::Copy(const char *sText)
{
	sText = sText ? sText : "";
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
	}
	return sCopy;
}

bool ListBox::Grow(void)
{
	if(this->iCount < this->iCapacity)
	{
		return true;
	}
	const int iCapacity = this->iCapacity ? this->iCapacity * 2 : 16;
	LISTITEM *pItems = (LISTITEM *)realloc(this->pItems, iCapacity * sizeof(LISTITEM));
	if(!pItems)
	{
		return false;
	}
	this->pItems = pItems;
	this->iCapacity = iCapacity;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ListBox::Add(const char *sText, void *pTag, uint uIcon)
{
	return this->Insert(this->iCount, sText, pTag, uIcon);
}

int ListBox::Insert(int iIndex, const char *sText, void *pTag, uint uIcon)
{
	iIndex = (iIndex < 0 || iIndex > this->iCount) ? this->iCount : iIndex;
	char *sCopy = Copy(sText);
	if(!sCopy || !this->Grow())
	{
		free(sCopy);
		return -1;
	}
	memmove(&this->pItems[iIndex + 1], &this->pItems[iIndex], (this->iCount - iIndex) * sizeof(LISTITEM));
	this->pItems[iIndex].sText = sCopy;
	this->pItems[iIndex].sDetail = NULL;
	this->pItems[iIndex].pTag = pTag;
	this->pItems[iIndex].uIcon = uIcon;
	this->pItems[iIndex].bSelected = false;
	this->iCount++;
	if(this->iSelected >= iIndex)
	{
		this->iSelected++;
	}
	if(this->iAnchor >= iIndex)
	{
		this->iAnchor++;
	}
	this->Layout();
	this->Invalidate();
	return iIndex;
}

void ListBox::Remove(int iIndex)
{
	if(iIndex < 0 || iIndex >= this->iCount)
	{
		return;
	}
	const bool bWasSelected = this->pItems[iIndex].bSelected;
	free(this->pItems[iIndex].sText);
	free(this->pItems[iIndex].sDetail);
	memmove(&this->pItems[iIndex], &this->pItems[iIndex + 1], (this->iCount - iIndex - 1) * sizeof(LISTITEM));
	this->iCount--;
	this->iUnitWidth = -1;
	this->iDropIndex = -1;
	this->iAnchor = (this->iAnchor > iIndex) ? this->iAnchor - 1 : (this->iAnchor == iIndex) ? -1 : this->iAnchor;
	this->Layout();
	this->Invalidate();
	if(this->bMultiSelect)
	{
		//The others stay selected. The current item becomes the next one.
		const int iOld = this->iSelected;
		if(this->iSelected > iIndex || this->iSelected >= this->iCount)
		{
			this->iSelected--;
		}
		if(bWasSelected || iOld == iIndex)
		{
			this->SelectedIndexChanged.Raise(this);
		}
	}
	else if(this->iSelected == iIndex)
	{
		this->iSelected = -1;
		this->SetSelectedIndex((iIndex < this->iCount) ? iIndex : this->iCount - 1);
		if(this->iSelected == -1)
		{
			this->SelectedIndexChanged.Raise(this);
		}
	}
	else if(this->iSelected > iIndex)
	{
		this->iSelected--;
	}
}

void ListBox::Clear(void)
{
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		free(this->pItems[iIndex].sText);
		free(this->pItems[iIndex].sDetail);
	}
	const bool bHadSelection = (this->iSelected != -1);
	this->iCount = 0;
	this->iUnitWidth = -1;
	this->iSelected = -1;
	this->iDropIndex = -1;
	this->iTop = 0;
	this->Bar.SetValue(0);
	this->Layout();
	this->Invalidate();
	if(bHadSelection)
	{
		this->SelectedIndexChanged.Raise(this);
	}
}

const char *ListBox::ItemText(int iIndex)
{
	return (iIndex >= 0 && iIndex < this->iCount) ? this->pItems[iIndex].sText : "";
}

void ListBox::SetItemText(int iIndex, const char *sText)
{
	char *sCopy = (iIndex >= 0 && iIndex < this->iCount) ? Copy(sText) : NULL;
	if(sCopy)
	{
		free(this->pItems[iIndex].sText);
		this->pItems[iIndex].sText = sCopy;
		this->Invalidate();
	}
}

void ListBox::SetItemDetail(int iIndex, const char *sDetail)
{
	if(iIndex >= 0 && iIndex < this->iCount)
	{
		free(this->pItems[iIndex].sDetail);
		this->pItems[iIndex].sDetail = sDetail ? Copy(sDetail) : NULL;
		this->iUnitWidth = -1;
		this->Invalidate();
	}
}

void ListBox::SetAlignUnits(bool bAlign)
{
	this->bAlignUnits = bAlign;
	this->Invalidate();
}

//Of all items, also those that are not displayed: the column does not move when the list scrolls.
int ListBox::UnitWidth(void)
{
	if(this->iUnitWidth < 0)
	{
		this->iUnitWidth = 0;
		for(int iIndex = 0; iIndex < this->iCount; iIndex++)
		{
			const char *sDetail = this->pItems[iIndex].sDetail;
			const int iSpace = sDetail ? LastIndexOf(sDetail, ' ') : -1;
			const int iWidth = (iSpace >= 0) ? Painter::TextWidth(sDetail + iSpace) : 0;
			this->iUnitWidth = (iWidth > this->iUnitWidth) ? iWidth : this->iUnitWidth;
		}
	}
	return this->iUnitWidth;
}

void *ListBox::ItemTag(int iIndex)
{
	return (iIndex >= 0 && iIndex < this->iCount) ? this->pItems[iIndex].pTag : NULL;
}

void ListBox::SetItemTag(int iIndex, void *pTag)
{
	if(iIndex >= 0 && iIndex < this->iCount)
	{
		this->pItems[iIndex].pTag = pTag;
	}
}

void ListBox::SetItemIcon(int iIndex, uint uIcon)
{
	if(iIndex >= 0 && iIndex < this->iCount)
	{
		this->pItems[iIndex].uIcon = uIcon;
		this->Invalidate();
	}
}

int ListBox::IndexOf(const char *sText)
{
	for(int iIndex = 0; iIndex < this->iCount; iIndex++)
	{
		if(strcmpi(this->pItems[iIndex].sText, sText) == 0)
		{
			return iIndex;
		}
	}
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ListBox::SetSelectedIndex(int iIndex)
{
	iIndex = (iIndex < -1 || iIndex >= this->iCount) ? -1 : iIndex;
	this->Select(iIndex, SELECT_ONLY);
}

void ListBox::Select(int iIndex, int iHow)
{
	bool bChanged = (iIndex != this->iSelected);
	this->iSelected = iIndex;
	if(!this->bMultiSelect)
	{
		this->iAnchor = iIndex;
	}
	else if(iHow == SELECT_TOGGLE)
	{
		if(iIndex >= 0)
		{
			this->pItems[iIndex].bSelected = !this->pItems[iIndex].bSelected;
			bChanged = true;
		}
		this->iAnchor = iIndex;
	}
	else if(iHow != SELECT_CURRENT)
	{
		if(iHow == SELECT_ONLY || this->iAnchor < 0)
		{
			this->iAnchor = iIndex;
		}
		const int iFrom = (this->iAnchor < iIndex) ? this->iAnchor : iIndex;
		const int iTo = (this->iAnchor < iIndex) ? iIndex : this->iAnchor;
		for(int iItem = 0; iItem < this->iCount; iItem++)
		{
			const bool bInRange = (iIndex >= 0 && iItem >= iFrom && iItem <= iTo);
			const bool bNew = bInRange || (iHow == SELECT_RANGE_ADD && this->pItems[iItem].bSelected);
			if(bNew != this->pItems[iItem].bSelected)
			{
				this->pItems[iItem].bSelected = bNew;
				bChanged = true;
			}
		}
	}
	if(bChanged)
	{
		this->EnsureVisible(iIndex);
		this->Invalidate();
		this->SelectedIndexChanged.Raise(this);
	}
}

void ListBox::SetMultiSelect(bool bMulti)
{
	this->bMultiSelect = bMulti;
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		this->pItems[iItem].bSelected = (iItem == this->iSelected);
	}
	this->iAnchor = this->iSelected;
	this->Invalidate();
}

bool ListBox::IsSelected(int iIndex)
{
	if(iIndex < 0 || iIndex >= this->iCount)
	{
		return false;
	}
	return this->bMultiSelect ? this->pItems[iIndex].bSelected : (iIndex == this->iSelected);
}

void ListBox::SetItemSelected(int iIndex, bool bSelected)
{
	if(!this->bMultiSelect)
	{
		if(bSelected || iIndex == this->iSelected)
		{
			this->SetSelectedIndex(bSelected ? iIndex : -1);
		}
		return;
	}
	if(iIndex < 0 || iIndex >= this->iCount || this->pItems[iIndex].bSelected == bSelected)
	{
		return;
	}
	this->pItems[iIndex].bSelected = bSelected;
	this->Invalidate();
	this->SelectedIndexChanged.Raise(this);
}

int ListBox::SelectedCount(void)
{
	if(!this->bMultiSelect)
	{
		return (this->iSelected >= 0) ? 1 : 0;
	}
	int iSelected = 0;
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		iSelected += this->pItems[iItem].bSelected ? 1 : 0;
	}
	return iSelected;
}

void ListBox::SelectAll(void)
{
	if(!this->bMultiSelect || this->iCount == 0)
	{
		return;
	}
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		this->pItems[iItem].bSelected = true;
	}
	if(this->iSelected < 0)
	{
		this->iSelected = 0;
	}
	this->Invalidate();
	this->SelectedIndexChanged.Raise(this);
}

void ListBox::ClearSelection(void)
{
	if(!this->bMultiSelect)
	{
		this->SetSelectedIndex(-1);
		return;
	}
	if(this->SelectedCount() == 0)
	{
		return;
	}
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		this->pItems[iItem].bSelected = false;
	}
	this->Invalidate();
	this->SelectedIndexChanged.Raise(this);
}

void ListBox::EnsureVisible(int iIndex)
{
	if(iIndex < 0 || iIndex >= this->iCount)
	{
		return;
	}
	const int iRows = this->VisibleRows();
	int iTop = this->iTop;
	if(iIndex < iTop)
	{
		iTop = iIndex;
	}
	else if(iIndex >= iTop + iRows)
	{
		iTop = iIndex - iRows + 1;
	}
	if(iTop != this->iTop)
	{
		this->Bar.SetValue(iTop);
		this->iTop = this->Bar.Value();
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Rect ListBox::Inside(void)
{
	const int iBorder = this->bBorder ? 1 : 0;
	const int iBar = this->Bar.Visible() ? SCROLLBAR_SIZE : 0;
	return Rect(iBorder, iBorder, this->iWidth - 2 * iBorder - iBar, this->iHeight - 2 * iBorder);
}

int ListBox::VisibleRows(void)
{
	const int iRows = this->Inside().iHeight / Painter::RowHeight();
	return (iRows > 0) ? iRows : 1;
}

void ListBox::Layout(void)
{
	const int iBorder = this->bBorder ? 1 : 0;
	const int iRows = (this->iHeight - 2 * iBorder) / Painter::RowHeight();
	this->Bar.SetVisible(this->iCount > iRows);
	this->Bar.SetBounds(this->iWidth - iBorder - SCROLLBAR_SIZE, iBorder, SCROLLBAR_SIZE, this->iHeight - 2 * iBorder);
	this->Bar.SetRange(this->iCount, (iRows > 0) ? iRows : 1);
	this->Bar.SetValue(this->iTop);
	if(this->iTop != this->Bar.Value())
	{
		this->iTop = this->Bar.Value();
		this->Invalidate();
	}
}

int ListBox::ItemAt(int iY)
{
	const Rect rInside = this->Inside();
	if(iY < rInside.iY)
	{
		return -1;
	}
	const int iIndex = this->iTop + (iY - rInside.iY) / Painter::RowHeight();
	return (iIndex < this->iCount) ? iIndex : -1;
}

void ListBox::OnScroll(Component *pSender)
{
	this->iTop = this->Bar.Value();
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ListBox::OnDragOver(int iX, int iY)
{
	//Near the top or the bottom it scrolls, one item for each move.
	const Rect rInside = this->Inside();
	if(iY < rInside.iY + Painter::RowHeight() / 2 && this->iTop > 0)
	{
		this->EnsureVisible(this->iTop - 1);
	}
	else if(iY >= rInside.Bottom() - Painter::RowHeight() / 2)
	{
		const int iBelow = this->iTop + this->VisibleRows();
		if(iBelow < this->iCount)
		{
			this->EnsureVisible(iBelow);
		}
	}
	this->iDropIndex = this->ItemAt(iY);
}

void ListBox::OnDragLeave(void)
{
	this->iDropIndex = -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ListBox::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	if(this->bBorder)
	{
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, this->ShowsFocus() ? COLOR_SELECT : COLOR_BORDER);
	}
	const Rect rInside = this->Inside();
	const bool bFocused = this->ShowsFocus();
	const bool bEnabled = this->Enabled();
	int iY = rInside.iY;
	for(int iIndex = this->iTop; iIndex < this->iCount && iY < rInside.Bottom(); iIndex++, iY += Painter::RowHeight())
	{
		const LISTITEM *pItem = &this->pItems[iIndex];
		const bool bSelected = this->IsSelected(iIndex);
		uint uText = bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT;
		if(bSelected)
		{
			pPainter->FillRect(rInside.iX, iY, rInside.iWidth, Painter::RowHeight(), bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
			uText = bFocused ? COLOR_SELECT_TEXT : uText;
		}
		if(this->bMultiSelect && bFocused && iIndex == this->iSelected && !bSelected)
		{
			pPainter->DrawRect(rInside.iX, iY, rInside.iWidth, Painter::RowHeight(), COLOR_SELECT); //The current item.
		}
		if(iIndex == this->iDropIndex && this->DropShown())
		{
			pPainter->DrawRect(rInside.iX, iY, rInside.iWidth, Painter::RowHeight(), COLOR_SELECT);
			pPainter->DrawRect(rInside.iX + 1, iY + 1, rInside.iWidth - 2, Painter::RowHeight() - 2, COLOR_SELECT);
		}
		int iTextX = rInside.iX + TEXT_LEFT;
		if(pItem->uIcon)
		{
			pPainter->DrawIcon(iTextX, iY + (Painter::RowHeight() - ICON_SIZE) / 2, pItem->uIcon);
			iTextX += ICON_SIZE + ICON_GAP;
		}
		const int iTextY = iY + (Painter::RowHeight() - Painter::LineHeight()) / 2;
		int iRight = rInside.Right() - TEXT_LEFT;
		if(pItem->sDetail)
		{
			//With a unit, the numbers end where the units start.
			const int iSpace = this->bAlignUnits ? LastIndexOf(pItem->sDetail, ' ') : -1;
			const int iDetailWidth = Painter::TextWidth(pItem->sDetail)
				+ ((iSpace >= 0) ? this->UnitWidth() - Painter::TextWidth(pItem->sDetail + iSpace) : 0);
			pPainter->DrawText(iRight - iDetailWidth, iTextY, pItem->sDetail, bSelected && bFocused ? uText : COLOR_GRAY_TEXT);
			iRight -= iDetailWidth + DETAIL_GAP;
		}
		pPainter->DrawTextFit(iTextX, iTextY, pItem->sText, uText, iRight - iTextX);
	}
	if(this->bBorder) //Again: a row that is cut off at the bottom covers it.
	{
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ListBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	const int iIndex = this->ItemAt(pMouse->iY);
	const bool bLeft = (pMouse->uChanged & MOUSEBUTTON_LEFT) != 0;
	const uint uModifiers = pMouse->uModifiers;
	this->bClickPending = false;
	if(!this->bMultiSelect)
	{
		if(iIndex >= 0)
		{
			this->SetSelectedIndex(iIndex);
		}
	}
	else if(iIndex < 0)
	{
		if(!(uModifiers & (KEYMOD_CTRL | KEYMOD_SHIFT)))
		{
			this->ClearSelection(); //A click below the items.
		}
	}
	else if(bLeft && (uModifiers & KEYMOD_SHIFT))
	{
		this->Select(iIndex, (uModifiers & KEYMOD_CTRL) ? SELECT_RANGE_ADD : SELECT_RANGE);
	}
	else if(bLeft && (uModifiers & KEYMOD_CTRL) && !this->pItems[iIndex].bSelected)
	{
		this->Select(iIndex, SELECT_TOGGLE);
	}
	else if(this->pItems[iIndex].bSelected)
	{
		//The selection stays, so that all of it can be dragged. A click selects only this one when it is
		//released, and with Ctrl all but this one.
		this->Select(iIndex, SELECT_CURRENT);
		this->iAnchor = iIndex;
		this->bClickPending = bLeft;
		this->bClickDeselects = (uModifiers & KEYMOD_CTRL) != 0;
	}
	else{
		this->Select(iIndex, SELECT_ONLY);
	}
	this->bDragging = bLeft && !(uModifiers & KEYMOD_CTRL);
	this->bItemPressed = this->IsSelected(iIndex);
}

void ListBox::OnMouseUp(const MOUSEEVENT *pMouse)
{
	//bItemPressed is cleared when the item is dragged.
	if(this->bClickPending && this->bItemPressed && (pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		this->Select(this->iSelected, this->bClickDeselects ? SELECT_TOGGLE : SELECT_ONLY);
	}
	this->bClickPending = false;
	this->bDragging = false;
}

void ListBox::FollowMouse(int iIndex)
{
	if(iIndex < 0 || iIndex == this->iSelected)
	{
		return;
	}
	this->bClickPending = false;
	if(this->bMultiSelect)
	{
		this->Select(iIndex, SELECT_RANGE);
	}
	else{
		this->SetSelectedIndex(iIndex);
	}
}

void ListBox::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(!this->bDragging || !(pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		this->bDragging = false;
		return;
	}
	//Above or below the list it scrolls, one item for each move.
	const Rect rInside = this->Inside();
	if(pMouse->iY < rInside.iY)
	{
		this->FollowMouse((this->iSelected > 0) ? this->iSelected - 1 : 0);
	}
	else if(pMouse->iY >= rInside.Bottom())
	{
		this->FollowMouse((this->iSelected < this->iCount - 1) ? this->iSelected + 1 : this->iCount - 1);
	}
	else{
		this->FollowMouse(this->ItemAt(pMouse->iY));
	}
}

bool ListBox::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->Bar.IsNeeded())
	{
		return false;
	}
	this->Bar.SetValue(this->iTop + pMouse->iWheel * Application::Prefs()->WheelLines());
	this->OnScroll(&this->Bar);
	return true;
}

void ListBox::OnDoubleClick(void)
{
	if(this->bItemPressed && this->iSelected >= 0) //Not below the items.
	{
		this->ItemActivated.Raise(this);
	}
	Control::OnDoubleClick();
}

bool ListBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & KEYMOD_ALT)
	{
		return false;
	}
	if(pKey->uModifiers & KEYMOD_CTRL)
	{
		if(this->bMultiSelect && pKey->uKey == KEY_A)
		{
			this->SelectAll();
			return true;
		}
		if(this->bMultiSelect && pKey->uKey == KEY_SPACE && this->iSelected >= 0)
		{
			this->Select(this->iSelected, SELECT_TOGGLE);
			return true;
		}
		return false;
	}
	const bool bShift = this->bMultiSelect && (pKey->uModifiers & KEYMOD_SHIFT);
	const int iRows = this->VisibleRows();
	int iNew = this->iSelected;
	switch(pKey->uKey)
	{
		case KEY_ARROWUP:
			iNew = (iNew > 0) ? iNew - 1 : 0;
			break;
		case KEY_ARROWDOWN:
			iNew = iNew + 1;
			break;
		case KEY_PAGEUP:
			iNew = iNew - (iRows - 1);
			break;
		case KEY_PAGEDOWN:
			iNew = (iNew < 0 ? 0 : iNew) + (iRows - 1);
			break;
		case KEY_HOME:
			iNew = 0;
			break;
		case KEY_END:
			iNew = this->iCount - 1;
			break;
		case KEY_RETURN:
			if(this->iSelected >= 0 && !this->ItemActivated.IsEmpty())
			{
				this->ItemActivated.Raise(this);
				return true;
			}
			return false; //For the accept button of the form.
		default:
		{
			//A letter: the next item that starts with it, after the selected one.
			const char cChar = pKey->cCharacter;
			if(cChar <= ' ' || !this->iCount)
			{
				return false;
			}
			const char cLower = (cChar >= 'A' && cChar <= 'Z') ? (char)(cChar - 'A' + 'a') : cChar;
			for(int iStep = 1; iStep <= this->iCount; iStep++)
			{
				const int iIndex = (this->iSelected + iStep + this->iCount) % this->iCount;
				char cFirst = this->pItems[iIndex].sText[0];
				cFirst = (cFirst >= 'A' && cFirst <= 'Z') ? (char)(cFirst - 'A' + 'a') : cFirst;
				if(cFirst == cLower)
				{
					this->SetSelectedIndex(iIndex);
					break;
				}
			}
			return true;
		}
	}
	if(this->iCount)
	{
		iNew = (iNew >= this->iCount) ? this->iCount - 1 : (iNew < 0) ? 0 : iNew;
		this->Select(iNew, bShift ? SELECT_RANGE : SELECT_ONLY);
	}
	return true;
}

void ListBox::OnResize(void)
{
	this->Layout();
	this->EnsureVisible(this->iSelected);
	Control::OnResize();
}

void ListBox::OnFontChanged(void)
{
	this->iUnitWidth = -1;
	this->Layout();
	Control::OnFontChanged();
}

void ListBox::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void ListBox::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

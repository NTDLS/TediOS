////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LISTVIEW_CPP_
#define _FORMS_LISTVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ListView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "ListView.h"
#include "Application.h"
#include "CheckBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CELL_LEFT		6
#define HEAD_HEIGHT		22
#define CHECK_WIDTH		(CHECKBOX_SIZE + 6)		//What a check box takes from the first cell.
#define ICON_WIDTH		(ICON_SIZE + 4)			//And an icon.
#define MIN_COLUMN		24
#define BORDER_GRAB		3						//Pixels beside a line of the head that take it too.

#define SELECT_ONLY			0		//Only this row.
#define SELECT_RANGE		1		//From the anchor to this row, and nothing else.
#define SELECT_RANGE_ADD	2		//From the anchor to this row, and the others stay.
#define SELECT_TOGGLE		3		//This row is added or removed.
#define SELECT_CURRENT		4		//It only becomes the current row.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ListView::ListView(void)
{
	this->iColumns = 0;
	this->pRows = NULL;
	this->iRows = 0;
	this->iCapacity = 0;
	this->iSelected = -1;
	this->iTop = 0;
	this->iSort = -1;
	this->bSortDown = false;
	this->bOnRow = false;
	this->bCheckBoxes = false;
	this->bMultiSelect = false;
	this->bIcons = false;
	this->iAnchor = -1;
	this->bClickPending = false;
	this->bClickDeselects = false;
	this->iDropRow = -1;
	this->iHotBorder = -1;
	this->iSizing = -1;
	this->iSizingX = 0;
	this->iSizingLeft = 0;
	this->iSizingRight = 0;
	this->iWidth = 320;
	this->iHeight = 160;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
	this->Bar.Scroll.Add(this, &ListView::OnScroll);
	this->Bar.SetVisible(false);
	Control::Add(&this->Bar);
	this->Layout();
}

ListView::~ListView(void)
{
	for(int iRow = 0; iRow < this->iRows; iRow++)
	{
		this->FreeRow(iRow);
	}
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		free(this->Columns[iColumn].sText);
	}
	free(this->pRows);
}

void ListView::FreeRow(int iRow)
{
	for(int iColumn = 0; iColumn < LISTVIEW_MAX_COLUMNS; iColumn++)
	{
		free(this->pRows[iRow].sCells[iColumn]);
	}
}

int ListView::AddColumn(const char *sText, int iWidth, bool bRight)
{
	if(this->iColumns == LISTVIEW_MAX_COLUMNS)
	{
		return -1;
	}
	COLUMN *pColumn = &this->Columns[this->iColumns];
	pColumn->sText = DuplicateText(sText);
	pColumn->iWidth = iWidth;
	pColumn->bRight = bRight;
	pColumn->bUnits = false;
	pColumn->iUnitWidth = -1;
	return this->iColumns++;
}

void ListView::SetColumnWidth(int iColumn, int iWidth)
{
	if(iColumn >= 0 && iColumn < this->iColumns)
	{
		this->Columns[iColumn].iWidth = iWidth;
		this->Invalidate();
	}
}

void ListView::SetColumnUnits(int iColumn)
{
	if(iColumn >= 0 && iColumn < this->iColumns)
	{
		this->Columns[iColumn].bUnits = true;
		this->Invalidate();
	}
}

//Of all rows, also those that are not displayed: the numbers do not move when the list scrolls.
int ListView::UnitWidth(int iColumn)
{
	COLUMN *pColumn = &this->Columns[iColumn];
	if(pColumn->iUnitWidth < 0)
	{
		pColumn->iUnitWidth = 0;
		for(int iRow = 0; iRow < this->iRows; iRow++)
		{
			const char *sText = this->Cell(iRow, iColumn);
			const int iSpace = LastIndexOf(sText, ' ');
			const int iWidth = (iSpace >= 0) ? Painter::TextWidth(sText + iSpace) : 0;
			pColumn->iUnitWidth = (iWidth > pColumn->iUnitWidth) ? iWidth : pColumn->iUnitWidth;
		}
	}
	return pColumn->iUnitWidth;
}

void ListView::SetRowCount(int iRows)
{
	if(iRows == this->iRows)
	{
		return;
	}
	if(iRows > this->iCapacity)
	{
		ROW *pRows = (ROW *)realloc(this->pRows, (iRows + 16) * sizeof(ROW));
		if(!pRows)
		{
			return;
		}
		this->pRows = pRows;
		this->iCapacity = iRows + 16;
	}
	if(iRows > this->iRows)
	{
		memset(&this->pRows[this->iRows], 0, (iRows - this->iRows) * sizeof(ROW));
	}
	for(int iRow = iRows; iRow < this->iRows; iRow++)
	{
		this->FreeRow(iRow);
	}
	this->iRows = iRows;
	this->iDropRow = -1;
	this->iAnchor = (this->iAnchor < iRows) ? this->iAnchor : -1;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		this->Columns[iColumn].iUnitWidth = -1;
	}
	this->Layout();
	this->Invalidate();
	if(this->iSelected >= iRows)
	{
		this->iSelected = -1;
		this->SelectedRowChanged.Raise(this);
	}
}

void ListView::SetCell(int iRow, int iColumn, const char *sText)
{
	if(iRow < 0 || iRow >= this->iRows || iColumn < 0 || iColumn >= this->iColumns || strcmp(this->Cell(iRow, iColumn), sText) == 0)
	{
		return;
	}
	char *sCopy = DuplicateText(sText);
	if(sCopy)
	{
		free(this->pRows[iRow].sCells[iColumn]);
		this->pRows[iRow].sCells[iColumn] = sCopy;
		if(this->Columns[iColumn].bUnits)
		{
			this->Columns[iColumn].iUnitWidth = -1;
			this->Invalidate();
		}
		this->InvalidateRow(iRow);
	}
}

void ListView::SetRowIcon(int iRow, uint uIcon)
{
	if(iRow >= 0 && iRow < this->iRows && this->pRows[iRow].uIcon != uIcon)
	{
		this->pRows[iRow].uIcon = uIcon;
		this->bIcons = true;
		this->InvalidateRow(iRow);
	}
}

void ListView::InvalidateRow(int iRow)
{
	if(iRow >= this->iTop)
	{
		this->Invalidate(Rect(0, 1 + HEAD_HEIGHT + (iRow - this->iTop) * Painter::RowHeight(), this->iWidth, Painter::RowHeight()));
	}
}

void ListView::SetCheckBoxes(bool bCheckBoxes)
{
	this->bCheckBoxes = bCheckBoxes;
	this->Invalidate();
}

void ListView::SetRowChecked(int iRow, bool bChecked)
{
	if(iRow >= 0 && iRow < this->iRows && this->pRows[iRow].bChecked != bChecked)
	{
		this->pRows[iRow].bChecked = bChecked;
		this->InvalidateRow(iRow);
	}
}

bool ListView::RowChecked(int iRow)
{
	return iRow >= 0 && iRow < this->iRows && this->pRows[iRow].bChecked;
}

void ListView::ToggleCheck(void)
{
	this->SetRowChecked(this->iSelected, !this->RowChecked(this->iSelected));
	this->RowCheckChanged.Raise(this);
}

const char *ListView::Cell(int iRow, int iColumn)
{
	const char *sText = (iRow >= 0 && iRow < this->iRows && iColumn >= 0 && iColumn < this->iColumns) ? this->pRows[iRow].sCells[iColumn] : NULL;
	return sText ? sText : "";
}

void ListView::SetRowTag(int iRow, uint uTag)
{
	if(iRow >= 0 && iRow < this->iRows)
	{
		this->pRows[iRow].uTag = uTag;
	}
}

uint ListView::RowTag(int iRow)
{
	return (iRow >= 0 && iRow < this->iRows) ? this->pRows[iRow].uTag : 0;
}

void ListView::SetSort(int iColumn, bool bDown)
{
	this->iSort = iColumn;
	this->bSortDown = bDown;
	this->Invalidate(Rect(0, 0, this->iWidth, HEAD_HEIGHT + 1));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The selection.

void ListView::SetSelectedRow(int iRow)
{
	this->Select((iRow < 0 || iRow >= this->iRows) ? -1 : iRow, SELECT_ONLY);
}

void ListView::Select(int iRow, int iHow)
{
	bool bChanged = iRow != this->iSelected;
	this->iSelected = iRow;
	if(this->bMultiSelect && iHow == SELECT_TOGGLE)
	{
		if(iRow >= 0)
		{
			this->pRows[iRow].bSelected = !this->pRows[iRow].bSelected;
			bChanged = true;
		}
		this->iAnchor = iRow;
	}
	else if(this->bMultiSelect && iHow != SELECT_CURRENT)
	{
		if(iHow == SELECT_ONLY || this->iAnchor < 0)
		{
			this->iAnchor = iRow;
		}
		const int iFrom = (this->iAnchor < iRow) ? this->iAnchor : iRow;
		const int iTo = (this->iAnchor < iRow) ? iRow : this->iAnchor;
		for(int iOther = 0; iOther < this->iRows; iOther++)
		{
			const bool bNew = (iRow >= 0 && iOther >= iFrom && iOther <= iTo) || (iHow == SELECT_RANGE_ADD && this->pRows[iOther].bSelected);
			bChanged = bChanged || bNew != this->pRows[iOther].bSelected;
			this->pRows[iOther].bSelected = bNew;
		}
	}
	if(bChanged)
	{
		this->Invalidate();
		this->SelectedRowChanged.Raise(this);
	}
	this->EnsureVisible(iRow);
}

void ListView::SetMultiSelect(bool bMulti)
{
	this->bMultiSelect = bMulti;
	for(int iRow = 0; iRow < this->iRows; iRow++)
	{
		this->pRows[iRow].bSelected = (iRow == this->iSelected);
	}
	this->iAnchor = this->iSelected;
	this->Invalidate();
}

bool ListView::IsSelected(int iRow)
{
	return iRow >= 0 && iRow < this->iRows && (this->bMultiSelect ? this->pRows[iRow].bSelected : iRow == this->iSelected);
}

void ListView::SetRowSelected(int iRow, bool bSelected)
{
	if(iRow >= 0 && iRow < this->iRows && this->pRows[iRow].bSelected != bSelected)
	{
		this->pRows[iRow].bSelected = bSelected;
		this->Invalidate();
	}
}

void ListView::SetCurrentRow(int iRow)
{
	this->iSelected = (iRow >= 0 && iRow < this->iRows) ? iRow : -1;
	this->iAnchor = this->iSelected;
	this->Invalidate();
}

int ListView::SelectedCount(void)
{
	int iCount = 0;
	for(int iRow = 0; iRow < this->iRows; iRow++)
	{
		iCount += this->IsSelected(iRow) ? 1 : 0;
	}
	return iCount;
}

void ListView::SelectAll(void)
{
	if(this->bMultiSelect && this->iRows)
	{
		for(int iRow = 0; iRow < this->iRows; iRow++)
		{
			this->pRows[iRow].bSelected = true;
		}
		this->iSelected = (this->iSelected < 0) ? 0 : this->iSelected;
		this->Invalidate();
		this->SelectedRowChanged.Raise(this);
	}
}

void ListView::SelectTag(uint uTag)
{
	int iRow = this->iRows - 1;
	while(iRow >= 0 && this->pRows[iRow].uTag != uTag)
	{
		iRow--;
	}
	if(iRow != this->iSelected)
	{
		const bool bLost = iRow < 0;
		this->iSelected = iRow;
		this->Invalidate();
		if(bLost)
		{
			this->SelectedRowChanged.Raise(this);
		}
	}
}

void ListView::EnsureVisible(int iRow)
{
	if(iRow < 0)
	{
		return;
	}
	const int iVisible = this->VisibleRows();
	const int iTop = (iRow < this->iTop) ? iRow : (iRow >= this->iTop + iVisible) ? iRow - iVisible + 1 : this->iTop;
	if(iTop != this->iTop)
	{
		this->Bar.SetValue(iTop);
		this->iTop = this->Bar.Value();
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ListView::VisibleRows(void)
{
	const int iVisible = (this->iHeight - HEAD_HEIGHT - 2) / Painter::RowHeight();
	return (iVisible > 0) ? iVisible : 1;
}

void ListView::Layout(void)
{
	const int iVisible = this->VisibleRows();
	this->Bar.SetVisible(this->iRows > iVisible);
	this->Bar.SetBounds(this->iWidth - 1 - SCROLLBAR_SIZE, 1 + HEAD_HEIGHT, SCROLLBAR_SIZE, this->iHeight - 2 - HEAD_HEIGHT);
	this->Bar.SetRange(this->iRows, iVisible);
	this->Bar.SetValue(this->iTop);
	this->iTop = this->Bar.Value();
}

//The first one with a width of 0 gets what the others leave.
int ListView::ColumnWidth(int iColumn)
{
	if(this->Columns[iColumn].iWidth)
	{
		return this->Columns[iColumn].iWidth;
	}
	int iLeft = this->iWidth - 2 - SCROLLBAR_SIZE;
	for(int iOther = 0; iOther < this->iColumns; iOther++)
	{
		iLeft -= this->Columns[iOther].iWidth;
	}
	return (iLeft > 40) ? iLeft : 40;
}

void ListView::OnScroll(Component *pSender)
{
	this->iTop = this->Bar.Value();
	this->Invalidate();
}

void ListView::PaintCell(Painter *pPainter, int iX, int iY, int iColumn, const char *sText, uint uColor, uint uIcon, bool bHead)
{
	int iBefore = (this->bCheckBoxes && iColumn == 0) ? CHECK_WIDTH : 0;
	if(this->bIcons && iColumn == 0 && !bHead)
	{
		if(uIcon)
		{
			pPainter->DrawIcon(iX + CELL_LEFT + iBefore, iY + (Painter::LineHeight() - ICON_SIZE) / 2, uIcon);
		}
		iBefore += ICON_WIDTH;
	}
	const COLUMN *pColumn = &this->Columns[iColumn];
	const int iRoom = this->ColumnWidth(iColumn) - 2 * CELL_LEFT - iBefore;
	int iText = Painter::TextWidth(sText);
	if(pColumn->bUnits && !bHead && sText[0])
	{
		//The numbers end where the units start.
		const int iSpace = LastIndexOf(sText, ' ');
		iText += this->UnitWidth(iColumn) - ((iSpace >= 0) ? Painter::TextWidth(sText + iSpace) : 0);
	}
	const int iLeft = (pColumn->bRight && iText < iRoom) ? iRoom - iText : 0;
	pPainter->DrawTextFit(iX + CELL_LEFT + iBefore + iLeft, iY, sText, uColor, iRoom);
}

void ListView::PaintHead(Painter *pPainter)
{
	pPainter->FillRect(1, 1, this->iWidth - 2, HEAD_HEIGHT, COLOR_HEADER);
	int iX = 1;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const int iWidth = this->ColumnWidth(iColumn);
		this->PaintCell(pPainter, iX, 1 + (HEAD_HEIGHT - Painter::LineHeight()) / 2, iColumn, this->Columns[iColumn].sText, COLOR_TEXT, ICON_NONE, true);
		if(iColumn == this->iSort)
		{
			//A small arrow at the top, in the middle of the column.
			const int iMiddle = iX + iWidth / 2;
			const int iTip = this->bSortDown ? 5 : 2;
			const int iBase = this->bSortDown ? 2 : 5;
			pPainter->FillTriangle(iMiddle - 4, iBase, iMiddle + 4, iBase, iMiddle, iTip, COLOR_SELECT);
		}
		iX += iWidth;
		const bool bHot = iColumn == ((this->iSizing >= 0) ? this->iSizing : this->iHotBorder);
		pPainter->FillRect(bHot ? iX - 2 : iX - 1, bHot ? 1 : 4, bHot ? 3 : 1, bHot ? HEAD_HEIGHT - 1 : HEAD_HEIGHT - 6, bHot ? COLOR_SELECT : COLOR_BORDER);
	}
	pPainter->FillRect(1, HEAD_HEIGHT, this->iWidth - 2, 1, COLOR_BORDER);
}

void ListView::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const bool bFocused = this->ShowsFocus();
	const Rect rClip = pPainter->Clip();
	const int iRight = this->iWidth - 1 - (this->Bar.Visible() ? SCROLLBAR_SIZE : 0);
	int iY = 1 + HEAD_HEIGHT;
	for(int iRow = this->iTop; iRow < this->iRows && iY < this->iHeight - 1; iRow++, iY += Painter::RowHeight())
	{
		if(iY + Painter::RowHeight() <= rClip.iY || iY >= rClip.Bottom())
		{
			continue;
		}
		uint uColor = this->Enabled() ? this->ForeColor() : COLOR_GRAY_TEXT;
		if(this->IsSelected(iRow))
		{
			pPainter->FillRect(1, iY, iRight - 1, Painter::RowHeight(), bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
			uColor = bFocused ? COLOR_SELECT_TEXT : uColor;
		}
		else if(this->bMultiSelect && bFocused && iRow == this->iSelected)
		{
			pPainter->DrawRect(1, iY, iRight - 1, Painter::RowHeight(), COLOR_SELECT); //The current row.
		}
		if(iRow == this->iDropRow && this->DropShown())
		{
			pPainter->FillRect(1, iY, iRight - 1, Painter::RowHeight(), COLOR_DROP);
			uColor = COLOR_TEXT;
		}
		if(this->bCheckBoxes)
		{
			CheckBox::DrawBox(pPainter, 1 + CELL_LEFT, iY + (Painter::RowHeight() - CHECKBOX_SIZE) / 2, this->pRows[iRow].bChecked, this->Enabled());
		}
		int iX = 1;
		for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
		{
			this->PaintCell(pPainter, iX, iY + (Painter::RowHeight() - Painter::LineHeight()) / 2, iColumn, this->Cell(iRow, iColumn), uColor, this->pRows[iRow].uIcon,
				false);
			iX += this->ColumnWidth(iColumn);
		}
	}
	this->PaintHead(pPainter);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int ListView::RowAt(int iY)
{
	const int iRow = this->iTop + (iY - 1 - HEAD_HEIGHT) / Painter::RowHeight();
	return (iY > HEAD_HEIGHT && iRow < this->iRows) ? iRow : -1;
}

int ListView::BorderAt(int iX, int iY)
{
	int iAt = 1;
	for(int iColumn = 0; iColumn < this->iColumns - 1 && iY >= 0 && iY <= HEAD_HEIGHT; iColumn++)
	{
		iAt += this->ColumnWidth(iColumn);
		if(iX >= iAt - BORDER_GRAB && iX <= iAt + BORDER_GRAB)
		{
			return iColumn;
		}
	}
	return -1;
}

void ListView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	const uint uModifiers = pMouse->uModifiers;
	const bool bLeft = (pMouse->uChanged & MOUSEBUTTON_LEFT) != 0;
	this->bOnRow = false;
	this->bClickPending = false;
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	if(pMouse->iY > HEAD_HEIGHT)
	{
		const int iRow = this->RowAt(pMouse->iY);
		this->bOnRow = iRow >= 0;
		if(!this->bMultiSelect)
		{
			this->SetSelectedRow(iRow);
		}
		else if(iRow < 0)
		{
			if(!(uModifiers & (KEYMOD_CTRL | KEYMOD_SHIFT)))
			{
				this->Select(-1, SELECT_ONLY); //A click below the rows.
			}
		}
		else if(bLeft && (uModifiers & KEYMOD_SHIFT))
		{
			this->Select(iRow, (uModifiers & KEYMOD_CTRL) ? SELECT_RANGE_ADD : SELECT_RANGE);
		}
		else if(bLeft && (uModifiers & KEYMOD_CTRL) && !this->pRows[iRow].bSelected)
		{
			this->Select(iRow, SELECT_TOGGLE);
		}
		else if(this->pRows[iRow].bSelected)
		{
			//The selection stays, so that all of it can be dragged. A click selects only this one when it is
			//released, and with Ctrl all but this one.
			this->Select(iRow, SELECT_CURRENT);
			this->iAnchor = iRow;
			this->bClickPending = bLeft;
			this->bClickDeselects = (uModifiers & KEYMOD_CTRL) != 0;
		}
		else{
			this->Select(iRow, SELECT_ONLY);
		}
		this->bItemPressed = this->IsSelected(iRow);
		if(this->bCheckBoxes && this->bOnRow && bLeft && pMouse->iX < 1 + CELL_LEFT + CHECK_WIDTH)
		{
			this->bOnRow = false;	//Two quick clicks change it twice, and do not open the row.
			this->ToggleCheck();
		}
		return;
	}
	this->iSizing = bLeft ? this->BorderAt(pMouse->iX, pMouse->iY) : -1;
	if(this->iSizing >= 0)
	{
		this->iSizingX = pMouse->iX;
		this->iSizingLeft = this->ColumnWidth(this->iSizing);
		this->iSizingRight = this->ColumnWidth(this->iSizing + 1);
		return;
	}
	int iX = 1;
	for(int iColumn = 0; iColumn < this->iColumns && bLeft; iColumn++)
	{
		const int iWidth = this->ColumnWidth(iColumn);
		if(pMouse->iX >= iX && pMouse->iX < iX + iWidth)
		{
			//Again on the same one: the other direction. Numbers start with the largest.
			this->SetSort(iColumn, (iColumn == this->iSort) ? !this->bSortDown : this->Columns[iColumn].bRight);
			this->SortClicked.Raise(this);
			break;
		}
		iX += iWidth;
	}
}

void ListView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->iSizing < 0)
	{
		const int iBorder = pMouse->uButtons ? -1 : this->BorderAt(pMouse->iX, pMouse->iY);
		if(iBorder != this->iHotBorder)
		{
			this->iHotBorder = iBorder;
			this->Invalidate(Rect(0, 0, this->iWidth, HEAD_HEIGHT + 1));
		}
		return;
	}
	//One of the two columns gets what the other one loses, so that the line stays under the mouse. The one that gets the room that the others
	//leave does that by itself.
	const int iMost = this->iSizingRight - MIN_COLUMN;
	int iMove = pMouse->iX - this->iSizingX;
	iMove = (iMove > iMost) ? iMost : iMove;
	iMove = (iMove < MIN_COLUMN - this->iSizingLeft) ? MIN_COLUMN - this->iSizingLeft : iMove;
	COLUMN *pLeft = &this->Columns[this->iSizing];
	pLeft->iWidth = pLeft->iWidth ? this->iSizingLeft + iMove : 0;
	pLeft[1].iWidth = pLeft[1].iWidth ? this->iSizingRight - iMove : 0;
	this->Invalidate();
}

void ListView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	//bItemPressed is cleared when the row is dragged.
	if(this->bClickPending && this->bItemPressed && (pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		this->Select(this->iSelected, this->bClickDeselects ? SELECT_TOGGLE : SELECT_ONLY);
	}
	this->bClickPending = false;
	if(this->iSizing >= 0)
	{
		this->iSizing = -1;
		this->Invalidate();
		this->ColumnResized.Raise(this);
	}
}

void ListView::OnMouseLeave(void)
{
	if(this->iHotBorder >= 0)
	{
		this->iHotBorder = -1;
		this->Invalidate(Rect(0, 0, this->iWidth, HEAD_HEIGHT + 1));
	}
}

void ListView::OnDragOver(int iX, int iY)
{
	//Near the top or the bottom it scrolls, one row for each move.
	if(iY < HEAD_HEIGHT + Painter::RowHeight() / 2 && this->iTop > 0)
	{
		this->EnsureVisible(this->iTop - 1);
	}
	else if(iY >= this->iHeight - Painter::RowHeight() / 2 && this->iTop + this->VisibleRows() < this->iRows)
	{
		this->EnsureVisible(this->iTop + this->VisibleRows());
	}
	this->iDropRow = this->RowAt(iY);
}

void ListView::OnDragLeave(void)
{
	this->iDropRow = -1;
}

void ListView::OnDoubleClick(void)
{
	if(this->bOnRow && this->iSelected >= 0)
	{
		this->RowActivated.Raise(this);
	}
	Control::OnDoubleClick();
}

bool ListView::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->Bar.IsNeeded())
	{
		return false;
	}
	this->Bar.SetValue(this->iTop + pMouse->iWheel * Application::Prefs()->WheelLines());
	this->OnScroll(&this->Bar);
	return true;
}

bool ListView::OnKeyDown(const KEYPRESS *pKey)
{
	if(this->bMultiSelect && (pKey->uModifiers & (KEYMOD_ALT | KEYMOD_CTRL)) == KEYMOD_CTRL)
	{
		if(pKey->uKey == KEY_A)
		{
			this->SelectAll();
			return true;
		}
		if(pKey->uKey == KEY_SPACE && this->iSelected >= 0)
		{
			this->Select(this->iSelected, SELECT_TOGGLE);
			return true;
		}
	}
	if(pKey->uModifiers & (KEYMOD_ALT | KEYMOD_CTRL))
	{
		return false;
	}
	int iNew = this->iSelected;
	switch(pKey->uKey)
	{
		case KEY_ARROWUP: iNew--; break;
		case KEY_ARROWDOWN: iNew++; break;
		case KEY_PAGEUP: iNew -= this->VisibleRows() - 1; break;
		case KEY_PAGEDOWN: iNew += this->VisibleRows() - 1; break;
		case KEY_HOME: iNew = 0; break;
		case KEY_END: iNew = this->iRows - 1; break;
		case KEY_RETURN:
			if(this->iSelected < 0 || this->RowActivated.IsEmpty())
			{
				return false; //For the accept button of the form.
			}
			this->RowActivated.Raise(this);
			return true;
		case KEY_SPACE:
			if(!this->bCheckBoxes || this->iSelected < 0)
			{
				return false;
			}
			this->ToggleCheck();
			return true;
		default:
		{
			//A letter: the next row that starts with it, after the selected one.
			const char cLetter = ToUpper(pKey->cCharacter);
			if(cLetter <= ' ' || !this->iRows)
			{
				return false;
			}
			iNew = -1;
			for(int iStep = 1; iStep <= this->iRows && iNew < 0; iStep++)
			{
				const int iRow = (this->iSelected + iStep + this->iRows) % this->iRows;
				iNew = (ToUpper(this->Cell(iRow, 0)[0]) == cLetter) ? iRow : -1;
			}
			if(iNew >= 0)
			{
				this->Select(iNew, SELECT_ONLY);
			}
			return true;
		}
	}
	if(this->iRows)
	{
		const bool bRange = this->bMultiSelect && (pKey->uModifiers & KEYMOD_SHIFT);
		this->Select((iNew < 0) ? 0 : (iNew >= this->iRows) ? this->iRows - 1 : iNew, bRange ? SELECT_RANGE : SELECT_ONLY);
	}
	return true;
}

void ListView::OnResize(void)
{
	this->Layout();
	Control::OnResize();
}

void ListView::OnFontChanged(void)
{
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		this->Columns[iColumn].iUnitWidth = -1;
	}
	this->Layout();
	Control::OnFontChanged();
}

void ListView::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void ListView::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

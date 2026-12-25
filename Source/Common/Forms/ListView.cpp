////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LISTVIEW_CPP_
#define _FORMS_LISTVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ListView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "ListView.h"
#include "Application.h"
#include "CheckBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CELL_LEFT		6
#define HEAD_HEIGHT		22
#define CHECK_WIDTH		(CHECKBOX_SIZE + 6)		//What a check box takes from the first cell.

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
	free(this->pRows);
}

//Cuts off what does not fit. False if it was the same already.
static bool CopyCell(char *sOut, const char *sText)
{
	int iLength = 0;
	bool bChanged = false;
	while(sText[iLength] && iLength < LISTVIEW_CELL_SIZE - 1)
	{
		bChanged = bChanged || sOut[iLength] != sText[iLength];
		sOut[iLength] = sText[iLength];
		iLength++;
	}
	bChanged = bChanged || sOut[iLength] != '\0';
	sOut[iLength] = '\0';
	return bChanged;
}

int ListView::AddColumn(const char *sText, int iWidth, bool bRight)
{
	if(this->iColumns == LISTVIEW_MAX_COLUMNS)
	{
		return -1;
	}
	COLUMN *pColumn = &this->Columns[this->iColumns];
	pColumn->sText[0] = '\0';
	CopyCell(pColumn->sText, sText);
	pColumn->iWidth = iWidth;
	pColumn->bRight = bRight;
	return this->iColumns++;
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
	this->iRows = iRows;
	this->Layout();
	this->Invalidate();
	if(this->iSelected >= iRows)
	{
		this->SetSelectedRow(-1);
	}
}

void ListView::SetCell(int iRow, int iColumn, const char *sText)
{
	if(iRow >= 0 && iRow < this->iRows && iColumn >= 0 && iColumn < this->iColumns && CopyCell(this->pRows[iRow].sCells[iColumn], sText))
	{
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
	return (iRow >= 0 && iRow < this->iRows && iColumn >= 0 && iColumn < this->iColumns) ? this->pRows[iRow].sCells[iColumn] : "";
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
	iRow = (iRow < 0 || iRow >= this->iRows) ? -1 : iRow;
	if(iRow != this->iSelected)
	{
		this->iSelected = iRow;
		this->Invalidate();
		this->SelectedRowChanged.Raise(this);
	}
	this->EnsureVisible(iRow);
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

void ListView::PaintCell(Painter *pPainter, int iX, int iY, int iColumn, const char *sText, uint uColor)
{
	const int iCheck = (this->bCheckBoxes && iColumn == 0) ? CHECK_WIDTH : 0;
	const int iRoom = this->ColumnWidth(iColumn) - 2 * CELL_LEFT - iCheck;
	const int iText = Painter::TextWidth(sText);
	const int iLeft = (this->Columns[iColumn].bRight && iText < iRoom) ? iRoom - iText : 0;
	pPainter->DrawTextFit(iX + CELL_LEFT + iCheck + iLeft, iY, sText, uColor, iRoom);
}

void ListView::PaintHead(Painter *pPainter)
{
	pPainter->FillRect(1, 1, this->iWidth - 2, HEAD_HEIGHT, COLOR_HEADER);
	int iX = 1;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const int iWidth = this->ColumnWidth(iColumn);
		this->PaintCell(pPainter, iX, 1 + (HEAD_HEIGHT - Painter::LineHeight()) / 2, iColumn, this->Columns[iColumn].sText, COLOR_TEXT);
		if(iColumn == this->iSort)
		{
			//A small arrow at the top, in the middle of the column.
			const int iMiddle = iX + iWidth / 2;
			const int iTip = this->bSortDown ? 5 : 2;
			const int iBase = this->bSortDown ? 2 : 5;
			pPainter->FillTriangle(iMiddle - 4, iBase, iMiddle + 4, iBase, iMiddle, iTip, COLOR_SELECT);
		}
		iX += iWidth;
		pPainter->FillRect(iX - 1, 4, 1, HEAD_HEIGHT - 6, COLOR_BORDER);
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
		if(iRow == this->iSelected)
		{
			pPainter->FillRect(1, iY, iRight - 1, Painter::RowHeight(), bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
			uColor = bFocused ? COLOR_SELECT_TEXT : uColor;
		}
		if(this->bCheckBoxes)
		{
			CheckBox::DrawBox(pPainter, 1 + CELL_LEFT, iY + (Painter::RowHeight() - CHECKBOX_SIZE) / 2, this->pRows[iRow].bChecked, this->Enabled());
		}
		int iX = 1;
		for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
		{
			this->PaintCell(pPainter, iX, iY + (Painter::RowHeight() - Painter::LineHeight()) / 2, iColumn, this->pRows[iRow].sCells[iColumn], uColor);
			iX += this->ColumnWidth(iColumn);
		}
	}
	this->PaintHead(pPainter);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ListView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->bOnRow = false;
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	if(pMouse->iY > HEAD_HEIGHT)
	{
		const int iRow = this->iTop + (pMouse->iY - 1 - HEAD_HEIGHT) / Painter::RowHeight();
		this->bOnRow = iRow < this->iRows;
		this->SetSelectedRow(this->bOnRow ? iRow : -1);
		if(this->bCheckBoxes && this->bOnRow && (pMouse->uChanged & MOUSEBUTTON_LEFT) && pMouse->iX < 1 + CELL_LEFT + CHECK_WIDTH)
		{
			this->bOnRow = false;	//Two quick clicks change it twice, and do not open the row.
			this->ToggleCheck();
		}
		return;
	}
	int iX = 1;
	for(int iColumn = 0; iColumn < this->iColumns && (pMouse->uChanged & MOUSEBUTTON_LEFT); iColumn++)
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
		default: return false;
	}
	if(this->iRows)
	{
		this->SetSelectedRow((iNew < 0) ? 0 : (iNew >= this->iRows) ? this->iRows - 1 : iNew);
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

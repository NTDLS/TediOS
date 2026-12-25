////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_DATAGRID_CPP_
#define _FORMS_DATAGRID_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of DataGrid.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "DataGrid.h"
#include "Application.h"
#include "../Application/API/Clipboard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CELL_LEFT			6
#define HEAD_HEIGHT			22
#define MIN_COLUMN			24
#define MAX_FIRST_COLUMN	320		//A column starts no wider than this.
#define MEASURED_ROWS		1000	//At the start and at the end, that decide how wide the columns are at first.
#define CELL_CHARACTERS		500		//More of a cell is never displayed, no screen is that wide.
#define BORDER_REACH		4		//Pixels at both sides of a line that can be dragged.
#define WHEEL_PIXELS		40		//To the side, for each step of the wheel with Shift.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

DataGrid::DataGrid(void)
	: VBar(true), HBar(false)
{
	this->pSource = NULL;
	this->iRows = 0;
	this->iColumns = 0;
	this->pWidths = NULL;
	this->iNumbers = 0;
	this->iFirst = 1;
	this->iRow = -1;
	this->iColumn = -1;
	this->iTop = 0;
	this->iLeft = 0;
	this->iSort = -1;
	this->bSortDown = false;
	this->bOnCell = false;
	this->iResizing = -1;
	this->iGrab = 0;
	this->iWidth = 320;
	this->iHeight = 200;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
	this->VBar.Scroll.Add(this, &DataGrid::OnScroll);
	this->HBar.Scroll.Add(this, &DataGrid::OnScroll);
	this->HBar.SetSmallChange(WHEEL_PIXELS);
	Control::Add(&this->VBar);
	Control::Add(&this->HBar);
	this->Layout();
}

DataGrid::~DataGrid(void)
{
	free(this->pWidths);
}

//How wide a text is in a cell, which has no more than CELL_CHARACTERS of it.
static int CellWidth(const char *sText)
{
	int iWidth = 2 * CELL_LEFT;
	for(int iChar = 0; sText[iChar] && iChar < CELL_CHARACTERS; iChar++)
	{
		iWidth += Painter::CharWidth(((byte)sText[iChar] < ' ') ? ' ' : sText[iChar]);
	}
	return iWidth;
}

//The room for the largest number in the column at the left.
static int NumbersWidth(int iLargest)
{
	char sText[16];
	snprintf(sText, sizeof(sText), "%d", iLargest);
	return CellWidth(sText);
}

void DataGrid::SetSource(GridSource *pSource)
{
	const int iColumns = pSource ? pSource->ColumnCount() : 0;
	int *pWidths = iColumns ? (int *)malloc(iColumns * sizeof(int)) : NULL;
	free(this->pWidths);
	this->pWidths = pWidths;
	this->iColumns = pWidths ? iColumns : 0;
	this->pSource = pWidths ? pSource : NULL;
	this->iRows = this->pSource ? pSource->RowCount() : 0;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		int iWidth = CellWidth(pSource->ColumnName(iColumn));
		for(int iRow = 0; iRow < this->iRows && iWidth < MAX_FIRST_COLUMN; iRow++)
		{
			if(iRow == MEASURED_ROWS && this->iRows > 2 * MEASURED_ROWS)
			{
				iRow = this->iRows - MEASURED_ROWS; //Numbers are often longer at the end.
			}
			const int iCell = CellWidth(pSource->CellText(iRow, iColumn));
			iWidth = (iCell > iWidth) ? iCell : iWidth;
		}
		pWidths[iColumn] = (iWidth > MAX_FIRST_COLUMN) ? MAX_FIRST_COLUMN : iWidth;
	}
	this->iFirst = 1;
	this->iNumbers = NumbersWidth(this->iRows);
	this->iTop = 0;
	this->iLeft = 0;
	this->iSort = -1;
	this->iResizing = -1;
	this->bOnCell = false;
	this->iRow = this->iRows ? 0 : -1;
	this->iColumn = this->iRows ? 0 : -1;
	this->Layout();
	this->Invalidate();
	this->SelectedCellChanged.Raise(this);
}

void DataGrid::SetFirstNumber(int iNumber)
{
	this->iFirst = iNumber;
	this->iNumbers = NumbersWidth(iNumber + this->iRows);
	this->Layout();
	this->Invalidate();
}

void DataGrid::SetSort(int iColumn, bool bDown)
{
	this->iSort = iColumn;
	this->bSortDown = bDown;
	this->Invalidate(Rect(0, 0, this->iWidth, HEAD_HEIGHT + 1));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where everything is.

int DataGrid::TotalWidth(void)
{
	int iTotal = 0;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		iTotal += this->pWidths[iColumn];
	}
	return iTotal;
}

int DataGrid::VisibleRows(void)
{
	const int iVisible = (this->iHeight - 2 - HEAD_HEIGHT - (this->HBar.Visible() ? SCROLLBAR_SIZE : 0)) / Painter::RowHeight();
	return (iVisible > 0) ? iVisible : 1;
}

int DataGrid::VisibleWidth(void)
{
	const int iVisible = this->iWidth - 2 - this->iNumbers - (this->VBar.Visible() ? SCROLLBAR_SIZE : 0);
	return (iVisible > 0) ? iVisible : 1;
}

int DataGrid::ColumnLeft(int iColumn)
{
	int iX = 1 + this->iNumbers - this->iLeft;
	for(int iBefore = 0; iBefore < iColumn; iBefore++)
	{
		iX += this->pWidths[iBefore];
	}
	return iX;
}

int DataGrid::ColumnAt(int iX)
{
	int iRight = this->ColumnLeft(0);
	if(iX <= this->iNumbers)
	{
		return -1;
	}
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		iRight += this->pWidths[iColumn];
		if(iX < iRight)
		{
			return iColumn;
		}
	}
	return -1;
}

int DataGrid::BorderAt(int iX)
{
	int iRight = this->ColumnLeft(0);
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		iRight += this->pWidths[iColumn];
		if(iRight > this->iNumbers && iX >= iRight - BORDER_REACH && iX < iRight + BORDER_REACH)
		{
			return iColumn;
		}
	}
	return -1;
}

void DataGrid::Layout(void)
{
	//Each bar takes room from the other direction, so one can make the other one necessary.
	const int iTotal = this->TotalWidth();
	this->VBar.SetVisible(false);
	this->HBar.SetVisible(false);
	for(int iPass = 0; iPass < 2; iPass++)
	{
		this->VBar.SetVisible(this->iRows > this->VisibleRows());
		this->HBar.SetVisible(iTotal > this->VisibleWidth());
	}
	const int iBottom = this->HBar.Visible() ? SCROLLBAR_SIZE : 0;
	const int iRight = this->VBar.Visible() ? SCROLLBAR_SIZE : 0;
	this->VBar.SetBounds(this->iWidth - 1 - SCROLLBAR_SIZE, 1 + HEAD_HEIGHT, SCROLLBAR_SIZE, this->iHeight - 2 - HEAD_HEIGHT - iBottom);
	this->HBar.SetBounds(1, this->iHeight - 1 - SCROLLBAR_SIZE, this->iWidth - 2 - iRight, SCROLLBAR_SIZE);
	this->VBar.SetRange(this->iRows, this->VisibleRows());
	this->HBar.SetRange(iTotal, this->VisibleWidth());
	this->VBar.SetValue(this->iTop);
	this->HBar.SetValue(this->iLeft);
	this->iTop = this->VBar.Value();
	this->iLeft = this->HBar.Value();
}

void DataGrid::OnScroll(Component *pSender)
{
	this->iTop = this->VBar.Value();
	this->iLeft = this->HBar.Value();
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The selection.

void DataGrid::SelectCell(int iRow, int iColumn)
{
	const bool bValid = iRow >= 0 && iRow < this->iRows && iColumn >= 0 && iColumn < this->iColumns;
	iRow = bValid ? iRow : -1;
	iColumn = bValid ? iColumn : -1;
	const bool bChanged = iRow != this->iRow || iColumn != this->iColumn;
	this->iRow = iRow;
	this->iColumn = iColumn;
	if(bValid)
	{
		const int iVisible = this->VisibleRows();
		this->VBar.SetValue((iRow < this->iTop) ? iRow : (iRow >= this->iTop + iVisible) ? iRow - iVisible + 1 : this->iTop);

		const int iStart = this->ColumnLeft(iColumn) - 1 - this->iNumbers + this->iLeft;
		const int iEnd = iStart + this->pWidths[iColumn];
		int iLeft = (iEnd > this->iLeft + this->VisibleWidth()) ? iEnd - this->VisibleWidth() : this->iLeft;
		iLeft = (iStart < iLeft) ? iStart : iLeft; //The start of a column that is wider than the grid.
		this->HBar.SetValue(iLeft);
		this->OnScroll(this);
	}
	if(bChanged)
	{
		this->Invalidate();
		this->SelectedCellChanged.Raise(this);
	}
}

void DataGrid::CopyCell(void)
{
	if(this->iRow >= 0)
	{
		const char *sText = this->pSource->CellText(this->iRow, this->iColumn);
		(void)Clipboard::SetText(sText, strlen(sText));
	}
}

void DataGrid::CopyRow(void)
{
	if(this->iRow < 0)
	{
		return;
	}
	int iLength = 0;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		iLength += strlen(this->pSource->CellText(this->iRow, iColumn)) + 1;
	}
	char *sRow = (char *)malloc(iLength);
	if(!sRow)
	{
		return;
	}
	iLength = 0;
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const char *sText = this->pSource->CellText(this->iRow, iColumn);
		const int iCell = strlen(sText);
		memcpy(sRow + iLength, sText, iCell);
		iLength += iCell;
		sRow[iLength++] = '\t';
	}
	(void)Clipboard::SetText(sRow, iLength - 1);
	free(sRow);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing. What is scrolled out at the left is drawn first, and the column with the numbers over it.

void DataGrid::PaintCell(Painter *pPainter, int iX, int iY, int iWidth, const char *sText, uint uColor, bool bRight)
{
	//Line breaks and tabs would end the text or draw something strange.
	char sLine[CELL_CHARACTERS + 1];
	int iLength = 0;
	for(; sText[iLength] && iLength < CELL_CHARACTERS; iLength++)
	{
		sLine[iLength] = ((byte)sText[iLength] < ' ') ? ' ' : sText[iLength];
	}
	sLine[iLength] = '\0';
	const int iRoom = iWidth - 2 * CELL_LEFT;
	const int iText = Painter::TextWidth(sLine);
	if(iText > iRoom && iRoom < Painter::TextWidth("0..."))
	{
		pPainter->DrawText(iX + CELL_LEFT, iY, "...", uColor, (iRoom > 0) ? iRoom / Painter::CharWidth('.') : 0); //No part of the text, that could look like another number.
		return;
	}
	pPainter->DrawTextFit(iX + CELL_LEFT + ((bRight && iText < iRoom) ? iRoom - iText : 0), iY, sLine, uColor, iRoom);
}

void DataGrid::PaintHead(Painter *pPainter, int iRight)
{
	pPainter->FillRect(1, 1, this->iWidth - 2, HEAD_HEIGHT, COLOR_HEADER);
	int iX = this->ColumnLeft(0);
	for(int iColumn = 0; iColumn < this->iColumns && iX < iRight; iX += this->pWidths[iColumn], iColumn++)
	{
		const int iWidth = this->pWidths[iColumn];
		if(iX + iWidth <= this->iNumbers)
		{
			continue;
		}
		this->PaintCell(pPainter, iX, 1 + (HEAD_HEIGHT - Painter::LineHeight()) / 2, iWidth, this->pSource->ColumnName(iColumn), COLOR_TEXT,
			this->pSource->IsRight(iColumn));
		if(iColumn == this->iSort)
		{
			//A small arrow at the top, in the middle of the column.
			const int iMiddle = iX + iWidth / 2;
			const int iTip = this->bSortDown ? 5 : 2;
			const int iBase = this->bSortDown ? 2 : 5;
			pPainter->FillTriangle(iMiddle - 4, iBase, iMiddle + 4, iBase, iMiddle, iTip, COLOR_SELECT);
		}
		pPainter->FillRect(iX + iWidth - 1, 4, 1, HEAD_HEIGHT - 6, COLOR_BORDER);
	}
	pPainter->FillRect(1, 1, this->iNumbers, HEAD_HEIGHT, COLOR_HEADER);
	pPainter->FillRect(1, HEAD_HEIGHT, this->iWidth - 2, 1, COLOR_BORDER);
}

void DataGrid::PaintRow(Painter *pPainter, int iRow, int iY, int iRight)
{
	const bool bFocused = this->ShowsFocus();
	const int iText = iY + (Painter::RowHeight() - Painter::LineHeight()) / 2;
	int iX = this->ColumnLeft(0);
	for(int iColumn = 0; iColumn < this->iColumns && iX < iRight; iX += this->pWidths[iColumn], iColumn++)
	{
		const int iWidth = this->pWidths[iColumn];
		if(iX + iWidth <= this->iNumbers)
		{
			continue;
		}
		uint uColor = (this->pSource->IsGray(iRow, iColumn) || !this->Enabled()) ? COLOR_GRAY_TEXT : this->ForeColor();
		if(iRow == this->iRow)
		{
			const bool bCell = bFocused && iColumn == this->iColumn;
			pPainter->FillRect(iX, iY, iWidth, Painter::RowHeight(), bCell ? COLOR_SELECT : COLOR_SELECT_DIM);
			uColor = bCell ? COLOR_SELECT_TEXT : uColor;
		}
		this->PaintCell(pPainter, iX, iText, iWidth, this->pSource->CellText(iRow, iColumn), uColor, this->pSource->IsRight(iColumn));
		pPainter->FillRect(iX + iWidth - 1, iY, 1, Painter::RowHeight(), COLOR_HEADER);
	}
	pPainter->FillRect(this->iNumbers + 1, iY + Painter::RowHeight() - 1, ((iX < iRight) ? iX : iRight) - this->iNumbers - 1, 1, COLOR_HEADER);

	char sNumber[16];
	snprintf(sNumber, sizeof(sNumber), "%d", this->iFirst + iRow);
	pPainter->FillRect(1, iY, this->iNumbers, Painter::RowHeight(), COLOR_FACE);
	this->PaintCell(pPainter, 1, iText, this->iNumbers, sNumber, COLOR_GRAY_TEXT, true);
}

void DataGrid::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const Rect rClip = pPainter->Clip();
	const int iRight = this->iWidth - 1 - (this->VBar.Visible() ? SCROLLBAR_SIZE : 0);
	if(this->pSource)
	{
		int iY = 1 + HEAD_HEIGHT;
		for(int iRow = this->iTop; iRow < this->iRows && iY < this->iHeight - 1; iRow++, iY += Painter::RowHeight())
		{
			if(iY + Painter::RowHeight() > rClip.iY && iY < rClip.Bottom())
			{
				this->PaintRow(pPainter, iRow, iY, iRight);
			}
		}
		this->PaintHead(pPainter, iRight);
	}
	if(this->VBar.Visible() && this->HBar.Visible())
	{
		pPainter->FillRect(iRight, this->iHeight - 1 - SCROLLBAR_SIZE, SCROLLBAR_SIZE, SCROLLBAR_SIZE, COLOR_FACE); //The corner between them.
	}
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, this->ShowsFocus() ? COLOR_SELECT : COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void DataGrid::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->bOnCell = false;
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)) || !this->pSource)
	{
		return;
	}
	if(pMouse->iY > HEAD_HEIGHT)
	{
		const int iRow = this->iTop + (pMouse->iY - 1 - HEAD_HEIGHT) / Painter::RowHeight();
		const int iColumn = (pMouse->iX <= this->iNumbers) ? this->iColumn : this->ColumnAt(pMouse->iX);
		if(iRow < this->iRows && iColumn >= 0)
		{
			this->bOnCell = true;
			this->SelectCell(iRow, iColumn);
		}
		return;
	}
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	this->iResizing = this->BorderAt(pMouse->iX);
	if(this->iResizing >= 0)
	{
		this->iGrab = this->pWidths[this->iResizing] - pMouse->iX;
		return;
	}
	const int iColumn = this->ColumnAt(pMouse->iX);
	if(iColumn >= 0 && !this->SortClicked.IsEmpty())
	{
		//Again on the same one: the other direction.
		this->SetSort(iColumn, iColumn == this->iSort && !this->bSortDown);
		this->SortClicked.Raise(this);
	}
}

void DataGrid::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->iResizing >= 0 && (pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		const int iNew = this->iGrab + pMouse->iX;
		this->pWidths[this->iResizing] = (iNew < MIN_COLUMN) ? MIN_COLUMN : iNew;
		this->Layout();
		this->Invalidate();
	}
}

void DataGrid::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->iResizing = -1;
	}
}

void DataGrid::OnDoubleClick(void)
{
	if(this->bOnCell && this->iRow >= 0)
	{
		this->CellActivated.Raise(this);
	}
	Control::OnDoubleClick();
}

bool DataGrid::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(pMouse->uModifiers & KEYMOD_SHIFT)
	{
		this->HBar.SetValue(this->iLeft + pMouse->iWheel * WHEEL_PIXELS);
	}
	else{
		this->VBar.SetValue(this->iTop + pMouse->iWheel * Application::Prefs()->WheelLines());
	}
	this->OnScroll(this);
	return true;
}

bool DataGrid::OnKeyDown(const KEYPRESS *pKey)
{
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	if((pKey->uModifiers & KEYMOD_ALT) || this->iRow < 0)
	{
		return false;
	}
	int iRow = this->iRow;
	int iColumn = this->iColumn;
	switch(pKey->uKey)
	{
		case KEY_ARROWUP: iRow = bCtrl ? 0 : iRow - 1; break;
		case KEY_ARROWDOWN: iRow = bCtrl ? this->iRows - 1 : iRow + 1; break;
		case KEY_ARROWLEFT: iColumn = bCtrl ? 0 : iColumn - 1; break;
		case KEY_ARROWRIGHT: iColumn = bCtrl ? this->iColumns - 1 : iColumn + 1; break;
		case KEY_PAGEUP: iRow -= this->VisibleRows() - 1; break;
		case KEY_PAGEDOWN: iRow += this->VisibleRows() - 1; break;
		case KEY_HOME: iColumn = 0; iRow = bCtrl ? 0 : iRow; break;
		case KEY_END: iColumn = this->iColumns - 1; iRow = bCtrl ? this->iRows - 1 : iRow; break;
		case KEY_C:
		case KEY_INSERT:
			if(!bCtrl)
			{
				return false;
			}
			this->CopyCell();
			return true;
		case KEY_RETURN:
			if(bCtrl || this->CellActivated.IsEmpty())
			{
				return false; //For the accept button of the form.
			}
			this->CellActivated.Raise(this);
			return true;
		default: return false;
	}
	iRow = (iRow < 0) ? 0 : (iRow >= this->iRows) ? this->iRows - 1 : iRow;
	iColumn = (iColumn < 0) ? 0 : (iColumn >= this->iColumns) ? this->iColumns - 1 : iColumn;
	this->SelectCell(iRow, iColumn);
	return true;
}

void DataGrid::OnResize(void)
{
	this->Layout();
	Control::OnResize();
}

void DataGrid::OnFontChanged(void)
{
	this->iNumbers = NumbersWidth((this->iFirst > 1) ? this->iFirst + this->iRows : this->iRows);
	this->Layout();
	Control::OnFontChanged();
}

void DataGrid::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void DataGrid::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

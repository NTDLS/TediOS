////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TREELIST_CPP_
#define _FORMS_TREELIST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TreeList, see TreeList.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "TreeList.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CELL_LEFT		4
#define HEAD_HEIGHT		22
#define LEVEL_INDENT	14		//For each level.
#define PLUS_WIDTH		16		//The "+" or "-".
#define MIN_COLUMN		30
#define GRAB_WIDTH		4		//How close to the border of a column it can be dragged.
#define MAX_EDIT		1000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The box.

bool TreeListBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_RETURN || pKey->uKey == KEY_TAB)
	{
		this->Done.Raise(this);
		return true;
	}
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Stopped.Raise(this);
		return true;
	}
	return TextBox::OnKeyDown(pKey);
}

void TreeListBox::OnLostFocus(void)
{
	TextBox::OnLostFocus();
	this->Done.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TreeList::TreeList(void)
{
	this->iColumns = 0;
	this->pRows = NULL;
	this->iRows = 0;
	this->iCapacity = 0;
	this->iSelected = -1;
	this->iTop = 0;
	this->iClickedColumn = -1;
	this->iSizing = -1;
	this->iToggled = -1;
	this->iEditRow = -1;
	this->iEditColumn = 0;
	this->iEditedRow = -1;
	this->iEditedColumn = 0;
	this->iWidth = 320;
	this->iHeight = 160;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
	this->Bar.Scroll.Add(this, &TreeList::OnScroll);
	this->Bar.SetVisible(false);
	Control::Add(&this->Bar);
	this->EditBox.SetMaxLength(MAX_EDIT);
	this->EditBox.SetVisible(false);
	this->EditBox.SetTabStop(true);
	this->EditBox.Done.Add(this, &TreeList::OnEdited);
	this->EditBox.Stopped.Add(this, &TreeList::OnEditStopped);
	Control::Add(&this->EditBox);
	this->Layout();
}

TreeList::~TreeList(void)
{
	this->Clear();
	free(this->pRows);
}

void TreeList::AddColumn(const char *sText, int iWidth)
{
	if(this->iColumns < TREELIST_MAX_COLUMNS)
	{
		COLUMN *pColumn = &this->Columns[this->iColumns++];
		memset(pColumn, 0, sizeof(*pColumn));
		strncpy(pColumn->sText, sText, sizeof(pColumn->sText) - 1);
		pColumn->iWidth = iWidth;
		this->Invalidate();
	}
}

int TreeList::InsertRow(int iBefore, int iLevel, void *pTag)
{
	iBefore = (iBefore < 0) ? 0 : (iBefore > this->iRows) ? this->iRows : iBefore;
	this->EndEdit();
	if(this->iRows == this->iCapacity)
	{
		const int iNew = this->iCapacity ? this->iCapacity * 2 : 32;
		ROW *pNew = (ROW *)realloc(this->pRows, iNew * sizeof(ROW));
		if(!pNew)
		{
			return -1;
		}
		this->pRows = pNew;
		this->iCapacity = iNew;
	}
	memmove(&this->pRows[iBefore + 1], &this->pRows[iBefore], (this->iRows - iBefore) * sizeof(ROW));
	memset(&this->pRows[iBefore], 0, sizeof(ROW));
	this->pRows[iBefore].iLevel = iLevel;
	this->pRows[iBefore].iMarked = -1;
	this->pRows[iBefore].pTag = pTag;
	this->iRows++;
	this->iSelected += (this->iSelected >= iBefore) ? 1 : 0;
	this->Layout();
	this->Invalidate();
	return iBefore;
}

void TreeList::RemoveRows(int iFrom, int iCount)
{
	iFrom = (iFrom < 0) ? 0 : iFrom;
	iCount = (iCount > this->iRows - iFrom) ? this->iRows - iFrom : iCount;
	if(iCount <= 0)
	{
		return;
	}
	this->EndEdit();
	for(int iRow = iFrom; iRow < iFrom + iCount; iRow++)
	{
		for(int iColumn = 0; iColumn < TREELIST_MAX_COLUMNS; iColumn++)
		{
			free(this->pRows[iRow].sCells[iColumn]);
		}
	}
	memmove(&this->pRows[iFrom], &this->pRows[iFrom + iCount], (this->iRows - iFrom - iCount) * sizeof(ROW));
	this->iRows -= iCount;
	if(this->iSelected >= iFrom + iCount)
	{
		this->iSelected -= iCount;
	}
	else if(this->iSelected >= iFrom)
	{
		this->iSelected = iFrom - 1; //The row above them.
	}
	this->Layout();
	this->Invalidate();
}

void TreeList::Clear(void)
{
	this->RemoveRows(0, this->iRows);
	this->iSelected = -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TreeList::SetCell(int iRow, int iColumn, const char *sText)
{
	if(!this->IsRow(iRow) || iColumn < 0 || iColumn >= this->iColumns || strcmp(this->Cell(iRow, iColumn), sText) == 0)
	{
		return;
	}
	char *sNew = (char *)malloc(strlen(sText) + 1);
	if(sNew)
	{
		strcpy(sNew, sText);
		free(this->pRows[iRow].sCells[iColumn]);
		this->pRows[iRow].sCells[iColumn] = sNew;
		this->Invalidate();
	}
}

const char *TreeList::Cell(int iRow, int iColumn)
{
	const char *sText = (this->IsRow(iRow) && iColumn >= 0 && iColumn < this->iColumns) ? this->pRows[iRow].sCells[iColumn] : NULL;
	return sText ? sText : "";
}

void *TreeList::RowTag(int iRow)
{
	return this->IsRow(iRow) ? this->pRows[iRow].pTag : NULL;
}

int TreeList::RowLevel(int iRow)
{
	return this->IsRow(iRow) ? this->pRows[iRow].iLevel : 0;
}

void TreeList::SetExpandable(int iRow, bool bExpandable)
{
	if(this->IsRow(iRow))
	{
		this->pRows[iRow].bExpandable = bExpandable;
		this->Invalidate();
	}
}

bool TreeList::IsExpanded(int iRow)
{
	return this->IsRow(iRow) && this->pRows[iRow].bExpanded;
}

int TreeList::RowsBelow(int iRow)
{
	int iCount = 0;
	while(this->IsRow(iRow) && this->IsRow(iRow + 1 + iCount) && this->pRows[iRow + 1 + iCount].iLevel > this->pRows[iRow].iLevel)
	{
		iCount++;
	}
	return iCount;
}

void TreeList::Expand(int iRow)
{
	if(this->IsRow(iRow) && this->pRows[iRow].bExpandable && !this->pRows[iRow].bExpanded)
	{
		this->Toggle(iRow);
	}
}

void TreeList::Collapse(int iRow)
{
	if(this->IsExpanded(iRow))
	{
		this->Toggle(iRow);
	}
}

void TreeList::Toggle(int iRow)
{
	this->pRows[iRow].bExpanded = !this->pRows[iRow].bExpanded;
	this->iToggled = iRow;
	this->RowToggled.Raise(this);
	if(this->IsRow(iRow) && !this->pRows[iRow].bExpanded)
	{
		this->RemoveRows(iRow + 1, this->RowsBelow(iRow));
	}
	this->Invalidate();
}

void TreeList::SetMarked(int iRow, int iColumn)
{
	if(this->IsRow(iRow) && this->pRows[iRow].iMarked != iColumn)
	{
		this->pRows[iRow].iMarked = iColumn;
		this->Invalidate();
	}
}

void TreeList::SetSelectedRow(int iRow)
{
	iRow = this->IsRow(iRow) ? iRow : -1;
	if(iRow != this->iSelected)
	{
		this->iSelected = iRow;
		this->EnsureVisible(iRow);
		this->Invalidate();
		this->SelectedRowChanged.Raise(this);
	}
}

void TreeList::SetTopRow(int iRow)
{
	this->iTop = iRow;
	this->Layout();
	this->Invalidate();
}

void TreeList::EnsureVisible(int iRow)
{
	if(!this->IsRow(iRow))
	{
		return;
	}
	const int iVisible = this->VisibleRows();
	this->SetTopRow((iRow < this->iTop) ? iRow : (iRow >= this->iTop + iVisible) ? iRow - iVisible + 1 : this->iTop);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where everything is.

int TreeList::VisibleRows(void)
{
	const int iVisible = (this->iHeight - 2 - HEAD_HEIGHT) / Painter::RowHeight();
	return (iVisible > 1) ? iVisible : 1;
}

void TreeList::Layout(void)
{
	const int iVisible = this->VisibleRows();
	this->Bar.SetVisible(this->iRows > iVisible);
	this->Bar.SetBounds(this->iWidth - 1 - SCROLLBAR_SIZE, 1 + HEAD_HEIGHT, SCROLLBAR_SIZE, this->iHeight - 2 - HEAD_HEIGHT);
	this->Bar.SetRange(this->iRows, iVisible);
	this->Bar.SetValue(this->iTop);
	this->iTop = this->Bar.Value();
}

int TreeList::ColumnWidth(int iColumn)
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
	return (iLeft > MIN_COLUMN) ? iLeft : MIN_COLUMN;
}

int TreeList::ColumnLeft(int iColumn)
{
	int iX = 1;
	for(int iOther = 0; iOther < iColumn; iOther++)
	{
		iX += this->ColumnWidth(iOther);
	}
	return iX;
}

int TreeList::ColumnAt(int iX)
{
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const int iLeft = this->ColumnLeft(iColumn);
		if(iX >= iLeft && iX < iLeft + this->ColumnWidth(iColumn))
		{
			return iColumn;
		}
	}
	return -1;
}

int TreeList::TextLeft(int iRow)
{
	return 1 + CELL_LEFT + this->pRows[iRow].iLevel * LEVEL_INDENT + PLUS_WIDTH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

void TreeList::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	int iY = 1 + HEAD_HEIGHT;
	for(int iRow = this->iTop; iRow < this->iRows && iY < this->iHeight - 1; iRow++, iY += Painter::RowHeight())
	{
		this->PaintRow(pPainter, iRow, iY);
	}

	pPainter->FillRect(1, 1, this->iWidth - 2, HEAD_HEIGHT, COLOR_HEADER);
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const int iX = this->ColumnLeft(iColumn);
		const int iWidth = this->ColumnWidth(iColumn);
		pPainter->DrawTextFit(iX + CELL_LEFT, 1 + (HEAD_HEIGHT - Painter::LineHeight()) / 2, this->Columns[iColumn].sText, COLOR_TEXT, iWidth - 2 * CELL_LEFT);
		pPainter->FillRect(iX + iWidth - 1, 4, 1, HEAD_HEIGHT - 6, COLOR_BORDER);
	}
	pPainter->FillRect(1, HEAD_HEIGHT, this->iWidth - 2, 1, COLOR_BORDER);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, this->ShowsFocus() ? COLOR_SELECT : COLOR_BORDER);
}

void TreeList::PaintRow(Painter *pPainter, int iRow, int iY)
{
	const ROW *pRow = &this->pRows[iRow];
	const bool bFocused = this->ShowsFocus();
	const bool bSelected = iRow == this->iSelected;
	const int iTextY = iY + (Painter::RowHeight() - Painter::LineHeight()) / 2;
	if(bSelected)
	{
		pPainter->FillRect(1, iY, this->iWidth - 2, Painter::RowHeight(), bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
	}
	for(int iColumn = 0; iColumn < this->iColumns; iColumn++)
	{
		const int iEnd = this->ColumnLeft(iColumn) + this->ColumnWidth(iColumn);
		const int iX = iColumn ? this->ColumnLeft(iColumn) + CELL_LEFT : this->TextLeft(iRow);
		uint uColor = this->Enabled() ? ((iColumn == pRow->iMarked) ? COLOR_ERROR : this->ForeColor()) : COLOR_GRAY_TEXT;
		uColor = (bSelected && bFocused) ? COLOR_SELECT_TEXT : uColor;
		if(iEnd - CELL_LEFT > iX)
		{
			pPainter->DrawTextFit(iX, iTextY, this->Cell(iRow, iColumn), uColor, iEnd - CELL_LEFT - iX);
		}
		if(!bSelected)
		{
			pPainter->FillRect(iEnd - 1, iY, 1, Painter::RowHeight(), COLOR_HEADER);
		}
	}
	if(!bSelected)
	{
		pPainter->FillRect(1, iY + Painter::RowHeight() - 1, this->iWidth - 2, 1, COLOR_HEADER);
	}
	if(pRow->bExpandable && this->TextLeft(iRow) < this->ColumnWidth(0))
	{
		//A box with "+" or "-".
		const int iX = this->TextLeft(iRow) - PLUS_WIDTH;
		const int iMiddle = iY + Painter::RowHeight() / 2;
		pPainter->FillRect(iX + 1, iMiddle - 4, 9, 9, COLOR_CONTENT);
		pPainter->DrawRect(iX + 1, iMiddle - 4, 9, 9, COLOR_BORDER);
		pPainter->FillRect(iX + 3, iMiddle, 5, 1, COLOR_GLYPH);
		if(!pRow->bExpanded)
		{
			pPainter->FillRect(iX + 5, iMiddle - 2, 1, 5, COLOR_GLYPH);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The mouse and the keys.

void TreeList::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->iClickedColumn = -1;
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	if(pMouse->iY <= HEAD_HEIGHT)
	{
		for(int iColumn = 0; iColumn < this->iColumns && (pMouse->uChanged & MOUSEBUTTON_LEFT); iColumn++)
		{
			const int iFromBorder = pMouse->iX - this->ColumnLeft(iColumn) - this->ColumnWidth(iColumn);
			if(iFromBorder >= -GRAB_WIDTH && iFromBorder <= GRAB_WIDTH)
			{
				this->iSizing = iColumn;
			}
		}
		return;
	}
	const int iRow = this->iTop + (pMouse->iY - 1 - HEAD_HEIGHT) / Painter::RowHeight();
	this->SetSelectedRow(iRow);
	if(!this->IsRow(iRow))
	{
		return;
	}
	const int iPlus = this->TextLeft(iRow) - PLUS_WIDTH;
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && this->pRows[iRow].bExpandable && pMouse->iX >= iPlus && pMouse->iX < iPlus + PLUS_WIDTH
		&& pMouse->iX < this->ColumnWidth(0))
	{
		this->Toggle(iRow);
		return;
	}
	this->iClickedColumn = this->ColumnAt(pMouse->iX);
}

void TreeList::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->iSizing < 0)
	{
		return;
	}
	//When the column is the one that gets what is left, the next one gives it.
	const int iWanted = pMouse->iX - this->ColumnLeft(this->iSizing);
	const int iChange = ((iWanted < MIN_COLUMN) ? MIN_COLUMN : iWanted) - this->ColumnWidth(this->iSizing);
	if(this->Columns[this->iSizing].iWidth)
	{
		const int iNew = this->Columns[this->iSizing].iWidth + iChange;
		this->Columns[this->iSizing].iWidth = (iNew < this->iWidth - MIN_COLUMN) ? iNew : this->Columns[this->iSizing].iWidth;
	}
	else if(this->iSizing + 1 < this->iColumns && this->Columns[this->iSizing + 1].iWidth - iChange >= MIN_COLUMN)
	{
		this->Columns[this->iSizing + 1].iWidth -= iChange;
	}
	this->Invalidate();
}

void TreeList::OnMouseUp(const MOUSEEVENT *pMouse)
{
	this->iSizing = -1;
	Control::OnMouseUp(pMouse);
}

bool TreeList::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->Bar.IsNeeded())
	{
		return false;
	}
	this->Bar.SetValue(this->iTop + pMouse->iWheel * Application::Prefs()->WheelLines());
	this->OnScroll(&this->Bar);
	return true;
}

void TreeList::OnDoubleClick(void)
{
	Control::OnDoubleClick();
	if(this->iSelected < 0 || this->iClickedColumn < 0)
	{
		return;
	}
	if(this->Columns[this->iClickedColumn].bEditable)
	{
		this->Edit(this->iSelected, this->iClickedColumn);
	}
	else{
		this->RowActivated.Raise(this);
	}
}

bool TreeList::OnKeyDown(const KEYPRESS *pKey)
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
		case KEY_ARROWRIGHT:
			if(this->IsExpanded(this->iSelected))
			{
				iNew += this->RowsBelow(this->iSelected) ? 1 : 0;
				break;
			}
			this->Expand(this->iSelected);
			return true;
		case KEY_ARROWLEFT:
			if(this->IsExpanded(this->iSelected))
			{
				this->Collapse(this->iSelected);
				return true;
			}
			while(iNew > 0 && this->pRows[iNew].iLevel >= this->pRows[this->iSelected].iLevel && this->pRows[this->iSelected].iLevel)
			{
				iNew--; //To the row that it is below.
			}
			break;
		case KEY_F2:
			return this->EditRow(this->iSelected);
		case KEY_RETURN:
			if(this->iSelected < 0 || (this->RowActivated.IsEmpty() && !this->EditRow(this->iSelected)))
			{
				return false; //For the accept button of the form.
			}
			this->RowActivated.Raise(this);
			return true;
		default:
			if(pKey->cCharacter > ' ' && this->EditRow(this->iSelected))
			{
				const char sText[2] = { (char)pKey->cCharacter, '\0' };
				this->EditBox.SetText(sText);
				this->EditBox.Select(1, 0);
				return true;
			}
			return false;
	}
	if(this->iRows)
	{
		this->SetSelectedRow((iNew < 0) ? 0 : (iNew >= this->iRows) ? this->iRows - 1 : iNew);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Changing a cell.

void TreeList::SetEditable(int iColumn, bool bEditable)
{
	if(iColumn >= 0 && iColumn < this->iColumns)
	{
		this->Columns[iColumn].bEditable = bEditable;
	}
}

bool TreeList::EditRow(int iRow)
{
	for(int iColumn = 0; this->IsRow(iRow) && iColumn < this->iColumns; iColumn++)
	{
		if(this->Columns[iColumn].bEditable)
		{
			this->Edit(iRow, iColumn);
			return true;
		}
	}
	return false;
}

void TreeList::Edit(int iRow, int iColumn)
{
	this->EndEdit();
	if(!this->IsRow(iRow) || iColumn < 0 || iColumn >= this->iColumns)
	{
		return;
	}
	this->EnsureVisible(iRow);
	const int iLeft = iColumn ? this->ColumnLeft(iColumn) : this->TextLeft(iRow) - CELL_LEFT;
	const int iRight = this->ColumnLeft(iColumn) + this->ColumnWidth(iColumn);
	const int iBoxWidth = (iRight - iLeft > MIN_COLUMN) ? iRight - iLeft : MIN_COLUMN;
	const int iBoxHeight = Painter::LineHeight() + 6;
	this->EditBox.SetBounds(iLeft, 1 + HEAD_HEIGHT + (iRow - this->iTop) * Painter::RowHeight() + (Painter::RowHeight() - iBoxHeight) / 2, iBoxWidth, iBoxHeight);
	this->EditBox.SetText(this->Cell(iRow, iColumn));
	this->EditBox.SetVisible(true);
	this->iEditRow = iRow;
	this->iEditColumn = iColumn;
	(void)this->EditBox.Focus();
	this->EditBox.SelectAll();
}

void TreeList::EndEdit(void)
{
	if(this->iEditRow >= 0)
	{
		const bool bFocused = this->EditBox.Focused();
		this->iEditRow = -1; //First: hiding the box takes the focus away from it.
		this->EditBox.SetVisible(false);
		if(bFocused)
		{
			(void)this->Focus();
		}
	}
}

void TreeList::OnEdited(Component *pSender)
{
	if(this->iEditRow >= 0)
	{
		this->iEditedRow = this->iEditRow;
		this->iEditedColumn = this->iEditColumn;
		this->EndEdit();
		if(strcmp(this->EditBox.Text(), this->Cell(this->iEditedRow, this->iEditedColumn)) != 0)
		{
			this->CellEdited.Raise(this);
		}
	}
}

void TreeList::OnEditStopped(Component *pSender)
{
	this->EndEdit();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TreeList::OnScroll(Component *pSender)
{
	this->EndEdit();
	this->iTop = this->Bar.Value();
	this->Invalidate();
}

void TreeList::OnResize(void)
{
	Control::OnResize();
	this->EndEdit();
	this->Layout();
}

void TreeList::OnFontChanged(void)
{
	Control::OnFontChanged();
	this->EndEdit();
	this->Layout();
}

void TreeList::OnGotFocus(void)
{
	if(this->iSelected < 0 && this->iRows)
	{
		this->SetSelectedRow(0);
	}
	this->Invalidate();
	Control::OnGotFocus();
}

void TreeList::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_DATAGRID_H_
#define _FORMS_DATAGRID_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    DataGrid: rows and columns of data, like what a query of a database gives. It scrolls in both directions, has no limit on columns, and
        the user can change their width by dragging the lines in the head. One cell is selected.

    The grid has no data of its own. It asks a GridSource for the cells that it displays:

            class Squares : public GridSource {
            public:
                virtual int RowCount(void) { return 100000; }
                virtual int ColumnCount(void) { return 2; }
                virtual const char *ColumnName(int iColumn) { return iColumn ? "Square" : "Number"; }
                virtual const char *CellText(int iRow, int iColumn)
                {
                    snprintf(this->sText, sizeof(this->sText), "%d", iColumn ? iRow * iRow : iRow);
                    return this->sText;
                }
            private:
                char sText[16];
            };

            this->Grid.SetSource(&this->Numbers);	//Again when the data has changed.

    A cell is one line, cut off with "..." when the column is too narrow. For a ListView, the application sets each cell.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class GridSource {
public:
	virtual ~GridSource(void) { }
	virtual int RowCount(void) = 0;
	virtual int ColumnCount(void) = 0;
	virtual const char *ColumnName(int iColumn) = 0;
	virtual const char *CellText(int iRow, int iColumn) = 0;	//Only has to stay until the next call.
	virtual bool IsRight(int iColumn) { return false; }			//Numbers are at the right.
	virtual bool IsGray(int iRow, int iColumn) { return false; }	//For something that is not a value, like NULL.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class DataGrid : public Control {
public:
	DataGrid(void);
	virtual ~DataGrid(void);

	//Starts at the top again, with columns as wide as their first rows need. The grid does not own the source. NULL for none.
	void SetSource(GridSource *pSource);
	GridSource *Source(void) { return this->pSource; }
	void SetFirstNumber(int iNumber);		//Of the first row, in the gray column at the left. 1 by default.

	void SelectCell(int iRow, int iColumn);	//And scrolls to it. -1 for none.
	int SelectedRow(void) { return this->iRow; }
	int SelectedColumn(void) { return this->iColumn; }
	void CopyCell(void);					//To the clipboard of TextEditor. Ctrl+C does it too.
	void CopyRow(void);						//With tabs between the cells.

	void SetSort(int iColumn, bool bDown);	//Only the arrow. -1 for none.
	int SortColumn(void) { return this->iSort; }
	bool SortDown(void) { return this->bSortDown; }

	EventHandler SelectedCellChanged;
	EventHandler CellActivated;				//A double click on a cell, or Enter.
	EventHandler SortClicked;				//A click on the head: SortColumn() and SortDown() are the new ones. Without a handler, nothing changes.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnDoubleClick(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	DataGrid(const DataGrid &);
	DataGrid &operator=(const DataGrid &);

	void Layout(void);						//The scroll bars.
	int TotalWidth(void);					//Of all columns.
	int VisibleRows(void);
	int VisibleWidth(void);					//The room for the columns.
	int ColumnLeft(int iColumn);			//In the control, can be negative.
	int ColumnAt(int iX);					//-1 if there is none.
	int BorderAt(int iX);					//The column whose right line is there, -1 for none.
	void PaintCell(Painter *pPainter, int iX, int iY, int iWidth, const char *sText, uint uColor, bool bRight);
	void PaintHead(Painter *pPainter, int iRight);
	void PaintRow(Painter *pPainter, int iRow, int iY, int iRight);
	void OnScroll(Component *pSender);

	GridSource *pSource;
	int iRows;
	int iColumns;
	int *pWidths;
	int iNumbers;							//The width of the column with the numbers.
	int iFirst;								//The number of the first row.
	int iRow;								//Selected.
	int iColumn;
	int iTop;								//The first row that is displayed.
	int iLeft;								//How far it is scrolled to the right, in pixels.
	int iSort;
	bool bSortDown;
	bool bOnCell;							//The last click was on a cell.
	int iResizing;							//The column whose line is dragged, -1 for none.
	int iGrab;								//Its width minus the place of the mouse.
	ScrollBar VBar;
	ScrollBar HBar;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

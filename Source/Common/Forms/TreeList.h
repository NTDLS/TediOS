////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TREELIST_H_
#define _FORMS_TREELIST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TreeList: rows with columns, like in ListView, where a row can open to the rows below it, like in TreeView. The values in a debugger are one:
        what is in an object is only read when the user opens it.

            this->Values.AddColumn("Name", 160);
            this->Values.AddColumn("Value", 0);				//What is left.
            const int iRow = this->Values.InsertRow(this->Values.RowCount(), 0, NULL);
            this->Values.SetCell(iRow, 0, "Position");
            this->Values.SetExpandable(iRow, true);
            this->Values.RowToggled.Add(this, &MainForm::OnToggled);

        void MainForm::OnToggled(Component *pSender)
        {
            const int iRow = this->Values.ToggledRow();
            if(this->Values.IsExpanded(iRow))
            {
                const int iChild = this->Values.InsertRow(iRow + 1, 1, NULL);	//One level more than its parent.
                ...
            }
        }

    The rows are in the order in which they are displayed. When the user closes a row, those below it are removed after RowToggled.

    SetEditable() is for cells that the user can type in, after F2, a double click or a letter. CellEdited gets the text, and decides what becomes of it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"
#include "TextBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TREELIST_MAX_COLUMNS	6

//The box for a cell that is being changed.
class TreeListBox : public TextBox {
public:
	EventHandler Done;					//Enter, or it has lost the focus.
	EventHandler Stopped;				//Escape.

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnLostFocus(void);
};

class TreeList : public Control {
public:
	TreeList(void);
	virtual ~TreeList(void);

	void AddColumn(const char *sText, int iWidth);	//0 for the one that gets what is left. The user can drag their borders.
	int InsertRow(int iBefore, int iLevel, void *pTag);	//Returns its index. RowCount() for the end, level 0 for the outermost.
	void RemoveRows(int iFrom, int iCount);
	void Clear(void);
	int RowCount(void) { return this->iRows; }

	void SetCell(int iRow, int iColumn, const char *sText);	//Of any length.
	const char *Cell(int iRow, int iColumn);				//"" if there is none.
	void *RowTag(int iRow);
	int RowLevel(int iRow);
	void SetExpandable(int iRow, bool bExpandable);			//It has a "+".
	bool IsExpanded(int iRow);
	void Expand(int iRow);				//Raises RowToggled, if it is not open.
	void Collapse(int iRow);
	void SetMarked(int iRow, int iColumn);	//The text of this column is in the color of errors, for something that has changed. -1 for none.
	int RowsBelow(int iRow);			//How many are displayed below it, because it is open.

	void SetSelectedRow(int iRow);		//-1 for none.
	int SelectedRow(void) { return this->iSelected; }
	int TopRow(void) { return this->iTop; }
	void SetTopRow(int iRow);
	void EnsureVisible(int iRow);

	void SetEditable(int iColumn, bool bEditable);
	void Edit(int iRow, int iColumn);	//Shows the box.
	EditTarget *Editor(void) { return (this->iEditRow >= 0) ? &this->EditBox : NULL; }	//The box while something is edited, for the items of a menu.
	int EditedRow(void) { return this->iEditedRow; }			//During CellEdited.
	int EditedColumn(void) { return this->iEditedColumn; }
	const char *EditedText(void) { return this->EditBox.Text(); }
	int ToggledRow(void) { return this->iToggled; }				//During RowToggled.

	EventHandler SelectedRowChanged;
	EventHandler RowActivated;			//A double click on a row, or Enter, where nothing can be edited.
	EventHandler RowToggled;			//See IsExpanded().
	EventHandler CellEdited;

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
	typedef struct _tag_Tree_List_Column {
		char sText[32];
		int iWidth;
		bool bEditable;
	} COLUMN;

	typedef struct _tag_Tree_List_Row {
		int iLevel;
		bool bExpandable;
		bool bExpanded;
		int iMarked;
		void *pTag;
		char *sCells[TREELIST_MAX_COLUMNS];
	} ROW;

	TreeList(const TreeList &);
	TreeList &operator=(const TreeList &);

	bool IsRow(int iRow) { return iRow >= 0 && iRow < this->iRows; }
	void Layout(void);					//The scroll bar.
	int VisibleRows(void);
	int ColumnWidth(int iColumn);
	int ColumnLeft(int iColumn);
	int ColumnAt(int iX);				//-1 if there is none.
	int TextLeft(int iRow);				//Of the first column, behind the "+".
	void PaintRow(Painter *pPainter, int iRow, int iY);
	void Toggle(int iRow);
	bool EditRow(int iRow);				//The first column that can be edited. False if there is none.
	void EndEdit(void);
	void OnScroll(Component *pSender);
	void OnEdited(Component *pSender);
	void OnEditStopped(Component *pSender);

	COLUMN Columns[TREELIST_MAX_COLUMNS];
	int iColumns;
	ROW *pRows;
	int iRows;
	int iCapacity;
	int iSelected;
	int iTop;							//The first row that is displayed.
	int iClickedColumn;					//-1 when the last click was on no row, or on a "+".
	int iSizing;						//The column whose border is dragged, -1 for none.
	int iToggled;
	int iEditRow;						//-1 when nothing is edited.
	int iEditColumn;
	int iEditedRow;
	int iEditedColumn;
	ScrollBar Bar;
	TreeListBox EditBox;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

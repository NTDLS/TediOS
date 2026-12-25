////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LISTBOX_H_
#define _FORMS_LISTBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ListBox: a list of lines to choose one from. Each item has a text, and can have an icon (ICON_*, see Painter.h), a
        detail that is displayed at the right, like the size of a file, and a tag for the application.

            int iItem = this->List.Add("Readme.txt");
            this->List.SetItemDetail(iItem, "12 KB");
            this->List.SelectedIndexChanged.Add(this, &MainForm::OnSelected);
            this->List.ItemActivated.Add(this, &MainForm::OnOpen);	//A double click, or Enter.

    The arrow keys, Page Up, Page Down, Home and End move the selection, and so does a letter: to the next item that
        starts with it. A scroll bar is displayed when not all items fit.

    With SetMultiSelect(true) more than one item can be selected, like in Explorer: Ctrl+click adds or removes an
        item, Shift+click selects from the item clicked before, and so do Shift and the arrow keys. Ctrl+A selects all,
        Ctrl+Space adds or removes the current item. SelectedIndex() is then the current item, the one with the focus,
        and IsSelected() tells which are selected.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_List_Item {
	char *sText;
	char *sDetail;		//NULL if it has none.
	void *pTag;
	uint uIcon;			//ICON_*
	bool bSelected;		//With MultiSelect().
} LISTITEM;

class ListBox : public Control {
public:
	ListBox(void);
	virtual ~ListBox(void);

	int Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);	//Returns its index.
	int Insert(int iIndex, const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);
	void Remove(int iIndex);
	void Clear(void);
	int Count(void) { return this->iCount; }

	const char *ItemText(int iIndex);		//"" if there is no such item.
	void SetItemText(int iIndex, const char *sText);
	void SetItemDetail(int iIndex, const char *sDetail);
	void SetAlignUnits(bool bAlign);		//The details are numbers with a unit, like "12 KB": the units get a column of their own.
	void *ItemTag(int iIndex);
	void SetItemTag(int iIndex, void *pTag);
	void SetItemIcon(int iIndex, uint uIcon);
	int IndexOf(const char *sText);			//-1 if it is not there. Upper and lower case are the same.

	void SetSelectedIndex(int iIndex);		//-1 for none. Selects only that one.
	int SelectedIndex(void) { return this->iSelected; }	//With MultiSelect(): the current item.
	const char *SelectedText(void) { return this->ItemText(this->iSelected); }
	void EnsureVisible(int iIndex);
	void SetBorder(bool bBorder) { this->bBorder = bBorder; this->Layout(); }
	int RowHeight(void) { return Painter::RowHeight(); }
	int DropIndex(void) { return this->iDropIndex; }	//During DragOver and DragDrop: the item under the mouse, or -1.

	void SetMultiSelect(bool bMulti);
	bool MultiSelect(void) { return this->bMultiSelect; }
	bool IsSelected(int iIndex);
	void SetItemSelected(int iIndex, bool bSelected);
	int SelectedCount(void);
	void SelectAll(void);
	void ClearSelection(void);

	EventHandler SelectedIndexChanged;	//The selection or the current item changed, also by the application.
	EventHandler ItemActivated;			//A double click on an item, or Enter: the SelectedIndex().

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnDoubleClick(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);
	virtual void OnDragOver(int iX, int iY);
	virtual void OnDragLeave(void);

private:
	void Layout(void);					//The scroll bar.
	Rect Inside(void);					//Without the border and the scroll bar.
	int VisibleRows(void);
	int ItemAt(int iY);					//-1 if there is none.
	void OnScroll(Component *pSender);
	void Select(int iIndex, int iHow);	//SELECT_*: makes it the current item.
	void FollowMouse(int iIndex);		//The left button is down and the mouse is over it.
	bool Grow(void);
	static char *Copy(const char *sText);
	int UnitWidth(void);

	LISTITEM *pItems;
	int iCount;
	int iCapacity;
	int iSelected;
	int iTop;							//The first item that is displayed.
	bool bBorder;
	bool bAlignUnits;
	int iUnitWidth;						//Of the widest unit, -1 when it has to be measured again.
	bool bDragging;						//The left button is down: the selection follows the mouse.
	int iDropIndex;
	bool bMultiSelect;
	int iAnchor;						//Where Shift selects from: the item clicked before.
	bool bClickPending;					//A selected item was pressed: on release only it is selected, if not dragged.
	bool bClickDeselects;				//When Ctrl was down with it.
	ScrollBar Bar;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

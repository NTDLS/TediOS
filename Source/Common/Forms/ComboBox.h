////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COMBOBOX_H_
#define _FORMS_COMBOBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ComboBox: displays the item that is chosen, and opens a list of them all to choose another. The items work like those
        of a ListBox.

            this->Color.Add("Red");
            this->Color.Add("Blue");
            this->Color.SetSelectedIndex(0);
            this->Color.SelectedIndexChanged.Add(this, &MainForm::OnColor);

    A click, Alt+Down or F4 opens the list. The arrow keys choose without opening it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ComboPopup;
class ListBox;

#define COMBOBOX_MAX_ROWS	8		//That the open list displays at once.

class ComboBox : public Control {
public:
	ComboBox(void);
	virtual ~ComboBox(void);

	int Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);
	void Remove(int iIndex);
	void Clear(void);
	int Count(void);
	const char *ItemText(int iIndex);
	void *ItemTag(int iIndex);
	int IndexOf(const char *sText);

	void SetSelectedIndex(int iIndex);		//-1 for none.
	int SelectedIndex(void) { return this->iSelected; }
	const char *SelectedText(void) { return this->ItemText(this->iSelected); }

	void Open(void);
	void CloseList(void);
	bool IsOpen(void);

	EventHandler SelectedIndexChanged;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);

private:
	friend class ComboPopup;

	ListBox *Items(void);
	void Chosen(int iIndex);			//From the open list.

	ComboPopup *pPopup;					//Holds the items, also while it is closed.
	int iSelected;
	uint uClosedAt;						//A click that closed the list does not open it again.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

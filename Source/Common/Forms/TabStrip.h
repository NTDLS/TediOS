////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TABSTRIP_H_
#define _FORMS_TABSTRIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TabStrip: a row of tabs, one of them selected. It has only the tabs: the form displays what belongs to the selected one:

            this->Tabs.Add("Results");
            this->Tabs.Add("Messages");
            this->Tabs.SelectedIndexChanged.Add(this, &MainForm::OnTab);	//this->Grid.SetVisible(this->Tabs.SelectedIndex() == 0); ...

    The left and right arrow keys select another tab while it has the focus.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TABSTRIP_MAX_TABS	12
#define TABSTRIP_TEXT_SIZE	32		//Characters, with the zero at the end.
#define TABSTRIP_HEIGHT		24

class TabStrip : public Control {
public:
	TabStrip(void);

	int Add(const char *sText);			//Returns its index, -1 if there are too many.
	void Clear(void);					//Without tabs, the first one that is added is selected.
	int Count(void) { return this->iCount; }
	int TabsWidth(void);				//Of all tabs together.
	void SetSelectedIndex(int iIndex);
	int SelectedIndex(void) { return this->iSelected; }

	EventHandler SelectedIndexChanged;	//Also by the application.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	int TabWidth(int iIndex);

	char sTexts[TABSTRIP_MAX_TABS][TABSTRIP_TEXT_SIZE];
	int iCount;
	int iSelected;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

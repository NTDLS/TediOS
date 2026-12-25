////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLBAR_H_
#define _FORMS_TOOLBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ToolBar: a row of buttons with small pictures. The form gives it its place, usually at the top of ContentRect():

            this->pSaveButton = this->Tools.Add("Save", "Save", this, &MainForm::OnSave);	//A picture of System\Icons, and what it does.
            this->Tools.AddSeparator();
            this->pSaveButton->SetEnabled(false);

    What a button does is displayed by the form, for example in its status bar: HintChanged is raised when the mouse goes to another one, and
        Hint() is the text, or "". The bar never gets the focus, so the control that has it keeps it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Image;
class ToolBar;

#define TOOLBAR_DEFAULT_HEIGHT		28

class ToolBarButton : public Component {
public:
	void SetEnabled(bool bEnabled);
	bool Enabled(void) { return this->bEnabled; }

	EventHandler Click;

private:
	friend class ToolBar;

	ToolBarButton(ToolBar *pBar, const char *sIcon, const char *sHint);
	virtual ~ToolBarButton(void);
	int Width(void);

	ToolBar *pBar;
	const Image *pImage;	//NULL: a separator, or the picture is not there.
	char *sHint;			//NULL for a separator.
	bool bEnabled;
	ToolBarButton *pNext;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ToolBar : public Control {
public:
	ToolBar(void);
	virtual ~ToolBar(void);

	ToolBarButton *Add(const char *sIcon, const char *sHint);
	template <class TObject> ToolBarButton *Add(const char *sIcon, const char *sHint, TObject *pObject, void (TObject::*pMethod)(Component *))
	{
		ToolBarButton *pButton = this->Add(sIcon, sHint);
		pButton->Click.Add(pObject, pMethod);
		return pButton;
	}
	void AddSeparator(void);
	const char *Hint(void);

	EventHandler HintChanged;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);

private:
	friend class ToolBarButton;

	ToolBar(const ToolBar &);
	ToolBar &operator=(const ToolBar &);

	ToolBarButton *ButtonAt(int iX, int iY);	//NULL if there is none, or a separator.
	void SetHot(ToolBarButton *pButton);
	ToolBarButton *Append(ToolBarButton *pButton);

	ToolBarButton *pFirst;
	ToolBarButton *pHot;		//Under the mouse.
	ToolBarButton *pPressed;	//The left button was pressed on it and is still down.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

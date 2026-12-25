////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CONTROL_H_
#define _FORMS_CONTROL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Control: the base of everything on a form, and of Form itself.

    The controls of a form are usually members of it, added in its constructor:

        MainForm::MainForm(void)
        {
            this->SetText("Hello");
            this->OkButton.SetText("OK");
            this->OkButton.SetBounds(10, 10, 80, 26);
            this->OkButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
            this->OkButton.Click.Add(this, &MainForm::OnOk);
            this->Add(&this->OkButton);
        }

    A parent does not own its children, and a control leaves its parent when it is destroyed. A control of your own
        overrides OnPaint() and the On...() functions of the mouse and the keys.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Component.h"
#include "Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Form;
class ContextMenu;
class ApplicationLoop;

//The sides of the parent that a control keeps its distance to when the parent changes size. Both left and right:
//it gets wider with the parent.
#define ANCHOR_LEFT		0x0001
#define ANCHOR_TOP		0x0002
#define ANCHOR_RIGHT	0x0004
#define ANCHOR_BOTTOM	0x0008

//What a drop would do, see Form::DoDragDrop().
#define DRAG_NONE		0
#define DRAG_COPY		1
#define DRAG_MOVE		2

#define COLOR_PARENT	0xFF000000u	//The color of the parent: the default BackColor.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Control : public Component {
public:
	Control(void);
	virtual ~Control(void);

	//Children, drawn in the order they were added: the last one is on top.
	void Add(Control *pChild);
	void Remove(Control *pChild);
	Control *Parent(void) { return this->pParent; }
	Form *FindForm(void);		//The form it is on, NULL if it is on none.

	//Position and size in pixels, in the client area of the parent. For a form: on the desktop.
	virtual void SetBounds(int iX, int iY, int iWidth, int iHeight);
	void SetLocation(int iX, int iY) { this->SetBounds(iX, iY, this->iWidth, this->iHeight); }
	void SetSize(int iWidth, int iHeight) { this->SetBounds(this->iX, this->iY, iWidth, iHeight); }
	Rect Bounds(void) { return Rect(this->iX, this->iY, this->iWidth, this->iHeight); }
	int Left(void) { return this->iX; }
	int Top(void) { return this->iY; }
	int Width(void) { return this->iWidth; }
	int Height(void) { return this->iHeight; }
	void SetAnchor(uint uAnchor) { this->uAnchor = uAnchor; }	//ANCHOR_*, ANCHOR_LEFT | ANCHOR_TOP by default.
	uint Anchor(void) { return this->uAnchor; }

	//Where the children are: all of the control, but the inside of the frame for a form.
	virtual Rect ClientRect(void);
	int ClientWidth(void) { return this->ClientRect().iWidth; }
	int ClientHeight(void) { return this->ClientRect().iHeight; }

	void SetText(const char *sText);
	const char *Text(void);		//Never NULL.

	void SetVisible(bool bVisible);
	bool Visible(void) { return this->bVisible; }
	bool IsShown(void);			//It and all of its parents are visible.
	void SetEnabled(bool bEnabled);
	bool Enabled(void);			//It and all of its parents are enabled.

	void SetBackColor(uint uColor);
	uint BackColor(void);		//COLOR_PARENT is the color of the parent.
	void SetForeColor(uint uColor);
	uint ForeColor(void);

	void SetTabStop(bool bTabStop) { this->bTabStop = bTabStop; }
	bool TabStop(void) { return this->bTabStop; }
	bool CanFocus(void);		//A tab stop that is displayed and enabled.
	bool Focus(void);			//It gets the keys. False if it can not.
	bool Focused(void);

	void SetContextMenu(ContextMenu *pMenu) { this->pContextMenu = pMenu; }	//Displayed on a right click.
	ContextMenu *GetContextMenu(void) { return this->pContextMenu; }
	void SetAllowDrop(bool bAllow) { this->bAllowDrop = bAllow; }	//It gets DragOver and DragDrop, for Form::DoDragDrop().
	bool AllowDrop(void) { return this->bAllowDrop; }
	void SetAllowDropFiles(bool bAllow) { this->bAllowDropFiles = bAllow; }	//The same for Form::DoDragFiles(), from any form.
	bool AllowDropFiles(void) { return this->bAllowDropFiles; }
	void SetTag(void *pTag) { this->pTag = pTag; }	//Anything, for the application.
	void *Tag(void) { return this->pTag; }

	void Invalidate(void);					//It is drawn again before the next event.
	void Invalidate(const Rect &rArea);		//A part of it.
	void PerformClick(void);				//As if it was clicked.

	//Where it is in its form.
	int FormX(void);
	int FormY(void);

	EventHandler Click;
	EventHandler DoubleClick;		//After the Click of the second click.
	EventHandler TextChanged;
	EventHandler Resize;
	EventHandler GotFocus;
	EventHandler LostFocus;

	//Drag and drop, see Form::DoDragDrop().
	EventHandler ItemDrag;			//An item was pressed and moved: the time for DoDragDrop(). See Form::DragButton().
	EventHandler DragOver;			//Something is dragged over it: Form::SetDragEffect() says what a drop does.
	EventHandler DragLeave;			//It is not over it any more, or it was dropped.
	EventHandler DragDrop;			//It was dropped on it, Form::DragEffect() says what to do.

protected:
	//The menu for a right click. A control can have one of its own for when SetContextMenu() was not called.
	virtual ContextMenu *ClickMenu(void) { return this->pContextMenu; }

	//Mouse positions are relative to the control. The control that a button was pressed on gets everything until all
	//buttons are released.
	virtual void OnPaint(Painter *pPainter);			//Fills it with BackColor.
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);	//False: the parent gets it.
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);			//False: the form gets it.
	virtual bool TakesKey(const KEYPRESS *) { return false; }	//Its own, also when it is the shortcut of a menu item: Ctrl+C in a text box.
	virtual void OnClick(void);								//These raise the events.
	virtual void OnDoubleClick(void);
	virtual bool OnMnemonic(char cLetter);					//Alt with a letter: true if it was for this one.
	virtual void OnTextChanged(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);						//The user chose another font: measure the text again.
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);
	virtual void OnDragOver(int iX, int iY);				//Before DragOver: display where a drop would go.
	virtual void OnDragLeave(void);							//Before DragLeave: stop displaying it.
	bool DropShown(void);			//Something is dragged over it, and a drop would do something.

	bool IsMouseOver(void);			//The mouse is over it.
	bool IsPressed(void);			//The left button was pressed on it and is still down, over it.
	bool bItemPressed;				//Set by OnMouseDown(): on an item, that ItemDrag can drag.
	bool ShowsFocus(void);			//It has the focus, on the active form: draw the caret or the focus border.

	//Without drawing or the events: for a form, which does that itself.
	void MoveTo(int iX, int iY, int iWidth, int iHeight);

	int iX;
	int iY;
	int iWidth;
	int iHeight;

private:
	friend class Form;
	friend class ApplicationLoop;

	Control *ChildAt(int iFormX, int iFormY);		//The deepest visible control there, this one if no child.
	void Paint(Painter *pPainter, const Rect &rClip);	//It and its children, rClip is in the form.
	void FontChanged(void);							//Tells it and its children.
	bool Contains(Control *pControl);				//It is this one or below it.

	Control *pParent;
	Control *pFirstChild;
	Control *pLastChild;
	Control *pNext;
	Control *pPrevious;

	char *sText;
	bool bVisible;
	bool bEnabled;
	bool bTabStop;
	bool bForm;			//This is a Form.
	bool bAllowDrop;
	bool bAllowDropFiles;
	uint uAnchor;
	uint uBackColor;
	uint uForeColor;
	ContextMenu *pContextMenu;
	void *pTag;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

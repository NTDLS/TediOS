////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FORM_H_
#define _FORMS_FORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Form: what an application displays on the desktop, with a title bar and a frame that it draws itself. It can be moved by its title bar,
        resized by its frame, minimized, maximized (or a double click on the title) and closed, each if it allows it.
    Its text is the title. Its bounds are on the desktop and include the frame, the children are in the client area.
    Set the border, the buttons and the layer before Show(). Show() opens the form and Close() closes it again, the
        object stays. Application::Run(&Form) displays a form and handles the events until it is closed.
    Keys go to the control with the focus, then to OnKeyDown() of the form. Tab moves the focus, Enter clicks the
        AcceptButton, Escape the CancelButton and Alt+F4 closes the form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORMBORDER_NONE		0	//No frame and no title bar, like a menu.
#define FORMBORDER_FIXED	1	//Can not be resized.
#define FORMBORDER_SIZABLE	2

#define FORM_TITLE_HEIGHT	24

//What ShowDialog() returns: the button that closed the dialog, see Button::SetDialogResult().
#define FORM_DIRTY_AREAS	8	//Rectangles that are remembered to draw, more become one that is larger.

#define DIALOG_NONE		0
#define DIALOG_OK		1
#define DIALOG_CANCEL	2		//Also when it was closed by its title bar, Alt+F4 or Escape.
#define DIALOG_YES		3
#define DIALOG_NO		4

class MainMenu;
class StatusBar;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Form : public Control {
public:
	Form(void);
	virtual ~Form(void);

	//Before Show().
	void SetBorderStyle(uint uBorder) { this->uBorder = uBorder; }	//FORMBORDER_*
	uint BorderStyle(void) { return this->uBorder; }
	void SetCanMinimize(bool bCan) { this->bCanMinimize = bCan; }
	void SetCanMaximize(bool bCan) { this->bCanMaximize = bCan; }
	void SetCanClose(bool bCan) { this->bCanClose = bCan; }
	void SetShowInTaskbar(bool bShow) { this->bShowInTaskbar = bShow; }
	void SetLayer(uint uLayer) { this->uLayer = uLayer; }		//0, FORM_BOTTOM or FORM_TOPMOST.
	void SetCanActivate(bool bCan) { this->bCanActivate = bCan; }	//False: a click leaves the keys where they are.

	void SetMinimumSize(int iWidth, int iHeight);
	void SetClientSize(int iWidth, int iHeight);	//The size of the inside.
	void SetSize(int iWidth, int iHeight);			//Show() still picks the place, unless one was given.
	void CenterToScreen(void);
	void SetAcceptButton(Control *pButton) { this->pAccept = pButton; }	//Enter clicks it.
	void SetCancelButton(Control *pButton) { this->pCancel = pButton; }	//Escape clicks it.

	//A menu bar at the top of the client area and a status bar at the bottom, which stay there when it is resized.
	//The form does not own them. ContentRect() is the room between them, for the other controls.
	void SetMainMenu(MainMenu *pMenu);
	void SetStatusBar(StatusBar *pBar);
	Rect ContentRect(void);

	bool Show(void);			//Opens it, or activates it if it is open. False if no form could be made.
	//Displays it over pOwner, which takes no input until it is closed, and returns how it was closed: DIALOG_*. Other
	//forms keep working meanwhile, also timers.
	int ShowDialog(Form *pOwner);
	void SetDialogResult(int iResult) { this->iDialogResult = iResult; this->Close(); }
	int DialogResult(void) { return this->iDialogResult; }
	void Close(void);			//Unless OnClosing() refuses.
	bool IsOpen(void) { return this->Surface.IsOpen(); }
	bool IsBusy(void);			//A dialog or a menu of it is open, or something is dragged: not the time to change by itself what it displays.
	void Activate(void);
	bool IsActive(void) { return this->bActive; }

	void Minimize(void);
	void Maximize(void);
	void Restore(void);
	uint FormState(void) { return this->uState; }	//FORMSTATE_*

	virtual void SetBounds(int iX, int iY, int iWidth, int iHeight);
	virtual Rect ClientRect(void);

	EventHandler Closed;
	EventHandler Activated;
	EventHandler Deactivated;

	//Drag and drop. A handler of ItemDrag calls DoDragDrop(): until the button is released, the control
	//under the mouse that allows a drop gets DragOver, where SetDragEffect() says what a drop there does. When the
	//button is released with an effect, it gets DragDrop. Esc stops it. With the right button, DragDrop usually displays a
	//menu to choose what to do, at DragX() and DragY().
	//DoDragDrop() stays in the form. DoDragFiles() drags files to every form, also of other applications: they get the same events, with the
	//paths in DragFiles(). The files are not touched: whoever gets them copies or moves them.
	void DoDragDrop(Control *pSource);
	void DoDragFiles(Control *pSource, const char *const *sPaths, uint uCount);
	Control *DragSource(void) { return this->pDragSource; }		//Also during DragDrop. NULL if it is dragged from another form.
	uint DragFileCount(void);									//0 after DoDragDrop().
	const char *const *DragFiles(void);							//Complete paths, until the next drag.
	uint DragButton(void) { return this->uDragButton; }			//MOUSEBUTTON_LEFT or MOUSEBUTTON_RIGHT.
	int DragX(void) { return this->iDragX; }					//The mouse, in the control under it.
	int DragY(void) { return this->iDragY; }
	uint DragModifiers(void) { return this->uDragModifiers; }	//KEYMOD_* that are down.
	void SetDragEffect(uint uEffect) { this->uDragEffect = uEffect; }	//DRAG_*.
	uint DragEffect(void) { return this->uDragEffect; }
	void SetDragText(const char *sText);						//In DragOver: displayed at the pointer while there is an effect, like "Move to Files".

	//This control gets everything that the mouse does, wherever the pointer is. For Mouse::Capture(), which hides the
	//pointer. NULL ends it.
	void SetMouseOwner(Control *pControl) { this->pMouseOwner = pControl; }

protected:
	virtual bool OnClosing(void);	//False keeps it open.
	virtual void OnClosed(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnTextChanged(void);		//Also the title of the form.
	virtual void OnFontChanged(void);		//Raises Resize: the application may place controls by the height of the text.
	//For the owner of the desktop, like a taskbar: a form was created, closed, changed its title or state, or was
	//activated. Every form of the application gets it. Desktop::List() tells what the forms are now.
	virtual void OnDesktopChanged(uint uForm);
	//Only for the owner of the desktop: the Windows key was pressed, in any form.
	virtual void OnMenuKey(void);
	//The desktop has another size. This one keeps the form on the screen, and a maximized one in the work area.
	virtual void OnScreenSize(void);
	//A console that the application hosts changed, uProcessId runs on it. Give it to ConsoleView::ConsoleChanged().
	virtual void OnConsoleChanged(uint uProcessId);

private:
	friend class Control;
	friend class ApplicationLoop;

	void HandleEvent(const FORMEVENT *pEvent);
	void HandleMouse(const FORMEVENT *pEvent);
	void HandleKey(const KEYPRESS *pKey);
	void HandleState(uint uState);
	Rect FitIn(const Rect &rWork, const Rect &rBounds);
	void SetActive(bool bActive);

	void Paint(void);								//What was invalidated.
	void InvalidateForm(const Rect &rArea);
	void InvalidateAll(void);
	void Forget(Control *pControl);					//It goes away: it can not have the focus or the mouse.
	bool SetFocusTo(Control *pControl);
	void MoveFocus(bool bForward);
	Control *NextTabStop(Control *pFrom, bool bForward);
	Control *NextInTree(Control *pControl);			//In the order of Tab.

	int Border(void);								//The width of the frame.
	int TitleHeight(void);
	uint HitTest(int iX, int iY);					//HIT_*, in the form.
	Rect TitleButton(uint uHit);					//HIT_MINIMIZE, HIT_MAXIMIZE or HIT_CLOSE.
	void PaintFrame(Painter *pPainter);
	void PaintTitleButton(Painter *pPainter, uint uHit);
	void SetHotButton(uint uHit);
	bool SendMouse(Control *pControl, const MOUSEEVENT *pMouse, uint uWhat);
	void DragTo(const MOUSEEVENT *pMouse);			//The mouse moved while dragging.
	void EndDrag(bool bDrop);
	void LeaveDragTarget(void);
	void HandleDrag(const FORMEVENT *pEvent);		//Files, from any form.
	bool IsDrawnActive(void);						//Active, or a menu of it is open.

	FormSurface Surface;
	Rect rDirty[FORM_DIRTY_AREAS];	//To draw again, in the form.
	int iDirty;				//How many of them.

	uint uBorder;
	uint uLayer;
	bool bCanMinimize;
	bool bCanMaximize;
	bool bCanClose;
	bool bShowInTaskbar;
	bool bCanActivate;
	bool bPlaced;			//It has a position, else Show() picks one.
	int iMinWidth;
	int iMinHeight;

	uint uState;
	uint uStateBeforeMinimize;
	Rect rRestore;			//The bounds before it was maximized.
	bool bActive;

	Control *pFocus;
	Control *pHover;		//The control under the mouse.
	Control *pMouseOwner;	//SetMouseOwner()
	Control *pCapture;		//A button was pressed on it, and is still down.
	bool bCaptureLeft;		//With the left button.
	bool bCaptureInside;	//And the mouse is over it now.
	int iPressX;			//Where it was pressed, in the form.
	int iPressY;
	bool bDragging;			//DoDragDrop() was called, the button is still down. Or files of another form are over this one.
	bool bDraggingFiles;	//They are files: the kernel says where the mouse is.
	bool bDragStarted;		//By DoDragFiles() of this form, and it is not over yet.
	uint uDragButton;
	int iDragX;
	int iDragY;
	Control *pDragSource;
	Control *pDragTarget;	//Under the mouse, allows a drop.
	uint uDragModifiers;
	uint uDragEffect;
	Control *pAccept;
	Control *pCancel;
	Control *pLastClick;	//For a double click.
	uint uLastClick;
	int iLastClickX;		//Where its button went down.
	int iLastClickY;
	MainMenu *pMainMenu;
	StatusBar *pStatusBar;
	Form *pModal;			//The dialog that this form waits for.
	int iDialogResult;

	uint uFrameAction;		//While the title bar or the frame is dragged: HIT_*.
	uint uHotButton;		//The title bar button under the mouse.
	uint uPressedButton;	//The title bar button that was pressed.
	int iGrabX;				//On the screen.
	int iGrabY;
	Rect rGrab;				//The bounds when it was grabbed.
	uint uLastTitleClick;	//For a double click.

	Form *pNextForm;		//All forms of the application, see Application.cpp.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

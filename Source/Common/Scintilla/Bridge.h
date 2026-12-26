////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_BRIDGE_H_
#define _SCINTILLA_BRIDGE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the two halves of this library know of each other.
        ScintillaEditor.cpp has the controls. It is compiled like the Forms library, without type information (-fno-rtti), or it could not inherit from
            its controls.
        Engine.cpp and Platform.cpp have the classes that inherit from those of Scintilla, which need it, and exceptions.
    No exception goes from one half to the other.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What Scintilla calls a window: the editor, its call tip and its list. All are controls on the same form, so that the editor keeps the focus.
class PaneHost {
public:
	virtual Rect Area(void) = 0;					//In the form.
	virtual void SetArea(const Rect &rArea) = 0;
	virtual void Display(bool bShow) = 0;
	virtual void Refresh(const Rect *pArea) = 0;	//Draws it again, or this part of it. NULL is all.

protected:
	~PaneHost(void) { }
};

//The list of words to choose from.
class ListHost : public PaneHost {
public:
	virtual void ClearItems(void) = 0;
	virtual void AddItem(const char *sText) = 0;
	virtual int ItemCount(void) = 0;
	virtual const char *Item(int iIndex) = 0;
	virtual void SelectItem(int iIndex) = 0;
	virtual int SelectedItem(void) = 0;
	virtual int ItemHeight(void) = 0;

protected:
	~ListHost(void) { }
};

class EditorHost : public PaneHost {
public:
	virtual Rect FormArea(void) = 0;				//The room for the call tip and the list, in the form. Empty without a form.
	virtual PaneHost *Tip(void) = 0;				//Made when it is needed. NULL without memory.
	virtual ListHost *List(void) = 0;
	virtual void TakeFocus(void) = 0;
	virtual bool SetBars(int iLines, int iLinePage, int iWidth, int iWidthPage) = 0;	//True if something changed.
	virtual void MoveBars(int iTopLine, int iLeft) = 0;
	virtual void Notify(const void *pNotification) = 0;		//A SCNotification.
	virtual void Settled(void) = 0;					//Scintilla has done all of what it was asked: now events can be raised.

protected:
	~EditorHost(void) { }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum MOUSEACTION {
	MOUSEACTION_DOWN = 0,
	MOUSEACTION_RIGHT,
	MOUSEACTION_MOVE,
	MOUSEACTION_UP,
	MOUSEACTION_LEAVE
};

//Scintilla itself. All positions are in the area of the host.
class EditorEngine {
public:
	static EditorEngine *Create(EditorHost *pHost);		//NULL without memory.
	virtual ~EditorEngine(void) { }

	virtual long Send(uint uMessage, size_t uFirst, long iSecond) = 0;	//SCI_*
	virtual bool SetLexer(const char *sName) = 0;		//One of Lexilla. False if there is none with this name: the text then has no colors.
	virtual void Paint(Painter *pPainter, const Rect &rClip) = 0;
	virtual void PaintTip(Painter *pPainter) = 0;
	virtual void Resized(void) = 0;
	virtual void SetFocused(bool bFocused) = 0;
	virtual bool Key(const KEYPRESS *pKey) = 0;			//False if it means nothing here.
	virtual void Mouse(MOUSEACTION Action, int iX, int iY, uint uModifiers) = 0;
	virtual void ClickTip(int iX, int iY) = 0;
	virtual void ListChanged(bool bActivated) = 0;		//The user selected another item, or chose one.
	virtual void ScrollToLine(int iLine) = 0;			//The lines as they are displayed.
};

//Start.cpp: calls the constructors of the global objects, once.
void StartScintilla(void);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CONSOLEVIEW_H_
#define _FORMS_CONSOLEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ConsoleView: displays the console of a process that it starts, like the shell in Cmd:

            this->View.Ended.Add(this, &MyForm::OnEnded);
            this->View.Start(sPath, sArguments);

            virtual void OnConsoleChanged(uint uProcessId) { this->View.ConsoleChanged(uProcessId); }	//Of the form.

    The application works as on a screen of its own: it gets the keys, also CTRL+C. The mouse selects text: then CTRL+C copies it instead, and
        so does Ctrl+Insert. Ctrl+V and Shift+Insert go to the application: where it asks for a line of text, the kernel types the clipboard.
        The menu of a right click has both. The last lines that scrolled off can be seen with the scroll bar, the wheel, or
        Shift with Page Up and Page Down. An application that uses graphics gets the whole screen meanwhile.
    The process exits when the control is destroyed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "EditMenu.h"
#include "ScrollBar.h"
#include "Timer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONSOLEVIEW_COLUMNS		65536u

class ConsoleView : public Control, public EditTarget {
public:
	ConsoleView(void);
	virtual ~ConsoleView(void);

	//Characters and lines of the screen of the application, before Start(). Otherwise it is as large as the first console.
	void SetScreenSize(int iColumns, int iLines);
	uint Start(const char *sPath, const char *sArguments);	//Once. Returns PROCESS_EXITED if it started.
	void ConsoleChanged(uint uProcessId);	//From Form::OnConsoleChanged().
	int FullWidth(void);			//The size that displays the whole screen of the application, after Start().
	int FullHeight(void);

	bool IsRunning(void) { return this->Info.uResult == PROCESS_RUNNING; }
	uint Result(void) { return this->Info.uResult; }	//How it ended: PROCESSRESULT.
	int ExitCode(void) { return this->Info.iExitCode; }	//After PROCESS_EXITED.

	virtual bool CanCut(void) { return false; }
	virtual bool CanCopy(void);
	virtual bool CanPaste(void);
	virtual void Cut(void) {}
	virtual void Copy(void);
	virtual void Paste(void);
	virtual void SelectAll(void);			//Also the lines that scrolled off.

	EventHandler Ended;				//The process has exited. Its last text is still displayed.

protected:
	virtual ContextMenu *ClickMenu(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnDoubleClick(void);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	int Rows(void) { return this->iHeight / LINE_HEIGHT; }
	uint FollowTop(void);			//The first line to display so that the end of the text, or the cursor, can be seen.
	void Update(void);				//Asks what changed, and draws that.
	void ReadText(void);			//The lines that can be seen.
	void ScrollTo(uint uLine);
	void InvalidateCursor(void);
	//Places in the text are numbers: the line times CONSOLEVIEW_COLUMNS, and the column.
	ui64 PlaceAt(int iX, int iY);
	void Select(ui64 uFrom, ui64 uTo);
	bool GetSelection(ui64 *pStart, ui64 *pEnd);	//False if nothing is selected.

	void OnScroll(Component *pSender);
	void OnBlink(Component *pSender);

	ScrollBar Bar;
	EditMenu *pEditMenu;			//Made when it is needed.
	SYSCONSOLESTART Options;
	ui64 uSelectFrom;				//Where the mouse was pressed, and where it is. The same without a selection.
	ui64 uSelectTo;
	bool bSelecting;
	Timer Blink;
	uint uProcessId;				//0 before Start().
	SYSCONSOLEINFO Info;
	uint uTop;						//The line at the top.
	bool bFollow;					//It moves along with new text.
	bool bCursorOn;					//It blinks.
	ushort *pCells;					//What is displayed: iCellRows lines of Info.uWidth characters.
	int iCellRows;
	ushort *pNew;					//The same size, to compare.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

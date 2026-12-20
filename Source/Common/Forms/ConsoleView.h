////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_CONSOLEVIEW_H_
#define _FORMS_CONSOLEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ConsoleView: displays the console of a process that it starts, like the shell in Cmd:

            this->View.Ended.Add(this, &MyForm::OnEnded);
            this->View.Start(sPath, sArguments);

            virtual void OnConsoleChanged(uint uProgramId) { this->View.ConsoleChanged(uProgramId); }	//Of the form.

    The application works as on a screen of its own: it gets the keys, also CTRL+C when the form gets that as a key, see
        Application::SetExitOnCtrlC(). The last lines that scrolled off can be seen with the scroll bar, the wheel, or
        Shift with Page Up and Page Down. An application that uses graphics gets the whole screen meanwhile.
    The process exits when the control is destroyed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"
#include "Timer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ConsoleView : public Control {
public:
	ConsoleView(void);
	virtual ~ConsoleView(void);

	uint Start(const char *sPath, const char *sArguments);	//Once. Returns PROGRAM_EXITED if it started.
	void ConsoleChanged(uint uProgramId);	//From Form::OnConsoleChanged().
	int FullWidth(void);			//The size that displays the whole screen of the application, after Start().
	int FullHeight(void);

	bool IsRunning(void) { return this->Info.uResult == PROGRAM_RUNNING; }
	uint Result(void) { return this->Info.uResult; }	//How it ended: PROGRAMRESULT.

	EventHandler Ended;				//The process has exited. Its last text is still displayed.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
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
	void OnScroll(Component *pSender);
	void OnBlink(Component *pSender);

	ScrollBar Bar;
	Timer Blink;
	uint uProgramId;				//0 before Start().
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

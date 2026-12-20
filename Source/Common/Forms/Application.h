////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_APPLICATION_H_
#define _FORMS_APPLICATION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Application: runs the forms of the program. There is no message loop to write:

        extern "C" int ProgramMain(void)
        {
            MainForm Main;
            return Application::Run(&Main);
        }

    Run() shows the form, then draws what changed, waits for the next event, sends it to its form and control, and
        runs the timers, until the form is closed or CTRL+C is pressed. The program has to be on the desktop of
        the Desktop program, which makes it with CreateDesktop(): otherwise Run() shows a message and returns 1.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Program/API.h"
#include "Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Form;
class Timer;
class ContextMenu;

namespace Application {
	int Run(Form *pMainForm);	//Until it is closed. 0, or 1 if it could not be shown or CTRL+C ended it.
	int Run(void);				//Until every form is closed.
	void Exit(void);			//Run() returns after this event.
	//True at first: CTRL+C ends Run(). When it is false, the active form gets CTRL+C as a key, for Copy.
	void SetExitOnCtrlC(bool bExit);
	void Update(void);			//Draws what changed now, in the middle of long work. Input waits until it is done.

	//The desktop and the font. Form::Show() does this. False, with a message, if the program is on no desktop: Forms
	//	programs are started from Desktop.
	bool Initialize(void);
	//For the Desktop program: a desktop of its own, then Initialize(). False if it is on one already.
	//	The color is only seen until Desktop draws its own background.
	bool CreateDesktop(uint uColor = COLOR_DESKTOP);
	int DesktopWidth(void);
	int DesktopHeight(void);
	//What the user prefers in all programs. It is read again when a window of the program is activated. A program that shows a
	//	clock can call Refresh() more often.
	Preferences *Prefs(void);
	Rect WorkArea(void);		//What a maximized form gets: the desktop without the taskbar.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the library: the forms, timers and the open menu of the program.
class ApplicationLoop {
public:
	static void AddForm(Form *pForm);
	static void RemoveForm(Form *pForm);
	static void NextPlace(int *pX, int *pY);	//Where Show() puts a form that has no position.

	static void AddTimer(Timer *pTimer);
	static void RemoveTimer(Timer *pTimer);

	static void SetOpenMenu(ContextMenu *pMenu, Form *pOwner);	//NULL when it closed.
	static ContextMenu *OpenMenu(void);
	static Form *OpenMenuOwner(void);
	static void SetPopupOwner(Form *pOwner);	//A drop down list of a control on it is open: it is drawn active.
	static Form *PopupOwner(void);
	static bool IsExiting(void);				//Application::Exit() was called.

	static int Run(Form *pMainForm);

	static bool HandleOne(void);	//Draws, waits and handles one event. False when CTRL+C was pressed.
	static void PaintAll(void);		//Draws what changed on every form.

private:
	static void RunTimers(void);
	static uint TimeToNextTimer(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

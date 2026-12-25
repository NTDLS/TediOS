////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_APPLICATION_H_
#define _FORMS_APPLICATION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Application: runs the forms of the application. There is no message loop to write:

        extern "C" int ApplicationMain(void)
        {
            MainForm Main;
            return Application::Run(&Main);
        }

    Run() displays the form, then draws what changed, waits for the next event, sends it to its form and control, and
        runs the timers, until the form is closed or CTRL+C is pressed. The application has to be on the desktop of
        the Desktop application, which makes it with CreateDesktop(): otherwise Run() displays a message and returns 1.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Form;
class Timer;
class ContextMenu;

#define DESKTOP_WIDTH	1024	//When nothing else is asked for.
#define DESKTOP_HEIGHT	768

namespace Application {
	int Run(Form *pMainForm);	//Until it is closed. 0, or 1 if it could not be displayed or CTRL+C ended it.
	int Run(void);				//Until every form is closed.
	void Exit(void);			//Run() returns after this event.
	//False at first: the active form gets CTRL+C as a key, for Copy. When it is true, CTRL+C ends Run().
	void SetExitOnCtrlC(bool bExit);
	void Update(void);			//Draws what changed now, in the middle of long work. Input waits until it is done.

	//The desktop and the font. Form::Show() does this. False, with a message, if the application is on no desktop: Forms
	//	applications are started from Desktop.
	bool Initialize(void);
	//For the Desktop application: a desktop of its own, then Initialize(). False if it is on one already.
	//	The color is only seen until Desktop draws its own background. The largest size that the screen has and that fits in this one.
	bool CreateDesktop(uint uColor = COLOR_DESKTOP, uint uWidth = DESKTOP_WIDTH, uint uHeight = DESKTOP_HEIGHT);
	int DesktopWidth(void);
	int DesktopHeight(void);
	//What the user prefers in all applications. It is read again when the user changes it, and when a window of the application is activated.
	//	RefreshPrefs() reads it if the files have changed, or always with bAlways, and draws everything again. True if it did.
	Preferences *Prefs(void);
	bool RefreshPrefs(bool bAlways = false);
	Rect WorkArea(void);		//What a maximized form gets: the desktop without the taskbar.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the library: the forms, timers and the open menu of the application.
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
	static void FontChanged(void);
	static void InvalidateAll(void);	//Draws every form again.

	static bool HandleOne(void);	//Draws, waits and handles one event. False when CTRL+C was pressed.
	static void PaintAll(void);		//Draws what changed on every form.

private:
	static void RunTimers(void);
	static uint TimeToNextTimer(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

# Application

`Forms/Application.h`. Runs the forms of the application. There is no message loop to write:

```cpp
extern "C" int ApplicationMain(void)
{
	MainForm Main;
	return Application::Run(&Main);
}
```

`Run()` displays the form. Then it draws what changed, waits for the next event, sends it to its form and control, and runs the timers,
until the form is closed.

## Functions

`Application` is a namespace.

| Function | What it does |
|---|---|
| `Run(pMainForm)` | Runs until this form is closed. Returns 0, or 1 if it could not be displayed |
| `Run()` | Runs until every form is closed. Display at least one before it |
| `Exit()` | `Run()` returns after this event. Open dialogs close first, with `DIALOG_CANCEL` |
| `SetExitOnCtrlC(bExit)` | `false`, the default: the active form gets Ctrl+C as a key, for Copy. `true`: Ctrl+C ends `Run()`, and that returns 1 |
| `Update()` | Draws what changed now, in the middle of long work. Input waits until the handler is done |
| `DesktopWidth()`, `DesktopHeight()` | The size of the screen in pixels |
| `Prefs()` | The [Preferences](../API/Preferences.md) of the user. They are read again when the user changes them |
| `RefreshPrefs()` | Reads them and the [theme](../Guide/Themes.md) again if a file has changed, or always with `true`. It is `true` and all forms are drawn again if something did |
| `WorkArea()` | The desktop without the taskbar, as a [Rect](Painter.md#rect): what a maximized form gets |
| `Initialize()` | Gets the desktop and the font. `Form::Show()` does this. Call it before using `DesktopWidth()` earlier than that. `false`, with a message, if the application is on no desktop |
| `CreateDesktop(uColor, uWidth, uHeight)` | Only for the Desktop application: makes a desktop of this color, with the largest size of the screen that fits in this one. `false` if the application is on one already |

## Several forms

Forms that are not dialogs work side by side:

```cpp
class MainForm : public Form {
private:
	void OnShowLog(Component *pSender) { this->Log.Show(); }	//Opens it, or brings it to the front.

	LogForm Log;		//Closed until Show(), and the object stays when it is closed again.
};
```

`Run(&Main)` returns when the main form is closed, also when others are open. They close when their objects are destroyed.

## Long work

Everything of the forms runs in one thread. These are the ways to do something that takes long:

**A few seconds, with progress.** Do it in the handler, and call `Application::Update()` now and then. The user can not click anything
meanwhile. `Keyboard::KillCommand()` tells if Ctrl+C was pressed.

**In small steps.** Do a small part in each `Tick` of a [Timer](../Controls/Timer.md). The form keeps working.

**In a thread.** `CreateThread()` runs a function at the same time, on another CPU if there is one. A thread must not touch forms or
controls. It leaves its result in a variable, and a `Timer` looks at it:

```cpp
#include "../../../Common/Forms/Forms.h"

class ThreadForm : public Form {
public:
	ThreadForm(void)
	{
		this->uDone = 0;
		this->uThread = 0;
		this->bStop = false;
		this->SetText("Thread");
		this->SetClientSize(280, 60);
		this->Bar.SetBounds(16, 20, 248, 20);
		this->Bar.SetShowText(true);
		this->Add(&this->Bar);
		this->Watch.SetInterval(100);
		this->Watch.Tick.Add(this, &ThreadForm::OnWatch);
		this->Watch.Start();
		CreateThread(ThreadForm::Work, this, &this->uThread);
	}

	virtual ~ThreadForm(void)
	{
		this->bStop = true;			//The thread uses this object: it has to end first.
		int iExitCode;
		if(this->uThread)
		{
			WaitThread(this->uThread, WAIT_FOREVER, &iExitCode);
		}
	}

private:
	//In the other thread: no forms and no controls here.
	static int Work(void *pArgument)
	{
		ThreadForm *pForm = (ThreadForm *)pArgument;
		for(int iStep = 0; iStep < 100 && !pForm->bStop; iStep++)
		{
			Sleep(50);				//The work.
			AtomicAdd(&pForm->uDone, 1);
		}
		return 0;
	}

	void OnWatch(Component *pSender) { this->Bar.SetValue(this->uDone); }

	ProgressBar Bar;
	Timer Watch;
	volatile uint uDone;
	volatile bool bStop;
	uint uThread;
};

extern "C" int ApplicationMain(void)
{
	ThreadForm Main;
	return Application::Run(&Main);
}
```

See [Threads](../API/Threads.md).

## Constants

Private, in `Application.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `DESKTOP_WIDTH`, `DESKTOP_HEIGHT` | 1024, 768 | The size that `CreateDesktop()` makes when nothing else is asked for. A desktop needs a few copies of the screen in memory |
| `MAX_TIMER_TICKS` | 64 | Timer ticks handled in one go |
| `MAX_EVENTS_FIRST` | 16 | Events handled in a row before the timers get a turn |

## ApplicationLoop

The class `ApplicationLoop` in the same header is for the library itself: the list of forms, timers and the open menu. Applications do not
use it.

| Member | What it does |
|---|---|
| `AddForm()`, `RemoveForm()`, `AddTimer()`, `RemoveTimer()` | Constructors and destructors of `Form` and `Timer` call them |
| `NextPlace(&iX, &iY)` | Where `Show()` puts a form without a position: 40, 30 and then 30 pixels further for each window, up to eight |
| `SetOpenMenu()`, `OpenMenu()`, `OpenMenuOwner()` | The menu that is open |
| `SetPopupOwner()`, `PopupOwner()` | The form whose drop down list is open. It is drawn active |
| `HandleOne()` | Draws, waits and handles one event. `Run()` and `ShowDialog()` are loops around it |
| `IsExiting()`, `PaintAll()`, `Run()` | The rest of the loop |

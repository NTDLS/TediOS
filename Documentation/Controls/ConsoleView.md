# ConsoleView

`Forms/ConsoleView.h`. Displays the console of a process that it starts, like the shell in `cmd`. The application works as on a screen of its
own, and gets the keys. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class ConsoleForm : public Form {
public:
	ConsoleForm(void)
	{
		this->SetText("ConsoleView");
		this->SetClientSize(660, 400);
		this->View.SetBounds(0, 0, 660, 400);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.Ended.Add(this, &ConsoleForm::OnEnded);
		this->Add(&this->View);
	}

	bool Start(void)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!FindInstalledApplication("SHELL", sPath) || this->View.Start(sPath, "NOSTARTUP") != PROCESS_EXITED)
		{
			return false;
		}
		this->SetClientSize(this->View.FullWidth(), this->View.FullHeight());
		return true;
	}

protected:
	//The kernel tells the form that the console changed, and the form tells the control.
	virtual void OnConsoleChanged(uint uProcessId) { this->View.ConsoleChanged(uProcessId); }

private:
	void OnEnded(Component *pSender) { this->Close(); }

	ConsoleView View;
};

extern "C" int ApplicationMain(void)
{
	Application::SetExitOnCtrlC(false);		//Ctrl+C goes to the application in the view.
	ConsoleForm Main;
	if(!Main.Start())
	{
		MessageBox::Show(NULL, "The shell could not be started.", "ConsoleView", MB_OK, ICON_ERROR);
		return 1;
	}
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `Start(sPath, sArguments)` | Starts an application on a console that this control displays. Only once. Returns `PROCESS_EXITED` if it started, otherwise another [PROCESSRESULT](../API/Applications.md#processresult) |
| `ConsoleChanged(uProcessId)` | Call it from `OnConsoleChanged()` of the form. Without it, nothing is drawn |
| `FullWidth()`, `FullHeight()` | The size that displays the whole screen of the application, after `Start()` |
| `IsRunning()` | The process has not exited |
| `Result()` | How it ended, a `PROCESSRESULT` |
| `Ended` | Event: the process has exited. Its last text is still displayed |

The process is terminated when the control is destroyed.

## Keys and mouse

| Input | What it does |
|---|---|
| Shift+Page Up, Shift+Page Down, the wheel, the scroll bar | Displays the last lines that scrolled off |
| Ctrl+C | Stops the application in the view, if `Application::SetExitOnCtrlC(false)` was called. Otherwise it ends your own application |
| Enter | Displays an application that uses graphics again: such an application gets the whole screen |
| Every other key | Goes to the application |

## Defaults

A black background, a tab stop.

## Constants

Private, in `ConsoleView.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `BLINK_INTERVAL` | 500 | Milliseconds that the cursor is displayed, and then hidden |

[HostedConsole](../API/Desktop.md#hostedconsole) is the API below this control, for an application that wants to read the console itself.

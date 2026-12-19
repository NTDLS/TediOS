# ConsoleView

`Forms/ConsoleView.h`. Shows the console of a program that it starts, like the shell in `cmd`. The program works as on a screen of its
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
		char sPath[PROGRAM_MAX_PATH];
		if(!FindInstalledProgram("SHELL", sPath) || this->View.Start(sPath, "NOSTARTUP") != PROGRAM_EXITED)
		{
			return false;
		}
		this->SetClientSize(this->View.FullWidth(), this->View.FullHeight());
		return true;
	}

protected:
	//The kernel tells the form that the console changed, and the form tells the control.
	virtual void OnConsoleChanged(uint uProgramId) { this->View.ConsoleChanged(uProgramId); }

private:
	void OnEnded(Component *pSender) { this->Close(); }

	ConsoleView View;
};

extern "C" int ProgramMain(void)
{
	Application::SetExitOnCtrlC(false);		//Ctrl+C goes to the program in the view.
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
| `Start(sPath, sArguments)` | Starts a program on a console that this control shows. Only once. Returns `PROGRAM_EXITED` if it started, otherwise another [PROGRAMRESULT](../API/Programs.md#programresult) |
| `ConsoleChanged(uProgramId)` | Call it from `OnConsoleChanged()` of the form. Without it, nothing is drawn |
| `FullWidth()`, `FullHeight()` | The size that shows the whole screen of the program, after `Start()` |
| `IsRunning()` | The program has not ended |
| `Result()` | How it ended, a `PROGRAMRESULT` |
| `Ended` | Event: the program has ended. Its last text is still shown |

The program is ended when the control is destroyed.

## Keys and mouse

| Input | What it does |
|---|---|
| Shift+Page Up, Shift+Page Down, the wheel, the scroll bar | Shows the last lines that scrolled off |
| Ctrl+C | Stops the program in the view, if `Application::SetExitOnCtrlC(false)` was called. Otherwise it ends your own program |
| Enter | Shows a program that uses graphics again: such a program gets the whole screen |
| Every other key | Goes to the program |

## Defaults

A black background, a tab stop.

## Constants

Private, in `ConsoleView.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `BLINK_INTERVAL` | 500 | Milliseconds that the cursor is shown, and then hidden |

[HostedConsole](../API/Desktop.md#hostedconsole) is the API below this control, for a program that wants to read the console itself.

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
| `SetScreenSize(iColumns, iLines)` | The size of the screen of the application, before `Start()`. Otherwise it is that of the first console, which can be larger than a window should be |
| `ConsoleChanged(uProcessId)` | Call it from `OnConsoleChanged()` of the form. Without it, nothing is drawn |
| `FullWidth()`, `FullHeight()` | The size that displays the whole screen of the application, after `Start()` |
| `Copy()`, `Paste()`, `SelectAll()`, `CanCopy()`, `CanPaste()` | For a menu. The [clipboard](../API/Clipboard.md) is that of all applications |
| `IsRunning()` | The process has not exited |
| `Result()` | How it ended, a `PROCESSRESULT` |
| `ExitCode()` | Its exit code, if the result is `PROCESS_EXITED` |
| `Ended` | Event: the process has exited. Its last text is still displayed |

The process is terminated when the control is destroyed.

## Keys and mouse

| Input | What it does |
|---|---|
| Shift+Page Up, Shift+Page Down, the wheel, the scroll bar | Displays the last lines that scrolled off |
| Dragging, a double click | Selects text, or a word. Also the lines that scrolled off. Shift+click selects up to there |
| Ctrl+C | Copies what is selected. Without a selection, it stops the application in the view |
| Ctrl+Insert | Copies |
| Ctrl+V, Shift+Insert | Go to the application. When it asks for a line of text, the kernel types the clipboard, also several lines |
| A right click | A menu to copy and paste, unless `SetContextMenu()` was called |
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

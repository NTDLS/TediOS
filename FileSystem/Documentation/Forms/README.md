# Forms

The Forms library, `Source/Common/Forms`, is how an application displays forms on the desktop. It works much like WinForms.

| Page | What is in it |
|---|---|
| [Application](Application.md) | Running the application: `Application::Run()`, Ctrl+C, the desktop |
| [Form](Form.md) | Its frame, size, state, menu bar, keys and events |
| [Events](Events.md) | `Component` and `EventHandler` |
| [Layout](Layout.md) | Placing controls, anchors, sizes |
| [Dialogs](Dialogs.md) | `ShowDialog()`, `MessageBox`, `InputBox`, `OpenFileDialog`, `SaveFileDialog`, `FontDialog` |
| [Painter](Painter.md) | Drawing, `Rect`, icons, and all colors |
| [Custom controls](CustomControls.md) | A control of your own |
| [Drag and drop](DragAndDrop.md) | Inside a form, and files to other applications |
| [How it works](Design.md) | Desktops in the kernel, forms, input, events, drawing |
| [Controls](../Controls/README.md) | Every control, one page each |

## The smallest Forms application

```cpp
#include "../../../Common/Forms/Forms.h"

class MainForm : public Form {
public:
	MainForm(void)
	{
		this->SetText("Hello");
		this->SetClientSize(240, 80);
		this->Hello.SetText("Hello, world!");
		this->Hello.SetLocation(20, 20);
		this->Add(&this->Hello);
	}

private:
	Label Hello;
};

extern "C" int ApplicationMain(void)
{
	MainForm Main;
	return Application::Run(&Main);
}
```

Its `Build.bat` names the library, and Imaging, which Forms draws pictures with:

```bat
@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" HELLO Forms Imaging
```

[Your first app](../Guide/FirstApp.md) does this step by step.

## How an application is made

- **A form is a class** that derives from `Form`. Its controls are members. The constructor sets them up and adds them.
- **Events** are members like `Click`. A method of the form handles one: `this->Ok.Click.Add(this, &MainForm::OnOk)`.
- **There is no message loop.** `Application::Run()` displays the form, and handles everything until it is closed.
- **One thread does it all.** While a handler runs, nothing is drawn and no key is handled, so handlers have to be short. For long
  work, see [Application](Application.md#long-work).
- **Positions are in pixels**, in the client area of the parent. The user chooses the font in [Preferences](../API/Preferences.md), so leave some room around
  text.

## Rules to remember

- Forms and controls are never global objects: a process runs no constructors of globals. Make them in `ApplicationMain()`, as members, or
  with `new`.
- A Forms application only runs on the desktop. Type `desktop` in the shell, and start it there with the Task button, *Run...*. From the shell it
  says so, and ends.
- Do not delete the sender of an event in its own handler. Close a form with `Close()`, and delete it later.
- Colors are `0x00RRGGBB`. The pixels of an `Image` are `0xAARRGGBB`.

## For those who know WinForms

| WinForms | Here |
|---|---|
| `Application.Run(new MainForm())` | `MainForm Main; return Application::Run(&Main);` |
| `Button.Click += OnOk` | `this->Ok.Click.Add(this, &MainForm::OnOk)` |
| `(object sender, EventArgs e)` | `(Component *pSender)`. Details are asked from the sender |
| `Text`, `Enabled`, ... | `SetText()` and `Text()`, `SetEnabled()` and `Enabled()` |
| `Controls.Add(x)` | `this->Add(&this->x)` |
| `Anchor`, `Tag`, `ContextMenuStrip` | `SetAnchor()`, `SetTag()`, `SetContextMenu()` |
| `Dock` | `SetMainMenu()`, `SetStatusBar()`, and anchors for the rest |
| `DoEvents()` | Does not exist. `Application::Update()` only draws |
| `BeginInvoke()` | Does not exist. A thread leaves its result in a variable, and a `Timer` looks at it |
| `FormClosing` | Override `OnClosing()`, return `false` to stay open |
| `GroupBox` | `Panel` with `PANELBORDER_GROUP` |
| `PictureBox` | `Picture`, or `ImageBox` to zoom |
| `RadioButton`, `TabControl`, `DataGridView` | Do not exist |

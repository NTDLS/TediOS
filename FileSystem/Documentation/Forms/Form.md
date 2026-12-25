# Form

`Forms/Form.h`. What an application displays on the desktop, with a title bar and a frame. It is a [Control](../Controls/Control.md), so everything there
works on it too: `SetText()` is the title, and `Add()` puts controls on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class NotesForm : public Form {
public:
	NotesForm(void)
	{
		this->bChanged = false;
		this->SetText("Notes");
		this->SetClientSize(360, 220);
		this->SetMinimumSize(240, 160);

		this->Note.SetBounds(12, 12, 336, 24);
		this->Note.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
		this->Note.TextChanged.Add(this, &NotesForm::OnChanged);
		this->Add(&this->Note);

		this->CloseButton.SetText("Close");
		this->CloseButton.SetLocation(260, 182);
		this->CloseButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->CloseButton.Click.Add(this, &NotesForm::OnClose);
		this->Add(&this->CloseButton);
		this->SetCancelButton(&this->CloseButton);
	}

protected:
	//Asked by Close(), the button in the title bar and Alt+F4.
	virtual bool OnClosing(void)
	{
		return !this->bChanged
			|| MessageBox::Show(this, "Close without saving?", "Notes", MB_YESNO, ICON_QUESTION) == DIALOG_YES;
	}

	//A key that no control used.
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_F1)
		{
			MessageBox::Show(this, "Type a note.", "Help", MB_OK, ICON_INFORMATION);
			return true;
		}
		return Form::OnKeyDown(pKey);
	}

private:
	void OnChanged(Component *pSender) { this->bChanged = true; }
	void OnClose(Component *pSender) { this->Close(); }

	TextBox Note;
	Button CloseButton;
	bool bChanged;
};

extern "C" int ApplicationMain(void)
{
	NotesForm Main;
	return Application::Run(&Main);
}
```

## Before Show()

Set these in the constructor. They are used when the form is opened.

| Member | What it does | Default |
|---|---|---|
| `SetBorderStyle(uBorder)`, `BorderStyle()` | The frame, see below | `FORMBORDER_SIZABLE` |
| `SetCanMinimize(bCan)` | The button to minimize | `true` |
| `SetCanMaximize(bCan)` | The button to maximize, and a double click on the title | `true` |
| `SetCanClose(bCan)` | The button to close, and Alt+F4. `Close()` still works | `true` |
| `SetShowInTaskbar(bShow)` | A button on the taskbar. Dialogs use `false` | `true` |
| `SetLayer(uLayer)` | 0, or `FORM_BOTTOM` (below all others, like the background of Desktop) or `FORM_TOPMOST` (above all others, like a menu) | 0 |
| `SetCanActivate(bCan)` | `false`: a click leaves the keys where they are, like the taskbar does | `true` |
| `SetMinimumSize(iWidth, iHeight)` | The user can not make it smaller, and neither can `SetBounds()`. Includes the frame | Room for the title bar |

| Border | Value | Meaning |
|---|---|---|
| `FORMBORDER_NONE` | 0 | No frame and no title bar, like a menu |
| `FORMBORDER_FIXED` | 1 | Can not be resized |
| `FORMBORDER_SIZABLE` | 2 | Can be resized by its frame and corners |

`SetBorderStyle()` comes before `SetClientSize()`, which adds the size of the frame.

## Size and place

| Member | What it does |
|---|---|
| `SetClientSize(iWidth, iHeight)` | The size of the inside. Usually the best one to use |
| `SetSize(iWidth, iHeight)` | The size with the frame. `Show()` still picks the place |
| `SetBounds()`, `SetLocation()` | Also the place, on the desktop |
| `CenterToScreen()` | Puts it in the middle |
| `ClientRect()` | The inside of the frame, as a [Rect](Painter.md#rect). Positions of controls are relative to its corner |
| `ContentRect()` | The client area without the menu bar and the status bar, with its corner relative to the client area |

Without a place, forms are put a little further to the right and below for each form that is open. A dialog goes over its owner.

## Display and close

| Member | What it does |
|---|---|
| `Show()` | Opens it, or activates it if it is open. `false` if no form could be made |
| `ShowDialog(pOwner)` | Opens it over its owner and waits until it is closed, see [Dialogs](Dialogs.md) |
| `SetDialogResult(iResult)`, `DialogResult()` | What `ShowDialog()` returns. Setting it closes the form |
| `Close()` | Closes it, unless `OnClosing()` returns `false`. The object stays, and `Show()` opens it again with everything in it |
| `IsOpen()` | It has a form, also when it is minimized |
| `IsBusy()` | A dialog or a menu of it is open, or something is dragged. A timer should not change what is displayed then |
| `Activate()`, `IsActive()` | To the top, with the keys |
| `Minimize()`, `Maximize()`, `Restore()` | Its state |
| `FormState()` | `FORMSTATE_HIDDEN` (0), `FORMSTATE_NORMAL` (1), `FORMSTATE_MINIMIZED` (2) or `FORMSTATE_MAXIMIZED` (3) |

Only an open form can be minimized and maximized: do it after `Show()`.

## Menu bar and status bar

| Member | What it does |
|---|---|
| `SetMainMenu(pMenu)` | Puts a [MainMenu](../Controls/Menu.md) at the top, and gives it the keys Alt, F10 and its shortcuts |
| `SetStatusBar(pBar)` | Puts a [StatusBar](../Controls/StatusBar.md) at the bottom |

Both stay there when the form is resized. The form does not own them: make them members. Call these before using `ContentRect()`.

## Events

| Event | When |
|---|---|
| `Closed` | The form was closed |
| `Activated`, `Deactivated` | It got or lost the keys |
| `Resize`, `TextChanged`, ... | Those of [Control](../Controls/Control.md#events) |

There is no event for the first `Show()`. Do it in the constructor, or in a public function that `ApplicationMain()` calls.

## To override

| Function | What it is for |
|---|---|
| `OnClosing()` | Return `false` to stay open. Also called when the system shuts down, which terminates the process 15 seconds later. Not asked for the main form when Ctrl+C or `Application::Exit()` terminates the process |
| `OnClosed()` | Raises `Closed` |
| `OnKeyDown(pKey)` | Keys that no control used. Return `true` if you did |
| `OnPaint(pPainter)` | Fills the client area and draws the frame. Call `Form::OnPaint()` first, then draw. Positions are in the form, so add `ClientRect().iX` and `iY` |
| `OnResize()` | Place controls that anchors can not handle. Call `Form::OnResize()` as well |
| `OnTextChanged()` | Also changes the title of the form |
| `OnDesktopChanged(uForm)` | Only for the owner of the desktop, like a taskbar: a form was created, closed, activated, or changed its title or state |
| `OnMenuKey()` | Only for the owner of the desktop: the Windows key was pressed, in any form |
| `OnScreenSize()` | The desktop has another size. `Form::OnScreenSize()` moves the form back onto the screen, makes it smaller if it has to, and gives a maximized one the new work area |
| `OnConsoleChanged(uProcessId)` | A console that the application hosts changed. Give it to [ConsoleView::ConsoleChanged()](../Controls/ConsoleView.md) |

`DoDragDrop()`, `DoDragFiles()`, `DragFiles()`, `SetDragText()`, `DragSource()`, `DragButton()`, `DragX()`, `DragY()`, `DragModifiers()`, `SetDragEffect()` and `DragEffect()` are in
[Drag and drop](DragAndDrop.md).

## Keys

A key goes to the first of these that uses it:

1. While something is dragged: Escape stops the drag, and all other keys are ignored.
2. Alt+F4: closes the form, if it can be closed.
3. The control with the focus, for its own keys that a menu item can have too: Ctrl+C in a [TextBox](../Controls/TextBox.md). See `TakesKey()` of [Control](../Controls/Control.md).
4. The menu bar: Alt with a letter, F10, and the shortcuts of its items.
5. The control with the focus, `OnKeyDown()`.
6. Tab and Shift+Tab: the next or previous tab stop, in the order the controls were added.
7. The form, `OnKeyDown()`.
8. Alt with a letter: the [Button](../Controls/Button.md) with that `&` letter.
9. Enter: the `AcceptButton`. Escape: the `CancelButton`.

| Member | What it does |
|---|---|
| `SetAcceptButton(pButton)` | Enter clicks it |
| `SetCancelButton(pButton)` | Escape clicks it |

Ctrl+C is a key like the others, unless `Application::SetExitOnCtrlC(true)` was called. `Show()` gives the focus to the first tab stop, if no
control has it yet: call `Focus()` in the constructor, after `Add()`, for another one.

## Mouse

- The title bar moves the form, the frame and corners resize it, and a double click on the title maximizes it.
- The control that a button is pressed on gets the mouse until all buttons are released.
- A release of the left button over that control is a `Click`. A release of the right button displays its context menu, or the one of the
  nearest parent that has one.

## Defaults

400 x 300 pixels with the frame, `COLOR_FACE`, sizable, with all three buttons.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `FORM_TITLE_HEIGHT` | `Form.h` | 24 | The height of the title bar |
| `FORM_DIRTY_AREAS` | `Form.h` | 8 | Rectangles that are remembered to draw |
| `TITLE_BUTTON_WIDTH` | `Form.cpp` | 34 | The width of each button in the title bar |
| `SIZABLE_BORDER` | `Form.cpp` | 4 | The width of the frame of a sizable form. A fixed one has 1 |
| `CORNER_SIZE` | `Form.cpp` | 16 | How close to a corner the frame resizes in both directions |
| `DRAG_DISTANCE` | `Form.cpp` | 5 | Pixels that the mouse moves with a button down before it drags an item |
| `HIT_NONE`, `HIT_CLIENT`, `HIT_CAPTION`, `HIT_MINIMIZE`, `HIT_MAXIMIZE`, `HIT_CLOSE`, `HIT_FRAME` | `Form.cpp` | 0 to 6 | Which part of the form is under the mouse |
| `HIT_RESIZE` | `Form.cpp` | 0x100 | Added to the sides that are resized |
| `MOUSE_DOWN`, `MOUSE_UP`, `MOUSE_MOVE`, `MOUSE_WHEEL` | `Form.cpp` | 1 to 4 | Which `OnMouse...()` function is called |

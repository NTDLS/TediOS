# TextBox

`Forms/TextBox.h`. One line of text that the user can change. For many lines there is [TextEditor](TextEditor.md). Everything of
[Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/STDLib.H"

class LoginForm : public Form {
public:
	LoginForm(void)
	{
		this->SetText("Log in");
		this->SetClientSize(300, 130);

		this->NameLabel.SetText("Name:");
		this->NameLabel.SetLocation(16, 20);
		this->Name.SetBounds(100, 16, 184, 24);
		this->Name.SetMaxLength(32);
		this->Name.TextChanged.Add(this, &LoginForm::OnChanged);

		this->PasswordLabel.SetText("Password:");
		this->PasswordLabel.SetLocation(16, 52);
		this->Password.SetBounds(100, 48, 184, 24);
		this->Password.SetPasswordChar('*');

		this->Ok.SetText("OK");
		this->Ok.SetLocation(196, 88);
		this->Ok.SetEnabled(false);		//Until there is a name.
		this->Ok.Click.Add(this, &LoginForm::OnOk);

		this->Add(&this->NameLabel);
		this->Add(&this->Name);
		this->Add(&this->PasswordLabel);
		this->Add(&this->Password);
		this->Add(&this->Ok);
		this->SetAcceptButton(&this->Ok);
	}

private:
	void OnChanged(Component *pSender) { this->Ok.SetEnabled(*this->Name.Text() != 0); }

	void OnOk(Component *pSender)
	{
		if(strcmp(this->Password.Text(), "secret"))
		{
			MessageBox::Show(this, "That is not the password.", "Log in", MB_OK, ICON_WARNING);
			this->Password.SelectAll();
			this->Password.Focus();
			return;
		}
		this->Close();
	}

	Label NameLabel;
	TextBox Name;
	Label PasswordLabel;
	TextBox Password;
	Button Ok;
};

extern "C" int ApplicationMain(void)
{
	LoginForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetText(sText)`, `Text()` | What is in it |
| `SetMaxLength(uMaxLength)`, `MaxLength()` | The most characters that can be typed. 255 by default |
| `SetReadOnly(bReadOnly)`, `ReadOnly()` | The text can be selected, but not changed |
| `SetPasswordChar(cPassword)` | Displays this instead of every character. 0, the default, displays the text |
| `Select(iStart, iLength)` | Selects a part. The caret goes to the end of it |
| `SelectAll()` | Selects everything: typing then replaces it |
| `Cut()`, `Copy()`, `Paste()` | With the [clipboard](../API/Clipboard.md). Only the first line is pasted. A password can not be copied, and a read-only text not changed |
| `CanCut()`, `CanCopy()`, `CanPaste()` | Whether that would do something |
| `SelectionStart()`, `SelectionLength()` | What is selected. The length is 0 for none |
| `TextChanged` | Event of [Control](Control.md#events): after every change, also by `SetText()` |

## Keys and mouse

| Input | What it does |
|---|---|
| Left, Right | Moves the caret |
| Ctrl+Left, Ctrl+Right | By a word |
| Home, End | To the start or the end |
| Shift with any of these | Selects |
| Ctrl+A | Selects all |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy and paste. Also Shift+Delete, Ctrl+Insert and Shift+Insert |
| A right click | A menu for these, unless `SetContextMenu()` was called |
| Backspace, Delete | Deletes the selection, or one character |
| A click, dragging | Places the caret, selects |

Enter, Escape and Tab are not used: they go to the form, for its `AcceptButton`, its `CancelButton` and the next control.

## Defaults

160 x 24 pixels, a tab stop, `COLOR_CONTENT` behind the text.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TEXT_MARGIN` | `TextBox.cpp` | 4 | Pixels between the border and the text |

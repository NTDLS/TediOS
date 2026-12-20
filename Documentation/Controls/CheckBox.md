# CheckBox

`Forms/CheckBox.h`. A box with a text, that a click or Space checks and unchecks. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class CheckForm : public Form {
public:
	CheckForm(void)
	{
		this->SetText("CheckBox");
		this->SetClientSize(260, 90);

		this->Remember.SetText("Remember my name");
		this->Remember.SetLocation(16, 16);
		this->Remember.SetChecked(true);
		this->Remember.CheckedChanged.Add(this, &CheckForm::OnRemember);
		this->Add(&this->Remember);

		this->Name.SetBounds(16, 48, 228, 24);
		this->Add(&this->Name);
	}

private:
	void OnRemember(Component *pSender) { this->Name.SetEnabled(this->Remember.Checked()); }

	CheckBox Remember;
	TextBox Name;
};

extern "C" int ApplicationMain(void)
{
	CheckForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetChecked(bChecked)`, `Checked()` | Whether it is checked |
| `SetText(sText)` | The text at the right of the box. A `&` is drawn as it is: it has no key with Alt |
| `SetAutoSize(bAutoSize)` | `true`, the default: as wide as its text. `false`: it keeps its width |
| `CheckedChanged` | Event: it was checked or unchecked, by the user or by `SetChecked()` |

A click anywhere on the control works, also on the text. `Click` is raised after `CheckedChanged`.

| Key | What it does |
|---|---|
| Space | Checks or unchecks it |

## Defaults

22 pixels high, as wide as the text, a tab stop, not checked.

## Constants

Private, in `CheckBox.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `BOX_SIZE` | 14 | The width and height of the box |
| `TEXT_GAP` | 6 | Pixels between the box and the text |

There is no radio button. Use a [ComboBox](ComboBox.md) or a [ListBox](ListBox.md) to choose one of several things.

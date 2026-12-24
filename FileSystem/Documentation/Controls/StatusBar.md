# StatusBar

`Forms/StatusBar.h`. A line at the bottom of a form, see [Form::SetStatusBar()](../Forms/Form.md#menu-bar-and-status-bar). Its text is at
the left, and panels of a fixed width are at the right. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/sprintf.H"

class StatusForm : public Form {
public:
	StatusForm(void)
	{
		this->SetText("StatusBar");
		this->SetClientSize(400, 200);

		this->Status.SetText("Ready");
		this->iLinePanel = this->Status.AddPanel(90);
		this->iModePanel = this->Status.AddPanel(60);
		this->Status.SetPanelText(this->iModePanel, "INS");
		this->SetStatusBar(&this->Status);				//Adds it and places it.

		const Rect rContent = this->ContentRect();		//What is left for the rest.
		this->Text.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->Text.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Text.CursorMoved.Add(this, &StatusForm::OnCursor);
		this->Add(&this->Text);
		this->OnCursor(NULL);
	}

private:
	void OnCursor(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "Line %d", this->Text.CursorPosition().iLine + 1);
		this->Status.SetPanelText(this->iLinePanel, sText);
	}

	TextEditor Text;
	StatusBar Status;
	int iLinePanel;
	int iModePanel;
};

extern "C" int ApplicationMain(void)
{
	StatusForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetText(sText)` | The text at the left. It ends with `...` when it does not fit |
| `AddPanel(iWidth)` | Adds a panel at the right and returns its index. The last one added is the one most to the right. -1 if there are `STATUSBAR_MAX_PANELS` already |
| `SetPanelText(iPanel, sText)`, `PanelText(iPanel)` | The text of a panel |

## Defaults

22 pixels high, `COLOR_FACE`. The form does not own it: make it a member of the form.

## Constants

| Constant | Value | Meaning |
|---|---|---|
| `STATUSBAR_HEIGHT` | 22 | Its height |
| `STATUSBAR_MAX_PANELS` | 6 | The most panels in one status bar |

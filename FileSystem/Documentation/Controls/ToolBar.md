# ToolBar

`Forms/ToolBar.h`. A row of buttons with small pictures, under the menu bar. Everything of [Control](Control.md) also works.

```cpp
MainForm::MainForm(void)
{
	this->SetMainMenu(&this->Menu);
	this->SetStatusBar(&this->Status);

	this->Tools.Add("Open", "Open file (Ctrl+O)", this, &MainForm::OnOpen);
	this->pSaveButton = this->Tools.Add("Save", "Save (Ctrl+S)", this, &MainForm::OnSave);
	this->Tools.AddSeparator();
	this->Tools.Add("Undo", "Undo (Ctrl+Z)", this, &MainForm::OnUndo);
	this->Tools.HintChanged.Add(this, &MainForm::OnHint);
	this->Add(&this->Tools);

	this->pSaveButton->SetEnabled(false);
}

void MainForm::OnResize(void)
{
	Form::OnResize();
	const Rect rContent = this->ContentRect();
	this->Tools.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, TOOLBAR_DEFAULT_HEIGHT);
}

void MainForm::OnHint(Component *pSender)
{
	this->Status.SetText(this->Tools.Hint());
}
```

The pictures are those of `System\Icons`, by their name without `_16.png`. See [icons](../Libraries/Imaging.md).

## Members

| Member | What it does |
|---|---|
| `Add(sIcon, sHint, this, &MainForm::OnSave)` | Adds a button, and returns its `ToolBarButton`. The bar owns it |
| `AddSeparator()` | A line between two groups |
| `Hint()` | What the button under the mouse does, `""` if there is none |
| `pButton->SetEnabled(bEnabled)`, `Enabled()` | A disabled button is pale, and can not be clicked |

| Event | When |
|---|---|
| `Click`, of a button | It was clicked |
| `HintChanged` | The mouse is over another button, or over none |

The bar never gets the focus, so the editor keeps it when a button is clicked. `TOOLBAR_DEFAULT_HEIGHT` is 28 pixels.

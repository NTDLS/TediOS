# Label

`Forms/Label.h`. Text that the user can not change. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class LabelForm : public Form {
public:
	LabelForm(void)
	{
		this->SetText("Label");
		this->SetClientSize(300, 120);

		this->Title.SetText("Two lines\nin one label");		//As large as its text.
		this->Title.SetLocation(16, 12);
		this->Add(&this->Title);

		this->Price.SetAutoSize(false);						//A fixed size, to align the text in it.
		this->Price.SetBounds(16, 60, 268, 20);
		this->Price.SetTextAlign(TEXTALIGN_RIGHT);
		this->Price.SetForeColor(COLOR_ERROR);
		this->Price.SetText("12.50");
		this->Add(&this->Price);
	}

private:
	Label Title;
	Label Price;
};

extern "C" int ApplicationMain(void)
{
	LabelForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `SetText(sText)` | The text. `\n` starts a new line. Long lines are not wrapped |
| `SetAutoSize(bAutoSize)`, `AutoSize()` | `true`, the default: the label is as large as its text. `false`: it keeps its size, and what does not fit is cut off |
| `SetTextAlign(uAlign)`, `TextAlign()` | Where each line is: `TEXTALIGN_LEFT` (the default), `TEXTALIGN_CENTER` or `TEXTALIGN_RIGHT`. Only useful without `AutoSize` |

## Defaults

`LINE_HEIGHT` (16) high and as wide as the text, not a tab stop, the colors of the parent. Every character is `CHAR_WIDTH` (8) wide.

## Notes

- Call `SetAutoSize(false)` before `SetBounds()`: with `AutoSize`, the next change of the text sets the size again.
- A label that is anchored at the right does not move when its text gets longer. Use `SetAutoSize(false)` and `TEXTALIGN_RIGHT`.
- For a label that can be clicked like a link, add a handler to `Click`. It works on every control.

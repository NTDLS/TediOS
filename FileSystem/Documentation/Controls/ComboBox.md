# ComboBox

`Forms/ComboBox.h`. Displays the item that is chosen, and opens a list of them all to choose another. The user can not type a text of their
own in it. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class ComboForm : public Form {
public:
	ComboForm(void)
	{
		this->SetText("ComboBox");
		this->SetClientSize(260, 120);

		this->Color.SetLocation(16, 16);
		this->Color.Add("White", (void *)COLOR_CONTENT);
		this->Color.Add("Blue", (void *)RGB(150, 180, 240));
		this->Color.Add("Green", (void *)RGB(160, 220, 160));
		this->Color.SetSelectedIndex(0);
		this->Color.SelectedIndexChanged.Add(this, &ComboForm::OnColor);
		this->Add(&this->Color);

		this->Sample.SetBounds(16, 56, 228, 48);
		this->Sample.SetBorderStyle(PANELBORDER_LINE);
		this->Sample.SetBackColor(COLOR_CONTENT);
		this->Add(&this->Sample);
	}

private:
	void OnColor(Component *pSender)
	{
		const int iItem = this->Color.SelectedIndex();
		if(iItem >= 0)
		{
			this->Sample.SetBackColor((uint)this->Color.ItemTag(iItem));
		}
	}

	ComboBox Color;
	Panel Sample;
};

extern "C" int ApplicationMain(void)
{
	ComboForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `Add(sText, pTag = NULL, uIcon = ICON_NONE)` | Adds an item at the end, and returns its index. The text is copied |
| `Remove(iIndex)`, `Clear()` | Removes one item, or all |
| `Count()` | How many there are |
| `ItemText(iIndex)` | The text of an item, `""` if there is no such item |
| `ItemTag(iIndex)` | What was given as `pTag` |
| `IndexOf(sText)` | The index of the item with this text, -1 if there is none. Capitals do not matter |
| `SetSelectedIndex(iIndex)`, `SelectedIndex()` | The item that is chosen, -1 for none |
| `SelectedText()` | Its text, `""` for none |
| `Open()`, `CloseList()`, `IsOpen()` | The list |
| `SelectedIndexChanged` | Event: another item was chosen, by the user or by the application |

The icons are the `ICON_*` of [Painter](../Forms/Painter.md#icons).

## Keys and mouse

| Input | What it does |
|---|---|
| A click, F4, Alt+Down | Opens the list |
| Up, Down, Home, End | Chooses without opening it |
| The wheel | Chooses the previous or next one, while the control has the focus |

In the open list:

| Input | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End, a letter | Moves the selection |
| Enter, Tab, a click | Takes the item |
| Escape, F4, Alt+Up, a click somewhere else | Closes the list, and keeps the old choice |

## Defaults

160 x 24 pixels, a tab stop, nothing chosen. The list opens below the control, or above it when there is no room.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `COMBOBOX_MAX_ROWS` | `ComboBox.h` | 8 | The most items that the open list displays at once. It scrolls when there are more |
| `ARROW_WIDTH` | `ComboBox.cpp` | 20 | The width of the part with the arrow |
| `REOPEN_TIME` | `ComboBox.cpp` | 250 | Milliseconds. A click on the control that closed the list does not open it again within this time |

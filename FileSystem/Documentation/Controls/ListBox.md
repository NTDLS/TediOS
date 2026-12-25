# ListBox

`Forms/ListBox.h`. A list of lines to choose one or more from. Each item has a text, and can have an icon, a detail at the right, and a
tag. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/sprintf.H"

class ListForm : public Form {
public:
	ListForm(void)
	{
		this->SetText("ListBox");
		this->SetClientSize(300, 220);

		this->List.SetBounds(12, 12, 276, 160);
		this->List.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->List.SetMultiSelect(true);
		this->List.Add("Games", NULL, ICON_DIRECTORY);
		int iItem = this->List.Add("Readme.txt", NULL, ICON_FILE);
		this->List.SetItemDetail(iItem, "12 KB");
		iItem = this->List.Add("Calc.bxe", NULL, ICON_APPLICATION);
		this->List.SetItemDetail(iItem, "96 KB");
		this->List.SelectedIndexChanged.Add(this, &ListForm::OnSelected);
		this->List.ItemActivated.Add(this, &ListForm::OnOpen);		//A double click, or Enter.
		this->Add(&this->List);

		this->Info.SetLocation(12, 188);
		this->Info.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
		this->Info.SetText("Nothing selected");
		this->Add(&this->Info);
	}

private:
	void OnSelected(Component *pSender)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "%d selected", this->List.SelectedCount());
		this->Info.SetText(sText);
	}

	void OnOpen(Component *pSender)
	{
		MessageBox::Show(this, this->List.SelectedText(), "Open", MB_OK, ICON_INFORMATION);
	}

	ListBox List;
	Label Info;
};

extern "C" int ApplicationMain(void)
{
	ListForm Main;
	return Application::Run(&Main);
}
```

## Items

| Member | What it does |
|---|---|
| `Add(sText, pTag = NULL, uIcon = ICON_NONE)` | Adds an item at the end, and returns its index. The text is copied |
| `Insert(iIndex, sText, pTag = NULL, uIcon = ICON_NONE)` | Adds it before another one |
| `Remove(iIndex)`, `Clear()` | Removes one item, or all. The application frees what the tags point to |
| `Count()` | How many there are |
| `ItemText(iIndex)`, `SetItemText(iIndex, sText)` | The text. `""` if there is no such item |
| `SetItemDetail(iIndex, sDetail)` | A text at the right, like the size of a file. `NULL` for none |
| `SetAlignUnits(bAlign)` | The details are numbers with a unit, like those of `FileSizeText()`: the units get a column of their own, and the numbers end at it. `false` by default |
| `ItemTag(iIndex)`, `SetItemTag(iIndex, pTag)` | Any pointer, for the application |
| `SetItemIcon(iIndex, uIcon)` | `ICON_NONE`, `ICON_DIRECTORY`, `ICON_FILE`, `ICON_APPLICATION`, `ICON_DISK` or `ICON_CD` |
| `IndexOf(sText)` | The index of the item with this text, -1 if there is none. Capitals do not matter |

`LISTITEM` is how the list keeps an item. Applications use the functions above instead.

## Selection

| Member | What it does |
|---|---|
| `SetSelectedIndex(iIndex)` | Selects only this one. -1 for none |
| `SelectedIndex()` | The selected item, or -1. With `SetMultiSelect(true)`: the current item, the one with the focus, which is not always a selected one |
| `SelectedText()` | Its text, `""` for none |
| `SetMultiSelect(bMulti)`, `MultiSelect()` | More than one item can be selected. `false` by default |
| `IsSelected(iIndex)` | Whether this one is selected. Works in both modes |
| `SetItemSelected(iIndex, bSelected)` | Selects or unselects one, the others stay |
| `SelectedCount()` | How many are selected |
| `SelectAll()`, `ClearSelection()` | All or none |

All selected items:

```cpp
for(int iItem = 0; iItem < this->List.Count(); iItem++)
{
	if(this->List.IsSelected(iItem))
	{
		printf("%s\n", this->List.ItemText(iItem));
	}
}
```

## Looks

| Member | What it does |
|---|---|
| `EnsureVisible(iIndex)` | Scrolls so that this item can be seen |
| `SetBorder(bBorder)` | The line around it. `true` by default |
| `RowHeight()` | The height of an item, `UI_ROW_HEIGHT` (18) |
| `DropIndex()` | During `DragOver` and `DragDrop`: the item under the mouse, or -1. See [Drag and drop](../Forms/DragAndDrop.md) |

## Events

| Event | When |
|---|---|
| `SelectedIndexChanged` | The selection or the current item changed, also by the application |
| `ItemActivated` | A double click on an item, or Enter. `SelectedIndex()` is the item |

## Keys and mouse

| Input | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | Moves the selection |
| A letter | The next item that starts with it |
| Enter | Raises `ItemActivated`. If that has no handler, the key goes to the form and its `AcceptButton` |
| The wheel | Scrolls |
| Ctrl+click | Adds or removes an item (multi-select) |
| Shift+click, Shift with the arrows | Selects from the item clicked before (multi-select) |
| Ctrl+Shift+click | The same, and keeps what was selected (multi-select) |
| Ctrl+A | Selects all (multi-select) |
| Ctrl+Space | Adds or removes the current item (multi-select) |

## Defaults

160 x 120 pixels, a border, a tab stop, `COLOR_CONTENT`. A [ScrollBar](ScrollBar.md) is displayed when not all items fit.

## Constants

Private, in `ListBox.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `TEXT_LEFT` | 4 | Pixels between the left edge and the icon, or the text without an icon |
| `ICON_GAP` | 4 | Pixels between the icon and the text |
| `SELECT_ONLY` | 0 | How `Select()` changes the selection: only the new item |
| `SELECT_RANGE` | 1 | From the item clicked before to the new one, nothing else |
| `SELECT_RANGE_ADD` | 2 | That range as well as what was selected |
| `SELECT_TOGGLE` | 3 | Adds or removes the new item |
| `SELECT_CURRENT` | 4 | Only moves the focus, the selection stays |

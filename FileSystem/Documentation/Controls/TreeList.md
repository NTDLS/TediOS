# TreeList

`Forms/TreeList.h`. Rows with columns, like in [ListView](ListView.md), where a row can open to the rows below it, like in [TreeView](TreeView.md). Everything
of [Control](Control.md) works on it.

A row is only filled when the user opens it. So it can be used for something large or without an end, like the values in a debugger, where a pointer can point to an object
with a pointer to the first one.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class FolderForm : public Form {
public:
	FolderForm(void)
	{
		this->SetText("TreeList");
		this->SetClientSize(360, 200);

		this->List.SetBounds(8, 8, 344, 184);
		this->List.AddColumn("Name", 0);		//0 gets the room that the others leave.
		this->List.AddColumn("Attributes", 100);
		this->List.RowToggled.Add(this, &FolderForm::OnToggled);
		this->Add(&this->List);

		const int iRow = this->List.InsertRow(0, 0, NULL);
		this->List.SetCell(iRow, 0, "Fruit");
		this->List.SetExpandable(iRow, true);
	}

private:
	void OnToggled(Component *pSender)
	{
		const int iRow = this->List.ToggledRow();
		if(this->List.IsExpanded(iRow))
		{
			const int iChild = this->List.InsertRow(iRow + 1, this->List.RowLevel(iRow) + 1, NULL);
			this->List.SetCell(iChild, 0, "Apple");
			this->List.SetCell(iChild, 1, "Red");
		}
	}

	TreeList List;
};

extern "C" int ApplicationMain(void)
{
	FolderForm Main;
	return Application::Run(&Main);
}
```

## Members

The rows are counted from 0, in the order in which they are displayed. A row belongs to the closest one above it with a smaller level.

| Member | What it does |
|---|---|
| `AddColumn(sText, iWidth)` | At most `TREELIST_MAX_COLUMNS` (6). The user can drag their borders |
| `InsertRow(iBefore, iLevel, pTag)` | Returns its index. `RowCount()` puts it at the end. Level 0 is the outermost |
| `RemoveRows(iFrom, iCount)`, `Clear()` | The tags are for the application to free |
| `RowCount()`, `RowTag(iRow)`, `RowLevel(iRow)` | |
| `SetCell(iRow, iColumn, sText)`, `Cell(iRow, iColumn)` | Text of any length. What does not fit ends in `...` |
| `SetExpandable(iRow, bExpandable)` | It has a `+` |
| `Expand(iRow)`, `Collapse(iRow)`, `IsExpanded(iRow)` | The first two raise `RowToggled` |
| `RowsBelow(iRow)` | How many rows are displayed below it, because it is open |
| `SetMarked(iRow, iColumn)` | The text of this column has the color of errors, for something that has changed. -1 for none |
| `SetSelectedRow(iRow)`, `SelectedRow()` | -1 for none |
| `SetTopRow(iRow)`, `TopRow()`, `EnsureVisible(iRow)` | Scrolls |
| `SetEditable(iColumn, bEditable)` | The user can type in this column |
| `Edit(iRow, iColumn)` | Displays the box to type in |
| `Editor()` | The box as an `EditTarget`, for the items *Cut*, *Copy* and *Paste* of a menu. `NULL` when nothing is edited |

| Event | When |
|---|---|
| `RowToggled` | `ToggledRow()` was opened or closed. When it was opened, insert its rows. When it was closed, they are removed after the event |
| `SelectedRowChanged` | Another row was selected |
| `RowActivated` | A double click or Enter, where nothing can be edited |
| `CellEdited` | The user has typed `EditedText()` for `EditedRow()` and `EditedColumn()`. The cell stays as it is, unless the application changes it |

| Key | What it does |
|---|---|
| Right, Left | Opens and closes a row, or goes to the first row below it and to the one that it belongs to |
| F2, a letter, or a double click | Edits. Enter takes the text, Escape does not |

*Variables* and *Watch* of [Visual Dev](../Guide/VisualDev.md#debugging) are made with it, see `Source\Apps\VisualDev\IDE\Source\ValueList.cpp`.

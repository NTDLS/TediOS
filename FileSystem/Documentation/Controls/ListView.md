# ListView

`Forms/ListView.h`. A list with columns. Everything of [Control](Control.md) works on it. For more columns or
many rows there is [DataGrid](DataGrid.md), and for rows that open to others [TreeList](TreeList.md).

## Example

```cpp
#include "../../../Common/Forms/Forms.h"

class FruitForm : public Form {
public:
	FruitForm(void)
	{
		this->SetText("ListView");
		this->SetClientSize(300, 160);

		this->List.SetBounds(8, 8, 284, 144);
		this->List.AddColumn("Fruit", 0);			//0 gets the room that the others leave.
		this->List.AddColumn("Pieces", 80, true);	//Numbers are at the right.
		this->List.SetRowCount(2);
		this->List.SetCell(0, 0, "Apple");
		this->List.SetCell(0, 1, "12");
		this->List.SetCell(1, 0, "Pear");
		this->List.SetCell(1, 1, "7");
		this->List.RowActivated.Add(this, &FruitForm::OnRow);
		this->Add(&this->List);
	}

private:
	void OnRow(Component *pSender)
	{
		MessageBox::Show(this, this->List.Cell(this->List.SelectedRow(), 0), "You like");
	}

	ListView List;
};

extern "C" int ApplicationMain(void)
{
	FruitForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `AddColumn(sText, iWidth, bRight = false)` | Returns its index. At most `LISTVIEW_MAX_COLUMNS` (10) |
| `SetRowCount(iRows)`, `RowCount()` | New rows are empty |
| `SetCell(iRow, iColumn, sText)`, `Cell(iRow, iColumn)` | The same text again draws nothing |
| `SetColumnWidth(iColumn, iWidth)`, `ColumnWidth(iColumn)` | The user changes it by dragging the line in the head |
| `SetColumnUnits(iColumn)` | For a column at the right with numbers like `12 KB`: the units get a column of their own |
| `SetRowIcon(iRow, uIcon)` | An `ICON_*` before the first cell |
| `SetRowTag(iRow, uTag)`, `RowTag(iRow)` | A number of the application for each row, like an id |
| `SetCheckBoxes(bCheckBoxes)` | Each row starts with a check box |
| `SetRowChecked(iRow, bChecked)`, `RowChecked(iRow)` | The check box of a row. Raises no event |
| `SetSelectedRow(iRow)`, `SelectedRow()` | -1 for none |
| `SetMultiSelect(bMulti)` | More than one row can be selected, like in a [ListBox](ListBox.md). `SelectedRow()` is then the current row |
| `IsSelected(iRow)`, `SelectedCount()`, `SelectAll()` | |
| `SetRowSelected(iRow, bSelected)`, `SetCurrentRow(iRow)` | With more than one, for rows that were sorted again. Raise no event |
| `DropRow()` | During `DragOver` and `DragDrop`: the row under the mouse, or -1. See [Drag and drop](../Forms/DragAndDrop.md) |
| `SelectTag(uTag)` | Selects the row with this tag, for rows that were sorted again. Does not scroll |
| `EnsureVisible(iRow)` | Scrolls to it |
| `SetSort(iColumn, bDown)`, `SortColumn()`, `SortDown()` | The arrow in the head. The application sorts the rows |

| Event | When |
|---|---|
| `SelectedRowChanged` | The selection or the current row changed |
| `RowActivated` | A double click on a row, or Enter |
| `RowCheckChanged` | The user clicked the check box of `SelectedRow()`, or pressed Space |
| `SortClicked` | A click on the head of a column: sort by `SortColumn()` and `SortDown()` |
| `ColumnResized` | The user dragged a line in the head, and released it |

A letter selects the next row that starts with it.

`Source\Apps\TaskMan` displays a list that changes every second, `Source\Apps\Startup` one with check boxes, and `Source\Apps\Explore` one with icons and more than one selected row.

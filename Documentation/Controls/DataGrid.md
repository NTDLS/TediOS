# DataGrid

`Forms/DataGrid.h`. Rows and columns of data, like what a query of a database gives. It scrolls in both directions, has no limit on columns,
and the user can drag the lines in its head to make a column wider. Everything of [Control](Control.md) works on it.

The grid keeps no data. It asks a `GridSource` for the cells that it displays, so a grid with a million rows costs nothing. For a short list
where the application sets each cell, [ListView](ListView.md) is less work.

## Example

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/sprintf.H"

class Squares : public GridSource {
public:
	virtual int RowCount(void) { return 100000; }
	virtual int ColumnCount(void) { return 2; }
	virtual const char *ColumnName(int iColumn) { return iColumn ? "Square" : "Number"; }
	virtual const char *CellText(int iRow, int iColumn)
	{
		snprintf(this->sText, sizeof(this->sText), "%d", iColumn ? (iRow % 1000) * (iRow % 1000) : iRow);
		return this->sText;
	}
	virtual bool IsRight(int iColumn) { return true; }

private:
	char sText[16];
};

class GridForm : public Form {
public:
	GridForm(void)
	{
		this->SetText("DataGrid");
		this->SetClientSize(360, 240);
		this->Grid.SetBounds(8, 8, 344, 224);
		this->Grid.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Grid.SetSource(&this->Numbers);
		this->Add(&this->Grid);
	}

private:
	Squares Numbers;
	DataGrid Grid;
};

extern "C" int ApplicationMain(void)
{
	Application::SetExitOnCtrlC(false);		//Ctrl+C copies.
	GridForm Main;
	return Application::Run(&Main);
}
```

## GridSource

| Function | What it gives |
|---|---|
| `RowCount()`, `ColumnCount()` | How many there are. The grid asks once, in `SetSource()` |
| `ColumnName(iColumn)` | The text in the head |
| `CellText(iRow, iColumn)` | The text of a cell. It only has to stay until the next call. Never `NULL` |
| `IsRight(iColumn)` | `true` for a column with numbers, which are at the right. `false` by default |
| `IsGray(iRow, iColumn)` | `true` for something that is not a value, like NULL. `false` by default |

## Members

| Member | What it does |
|---|---|
| `SetSource(pSource)`, `Source()` | Displays it, from the top. Call it again when the data has changed, and with `NULL` before the source is deleted: the grid does not own it |
| `SetFirstNumber(iNumber)` | The number of the first row, in the gray column at the left. For a part of something longer. 1 after `SetSource()` |
| `SelectCell(iRow, iColumn)`, `SelectedRow()`, `SelectedColumn()` | The selected cell, -1 for none. Scrolls to it |
| `CopyCell()`, `CopyRow()` | To the clipboard of [TextEditor](TextEditor.md). A row has tabs between its cells |
| `SetSort(iColumn, bDown)`, `SortColumn()`, `SortDown()` | The arrow in the head. The application sorts the rows. -1 for none, also after `SetSource()` |

| Event | When |
|---|---|
| `SelectedCellChanged` | Another cell was selected |
| `CellActivated` | A double click on a cell, or Enter |
| `SortClicked` | A click on the head of a column: sort by `SortColumn()` and `SortDown()` |

A column starts as wide as its first and last 1000 rows need, up to 320 pixels. A longer text ends with "...", and line breaks look like spaces.

## Keys and mouse

| Input | What it does |
|---|---|
| The arrows, Page Up, Page Down | Another cell |
| Home, End | The first and the last column |
| Ctrl with an arrow, Home or End | All the way |
| Ctrl+C | Copies the cell |
| Enter, a double click | `CellActivated` |
| Dragging a line in the head | The width of the column at its left |
| The wheel, with Shift | Scrolls, to the side |

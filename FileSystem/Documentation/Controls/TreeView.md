# TreeView and TreeNode

`Forms/TreeView.h`. Items in a tree, which open and close to display the items below them. The tree owns its nodes: they are made with
`Add()` and never with `new`. Everything of [Control](Control.md) works on the `TreeView`.

## Example

Directories that are only read when they are opened:

```cpp
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/STDLib.H"

class TreeForm : public Form {
public:
	TreeForm(void)
	{
		this->SetText("TreeView");
		this->SetClientSize(300, 300);

		this->Tree.SetBounds(12, 12, 276, 250);
		this->Tree.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Tree.BeforeExpand.Add(this, &TreeForm::OnExpand);
		this->Tree.AfterSelect.Add(this, &TreeForm::OnSelect);
		this->Add(&this->Tree);

		this->Path.SetLocation(12, 272);
		this->Path.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
		this->Add(&this->Path);

		TreeNode *pDisk = this->Tree.Add("C:", NULL, ICON_DISK);
		pDisk->SetHasChildren(true);		//Displays the "+", OnExpand() fills it.
		this->Tree.SetSelectedNode(pDisk);
	}

private:
	//The path of a node, from the texts of its parents.
	void GetPath(TreeNode *pNode, char *sPath)
	{
		if(pNode->Parent())
		{
			this->GetPath(pNode->Parent(), sPath);
			strcat(sPath, "\\");
		}
		else{
			*sPath = 0;
		}
		strcat(sPath, pNode->Text());
	}

	void OnExpand(Component *pSender)
	{
		TreeNode *pNode = this->Tree.ExpandingNode();
		if(pNode->FirstChild())
		{
			return;		//It was read before.
		}
		char sDirectory[APPLICATION_MAX_PATH];
		this->GetPath(pNode, sDirectory);
		strcat(sDirectory, "\\");

		SYSFILEINFO Info[16];
		uint uPosition = 0;
		uint uCount;
		while((uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Info, 16)) != 0 && uCount != FILE_ERROR)
		{
			for(uint uFile = 0; uFile < uCount; uFile++)
			{
				if(Info[uFile].uAttributes & FILEATTRIB_DIRECTORY)
				{
					pNode->Add(Info[uFile].sName, NULL, ICON_DIRECTORY)->SetHasChildren(true);
				}
			}
		}
		if(!pNode->FirstChild())
		{
			pNode->SetHasChildren(false);	//No directories in it: the "+" goes away.
		}
	}

	void OnSelect(Component *pSender)
	{
		char sPath[APPLICATION_MAX_PATH] = "";
		if(this->Tree.SelectedNode())
		{
			this->GetPath(this->Tree.SelectedNode(), sPath);
		}
		this->Path.SetText(sPath);
	}

	TreeView Tree;
	Label Path;
};

extern "C" int ApplicationMain(void)
{
	TreeForm Main;
	return Application::Run(&Main);
}
```

## TreeNode

| Member | What it does |
|---|---|
| `Add(sText, pTag = NULL, uIcon = ICON_NONE)` | Adds a child at the end, and returns it |
| `Insert(pBefore, sText, pTag = NULL, uIcon = ICON_NONE)` | The same, but before that child. `NULL` for the end |
| `Remove(pChild)`, `Clear()` | Deletes one child, or all, with everything below them |
| `SetText(sText)`, `Text()` | The text |
| `SetTag(pTag)`, `Tag()` | Any pointer, for the application |
| `SetIcon(uIcon)` | An `ICON_*` of [Painter](../Forms/Painter.md#icons) |
| `SetHasChildren(bHas)` | Displays the `+` before there are children. They are then added in `BeforeExpand` |
| `HasChildren()` | It has children, or `SetHasChildren(true)` says so |
| `Parent()` | The node that it is in, `NULL` at the top |
| `FirstChild()`, `Next()` | Walks over the children: `for(TreeNode *p = pNode->FirstChild(); p; p = p->Next())` |
| `Level()` | How deep it is, 0 at the top |
| `Selected()` | It is selected. Works in both modes |
| `Expanded()`, `Expand()`, `Collapse()`, `Toggle()` | Opens and closes it |

## TreeView

| Member | What it does |
|---|---|
| `Add(sText, pTag = NULL, uIcon = ICON_NONE)` | Adds a node at the top level, and returns it |
| `Insert(pBefore, sText, pTag = NULL, uIcon = ICON_NONE)` | The same, but before that node. `NULL` for the end |
| `Remove(pNode)` | Deletes a node, also one at the top, with everything below it |
| `Clear()` | Deletes every node |
| `FirstNode()` | The first node at the top, `NULL` if there is none |
| `SetSelectedNode(pNode)`, `SelectedNode()` | Selects only this one, and opens its parents. `NULL` for none |
| `EnsureVisible(pNode)` | Scrolls so that it can be seen |
| `ExpandingNode()` | During `BeforeExpand`: the node that opens |
| `DropNode()` | During `DragOver` and `DragDrop`: the node under the mouse, or `NULL` |
| `SetMultiSelect(bMulti)`, `MultiSelect()` | More than one node can be selected. `SelectedNode()` is then the current node |
| `SetNodeSelected(pNode, bSelected)` | Selects or unselects one, the others stay |
| `SelectedCount()` | How many are selected |
| `NextSelected(pAfter)` | The next selected node in the order of the tree, the first one after `NULL` |
| `SelectAll()`, `ClearSelection()` | All rows that are displayed, or none |

```cpp
for(TreeNode *pNode = this->Tree.NextSelected(NULL); pNode; pNode = this->Tree.NextSelected(pNode))
{
	printf("%s\n", pNode->Text());
}
```

## Events

| Event | When |
|---|---|
| `AfterSelect` | `SelectedNode()` or the selection changed |
| `BeforeExpand` | `ExpandingNode()` opens: the time to add its children |
| `NodeActivated` | Enter, or a double click on a node |

## Keys and mouse

| Input | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | Moves the selection |
| Right | Opens the node, or goes to its first child when it is open |
| Left | Closes the node, or goes to its parent when it is closed |
| Enter | Raises `NodeActivated`. If that has no handler, the key goes to the form |
| A click on the `+` or `-` | Opens or closes it |
| A double click on a node | Raises `NodeActivated`. If that has no handler, it opens or closes the node |
| The wheel | Scrolls |
| Ctrl+click, Shift+click, Shift with the arrows, Ctrl+A, Ctrl+Space | As in a [ListBox](ListBox.md), with `SetMultiSelect(true)` |

Closing a node unselects the nodes in it.

## Defaults

200 x 200 pixels, a tab stop, `COLOR_CONTENT`, rows of `UI_ROW_HEIGHT` (18).

## Constants

Private, in `TreeView.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `INDENT` | 16 | How far each level is to the right of the one above it |
| `GLYPH_WIDTH` | 16 | The room for the `+` or `-` |
| `ICON_GAP` | 4 | Pixels between the icon and the text |
| `TREESELECT_*` | | How `Select()` changes the selection, the same as the `SELECT_*` of [ListBox](ListBox.md#constants) |

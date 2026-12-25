////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TREEVIEW_H_
#define _FORMS_TREEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TreeView: items in a tree, which open and close to display the items below them. The tree owns its nodes.

            TreeNode *pDisk = this->Tree.Add("C:", NULL, ICON_DISK);
            pDisk->Add("Apps", NULL, ICON_DIRECTORY);
            pDisk->Expand();
            this->Tree.AfterSelect.Add(this, &MainForm::OnSelect);	//SelectedNode() changed.

    Children can be added when a node is opened: SetHasChildren(true) displays the "+" before there are any, and
        BeforeExpand tells which node is opening (ExpandingNode()).
    The arrow keys move the selection, Right and Left open and close, Enter or a double click raises NodeActivated.

    With SetMultiSelect(true) more than one node can be selected, like the items of a ListBox: Ctrl+click adds or
        removes a node, Shift+click and Shift with the arrows select the rows from the node clicked before, Ctrl+A
        selects all rows that are displayed and Ctrl+Space adds or removes the current node. SelectedNode() is then the
        current node. Closing a node unselects the nodes in it.

            for(TreeNode *pNode = this->Tree.NextSelected(NULL); pNode; pNode = this->Tree.NextSelected(pNode))
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TreeView;

class TreeNode {
public:
	TreeNode *Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);	//At the end of the children.
	TreeNode *Insert(TreeNode *pBefore, const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);	//Before this child, NULL for the end.
	void Remove(TreeNode *pChild);		//And deletes it, with its children.
	void Clear(void);					//All children.

	void SetText(const char *sText);
	const char *Text(void) { return this->sText ? this->sText : ""; }
	void SetTag(void *pTag) { this->pTag = pTag; }
	void *Tag(void) { return this->pTag; }
	void SetIcon(uint uIcon);
	void SetHasChildren(bool bHas);		//Displays the "+" before children are added.

	TreeNode *Parent(void);				//NULL at the top.
	TreeNode *FirstChild(void) { return this->pFirstChild; }
	TreeNode *Next(void) { return this->pNext; }	//The next one with the same parent.
	bool HasChildren(void) { return this->pFirstChild || this->bHasChildren; }
	int Level(void);					//0 at the top.

	bool Selected(void);				//Also with MultiSelect().
	bool Expanded(void) { return this->bExpanded; }
	void Expand(void);
	void Collapse(void);
	void Toggle(void) { this->bExpanded ? this->Collapse() : this->Expand(); }

private:
	friend class TreeView;

	TreeNode(TreeView *pTree, TreeNode *pParent, const char *sText, void *pTag, uint uIcon);
	~TreeNode(void);

	TreeView *pTree;
	TreeNode *pParent;
	TreeNode *pFirstChild;
	TreeNode *pLastChild;
	TreeNode *pNext;
	TreeNode *pPrevious;
	char *sText;
	void *pTag;
	uint uIcon;
	bool bExpanded;
	bool bHasChildren;
	bool bSelected;						//With MultiSelect().
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TreeView : public Control {
public:
	TreeView(void);
	virtual ~TreeView(void);

	TreeNode *Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);	//At the top.
	TreeNode *Insert(TreeNode *pBefore, const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);
	void Remove(TreeNode *pNode);			//Also at the top.
	void Clear(void);
	TreeNode *FirstNode(void) { return this->Root.FirstChild(); }

	void SetSelectedNode(TreeNode *pNode);	//Opens its parents, selects only it. NULL for none.
	TreeNode *SelectedNode(void) { return this->pSelected; }	//With MultiSelect(): the current node.

	void SetMultiSelect(bool bMulti);
	bool MultiSelect(void) { return this->bMultiSelect; }
	void SetNodeSelected(TreeNode *pNode, bool bSelected);
	int SelectedCount(void);
	TreeNode *NextSelected(TreeNode *pAfter);	//In the order of the tree, the first one after NULL.
	void SelectAll(void);						//The rows that are displayed.
	void ClearSelection(void);
	TreeNode *ExpandingNode(void) { return this->pExpanding; }	//During BeforeExpand.
	void EnsureVisible(TreeNode *pNode);
	TreeNode *DropNode(void) { return this->pDropNode; }	//During DragOver and DragDrop: the node under the mouse.

	EventHandler AfterSelect;		//SelectedNode() or the selection changed.
	EventHandler BeforeExpand;		//ExpandingNode() opens: the time to add its children.
	EventHandler NodeActivated;		//Enter, or a double click on a node.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnDoubleClick(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);
	virtual void OnDragOver(int iX, int iY);
	virtual void OnDragLeave(void);

private:
	friend class TreeNode;

	void Changed(void);					//Nodes were added, removed, opened or closed.
	void Forget(TreeNode *pNode);		//It is deleted: it can not be selected.
	void Layout(void);
	Rect Inside(void);
	int VisibleRows(void);
	int RowCount(void);					//Of the nodes that can be seen when scrolled to.
	TreeNode *NodeAtRow(int iRow);
	int RowOf(TreeNode *pNode);			//-1 if it is in a closed node.
	static TreeNode *NextShown(TreeNode *pNode);	//The next row, NULL after the last.
	static TreeNode *NextInTree(TreeNode *pNode);	//Also in closed nodes.
	void Select(TreeNode *pNode, int iHow);			//TREESELECT_*: makes it the current node.
	void SetAll(bool bSelected, TreeNode *pFrom, TreeNode *pTo);	//The rows from one to the other, or all nodes.
	void OnScroll(Component *pSender);

	TreeNode Root;						//Not displayed, its children are at the top.
	TreeNode *pSelected;
	TreeNode *pExpanding;
	TreeNode *pDropNode;
	bool bMultiSelect;
	TreeNode *pAnchor;					//Where Shift selects from: the node clicked before.
	bool bClickPending;					//A selected node was pressed: on release only it is selected, if not dragged.
	bool bClickDeselects;				//When Ctrl was down with it.
	int iTop;							//The first row that is displayed.
	ScrollBar Bar;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TREEVIEW_CPP_
#define _FORMS_TREEVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TreeView and TreeNode, see TreeView.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "TreeView.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INDENT			16		//For each level.
#define GLYPH_WIDTH		16		//The "+" or "-".
#define ICON_GAP		4

#define TREESELECT_ONLY			0		//Only this node.
#define TREESELECT_RANGE		1		//The rows from the anchor to this node, and nothing else.
#define TREESELECT_RANGE_ADD	2		//The rows from the anchor to this node, and the others stay.
#define TREESELECT_TOGGLE		3		//This node is added or removed.
#define TREESELECT_CURRENT		4		//It only becomes the current node.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TreeNode::TreeNode(TreeView *pTree, TreeNode *pParent, const char *sText, void *pTag, uint uIcon)
{
	this->pTree = pTree;
	this->pParent = pParent;
	this->pFirstChild = NULL;
	this->pLastChild = NULL;
	this->pNext = NULL;
	this->pPrevious = NULL;
	this->sText = NULL;
	this->pTag = pTag;
	this->uIcon = uIcon;
	this->bExpanded = (pParent == NULL); //The root.
	this->bHasChildren = false;
	this->bSelected = false;
	this->SetText(sText);
}

TreeNode::~TreeNode(void)
{
	while(this->pFirstChild)
	{
		TreeNode *pChild = this->pFirstChild;
		this->pFirstChild = pChild->pNext;
		if(this->pTree)
		{
			this->pTree->Forget(pChild);
		}
		delete pChild;
	}
	free(this->sText);
}

TreeNode *TreeNode::Add(const char *sText, void *pTag, uint uIcon)
{
	return this->Insert(NULL, sText, pTag, uIcon);
}

TreeNode *TreeNode::Insert(TreeNode *pBefore, const char *sText, void *pTag, uint uIcon)
{
	pBefore = (pBefore && pBefore->pParent == this) ? pBefore : NULL;
	TreeNode *pChild = new TreeNode(this->pTree, this, sText, pTag, uIcon);
	pChild->pNext = pBefore;
	pChild->pPrevious = pBefore ? pBefore->pPrevious : this->pLastChild;
	if(pChild->pPrevious)
	{
		pChild->pPrevious->pNext = pChild;
	}
	else{
		this->pFirstChild = pChild;
	}
	if(pBefore)
	{
		pBefore->pPrevious = pChild;
	}
	else{
		this->pLastChild = pChild;
	}
	if(this->bExpanded)
	{
		this->pTree->Changed();
	}
	else{
		this->pTree->Invalidate(); //The "+".
	}
	return pChild;
}

void TreeNode::Remove(TreeNode *pChild)
{
	if(!pChild || pChild->pParent != this)
	{
		return;
	}
	if(pChild->pPrevious)
	{
		pChild->pPrevious->pNext = pChild->pNext;
	}
	else{
		this->pFirstChild = pChild->pNext;
	}
	if(pChild->pNext)
	{
		pChild->pNext->pPrevious = pChild->pPrevious;
	}
	else{
		this->pLastChild = pChild->pPrevious;
	}
	this->pTree->Forget(pChild);
	delete pChild;
	this->pTree->Changed();
}

void TreeNode::Clear(void)
{
	while(this->pFirstChild)
	{
		this->Remove(this->pFirstChild);
	}
}

void TreeNode::SetText(const char *sText)
{
	sText = sText ? sText : "";
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
		free(this->sText);
		this->sText = sCopy;
	}
	if(this->pTree)
	{
		this->pTree->Invalidate();
	}
}

void TreeNode::SetIcon(uint uIcon)
{
	this->uIcon = uIcon;
	this->pTree->Invalidate();
}

void TreeNode::SetHasChildren(bool bHas)
{
	this->bHasChildren = bHas;
	this->pTree->Invalidate();
}

bool TreeNode::Selected(void)
{
	return this->pTree->bMultiSelect ? this->bSelected : (this->pTree->pSelected == this);
}

TreeNode *TreeNode::Parent(void)
{
	return (this->pParent && this->pParent->pParent) ? this->pParent : NULL;
}

int TreeNode::Level(void)
{
	int iLevel = 0;
	for(TreeNode *pNode = this->pParent; pNode && pNode->pParent; pNode = pNode->pParent)
	{
		iLevel++;
	}
	return iLevel;
}

void TreeNode::Expand(void)
{
	if(this->bExpanded)
	{
		return;
	}
	TreeNode *pOld = this->pTree->pExpanding;
	this->pTree->pExpanding = this;
	this->pTree->BeforeExpand.Raise(this->pTree);
	this->pTree->pExpanding = pOld;
	this->bExpanded = true;
	this->pTree->Changed();
}

void TreeNode::Collapse(void)
{
	if(!this->bExpanded || !this->pParent)
	{
		return;
	}
	this->bExpanded = false;
	TreeView *pTree = this->pTree;
	//The nodes in it can not be selected now.
	bool bUnselected = false;
	if(pTree->bMultiSelect)
	{
		for(TreeNode *pNode = TreeView::NextInTree(this); pNode && pNode != this; pNode = TreeView::NextInTree(pNode))
		{
			bool bInside = false;
			for(TreeNode *pParent = pNode->pParent; pParent && !bInside; pParent = pParent->pParent)
			{
				bInside = (pParent == this);
			}
			if(!bInside)
			{
				break;
			}
			bUnselected = bUnselected || pNode->bSelected;
			pNode->bSelected = false;
		}
	}
	for(TreeNode *pNode = pTree->pAnchor; pNode; pNode = pNode->pParent)
	{
		if(pNode->pParent == this)
		{
			pTree->pAnchor = this;
			break;
		}
	}
	//The current node moves up, out of the closed part, and this one is selected instead.
	for(TreeNode *pNode = pTree->pSelected; pNode; pNode = pNode->pParent)
	{
		if(pNode->pParent == this)
		{
			if(!pTree->bMultiSelect)
			{
				pTree->Select(this, TREESELECT_ONLY);
				break;
			}
			pTree->pSelected = this;
			this->bSelected = true;
			bUnselected = true;
			break;
		}
	}
	if(bUnselected)
	{
		pTree->Invalidate();
		pTree->AfterSelect.Raise(pTree);
	}
	pTree->Changed();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TreeView::TreeView(void)
	: Root(this, NULL, "", NULL, ICON_NONE)
{
	this->pSelected = NULL;
	this->pExpanding = NULL;
	this->pDropNode = NULL;
	this->bMultiSelect = false;
	this->pAnchor = NULL;
	this->bClickPending = false;
	this->bClickDeselects = false;
	this->iTop = 0;
	this->iWidth = 200;
	this->iHeight = 200;
	this->SetTabStop(true);
	this->SetBackColor(COLOR_CONTENT);
	this->Bar.Scroll.Add(this, &TreeView::OnScroll);
	this->Bar.SetVisible(false);
	Control::Add(&this->Bar);
}

TreeView::~TreeView(void)
{
	this->pSelected = NULL;
}

TreeNode *TreeView::Add(const char *sText, void *pTag, uint uIcon)
{
	return this->Root.Add(sText, pTag, uIcon);
}

TreeNode *TreeView::Insert(TreeNode *pBefore, const char *sText, void *pTag, uint uIcon)
{
	return this->Root.Insert(pBefore, sText, pTag, uIcon);
}

void TreeView::Remove(TreeNode *pNode)
{
	if(pNode && pNode->pParent)
	{
		pNode->pParent->Remove(pNode);
	}
}

void TreeView::Clear(void)
{
	this->Root.Clear();
	this->iTop = 0;
	this->Changed();
}

void TreeView::Forget(TreeNode *pNode)
{
	for(TreeNode *pParent = this->pAnchor; pParent; pParent = pParent->pParent)
	{
		if(pParent == pNode)
		{
			this->pAnchor = NULL;
			break;
		}
	}
	for(TreeNode *pParent = this->pDropNode; pParent; pParent = pParent->pParent)
	{
		if(pParent == pNode)
		{
			this->pDropNode = NULL;
			break;
		}
	}
	for(TreeNode *pParent = this->pSelected; pParent; pParent = pParent->pParent)
	{
		if(pParent == pNode)
		{
			this->pSelected = NULL;
			this->AfterSelect.Raise(this);
			break;
		}
	}
}

void TreeView::SetSelectedNode(TreeNode *pNode)
{
	for(TreeNode *pParent = pNode ? pNode->pParent : NULL; pParent; pParent = pParent->pParent)
	{
		pParent->Expand();
	}
	this->Select(pNode, TREESELECT_ONLY);
}

void TreeView::Select(TreeNode *pNode, int iHow)
{
	bool bChanged = (pNode != this->pSelected);
	this->pSelected = pNode;
	if(!this->bMultiSelect)
	{
		this->pAnchor = pNode;
	}
	else if(iHow == TREESELECT_TOGGLE)
	{
		if(pNode)
		{
			pNode->bSelected = !pNode->bSelected;
			bChanged = true;
		}
		this->pAnchor = pNode;
	}
	else if(iHow != TREESELECT_CURRENT)
	{
		if(iHow == TREESELECT_ONLY || !this->pAnchor || this->RowOf(this->pAnchor) < 0)
		{
			this->pAnchor = pNode;
		}
		//What is selected after it, to see if it changed.
		int iBefore = 0;
		for(TreeNode *pItem = this->Root.pFirstChild; pItem; pItem = NextInTree(pItem))
		{
			iBefore += pItem->bSelected ? 1 : 0;
		}
		if(iHow != TREESELECT_RANGE_ADD)
		{
			this->SetAll(false, NULL, NULL);
		}
		if(pNode)
		{
			this->SetAll(true, this->pAnchor, pNode);
		}
		int iAfter = 0;
		for(TreeNode *pItem = this->Root.pFirstChild; pItem; pItem = NextInTree(pItem))
		{
			iAfter += pItem->bSelected ? 1 : 0;
		}
		bChanged = bChanged || iBefore != iAfter || iHow == TREESELECT_RANGE; //A range can move: draw it again.
	}
	if(bChanged)
	{
		this->EnsureVisible(pNode);
		this->Invalidate();
		this->AfterSelect.Raise(this);
	}
}

void TreeView::SetAll(bool bSelected, TreeNode *pFrom, TreeNode *pTo)
{
	if(!pFrom)
	{
		for(TreeNode *pNode = this->Root.pFirstChild; pNode; pNode = NextInTree(pNode))
		{
			pNode->bSelected = bSelected;
		}
		return;
	}
	if(this->RowOf(pFrom) > this->RowOf(pTo))
	{
		TreeNode *pSwap = pFrom;
		pFrom = pTo;
		pTo = pSwap;
	}
	for(TreeNode *pNode = pFrom; pNode; pNode = NextShown(pNode))
	{
		pNode->bSelected = bSelected;
		if(pNode == pTo)
		{
			break;
		}
	}
}

void TreeView::SetMultiSelect(bool bMulti)
{
	this->bMultiSelect = bMulti;
	this->SetAll(false, NULL, NULL);
	if(this->pSelected)
	{
		this->pSelected->bSelected = true;
	}
	this->pAnchor = this->pSelected;
	this->Invalidate();
}

void TreeView::SetNodeSelected(TreeNode *pNode, bool bSelected)
{
	if(!pNode)
	{
		return;
	}
	if(!this->bMultiSelect)
	{
		if(bSelected || pNode == this->pSelected)
		{
			this->SetSelectedNode(bSelected ? pNode : NULL);
		}
		return;
	}
	if(pNode->bSelected == bSelected)
	{
		return;
	}
	pNode->bSelected = bSelected;
	this->Invalidate();
	this->AfterSelect.Raise(this);
}

int TreeView::SelectedCount(void)
{
	int iCount = 0;
	for(TreeNode *pNode = this->NextSelected(NULL); pNode; pNode = this->NextSelected(pNode))
	{
		iCount++;
	}
	return iCount;
}

TreeNode *TreeView::NextSelected(TreeNode *pAfter)
{
	if(!this->bMultiSelect)
	{
		return pAfter ? NULL : this->pSelected;
	}
	for(TreeNode *pNode = pAfter ? NextInTree(pAfter) : this->Root.pFirstChild; pNode; pNode = NextInTree(pNode))
	{
		if(pNode->bSelected)
		{
			return pNode;
		}
	}
	return NULL;
}

void TreeView::SelectAll(void)
{
	if(!this->bMultiSelect || !this->Root.pFirstChild)
	{
		return;
	}
	this->SetAll(true, this->Root.pFirstChild, this->NodeAtRow(this->RowCount() - 1));
	if(!this->pSelected)
	{
		this->pSelected = this->Root.pFirstChild;
	}
	this->Invalidate();
	this->AfterSelect.Raise(this);
}

void TreeView::ClearSelection(void)
{
	if(!this->bMultiSelect)
	{
		this->SetSelectedNode(NULL);
		return;
	}
	if(this->SelectedCount() == 0)
	{
		return;
	}
	this->SetAll(false, NULL, NULL);
	this->Invalidate();
	this->AfterSelect.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TreeNode *TreeView::NextInTree(TreeNode *pNode)
{
	if(pNode->pFirstChild)
	{
		return pNode->pFirstChild;
	}
	for(; pNode && pNode->pParent; pNode = pNode->pParent)
	{
		if(pNode->pNext)
		{
			return pNode->pNext;
		}
	}
	return NULL;
}

TreeNode *TreeView::NextShown(TreeNode *pNode)
{
	if(pNode->bExpanded && pNode->pFirstChild)
	{
		return pNode->pFirstChild;
	}
	for(; pNode && pNode->pParent; pNode = pNode->pParent)
	{
		if(pNode->pNext)
		{
			return pNode->pNext;
		}
	}
	return NULL;
}

int TreeView::RowCount(void)
{
	int iCount = 0;
	for(TreeNode *pNode = this->Root.pFirstChild; pNode; pNode = NextShown(pNode))
	{
		iCount++;
	}
	return iCount;
}

TreeNode *TreeView::NodeAtRow(int iRow)
{
	if(iRow < 0)
	{
		return NULL;
	}
	TreeNode *pNode = this->Root.pFirstChild;
	for(; pNode && iRow > 0; iRow--)
	{
		pNode = NextShown(pNode);
	}
	return pNode;
}

int TreeView::RowOf(TreeNode *pFind)
{
	int iRow = 0;
	for(TreeNode *pNode = this->Root.pFirstChild; pNode; pNode = NextShown(pNode), iRow++)
	{
		if(pNode == pFind)
		{
			return iRow;
		}
	}
	return -1;
}

Rect TreeView::Inside(void)
{
	const int iBar = this->Bar.Visible() ? SCROLLBAR_SIZE : 0;
	return Rect(1, 1, this->iWidth - 2 - iBar, this->iHeight - 2);
}

int TreeView::VisibleRows(void)
{
	const int iRows = this->Inside().iHeight / Painter::RowHeight();
	return (iRows > 0) ? iRows : 1;
}

void TreeView::Layout(void)
{
	const int iRows = (this->iHeight - 2) / Painter::RowHeight();
	const int iCount = this->RowCount();
	this->Bar.SetVisible(iCount > iRows);
	this->Bar.SetBounds(this->iWidth - 1 - SCROLLBAR_SIZE, 1, SCROLLBAR_SIZE, this->iHeight - 2);
	this->Bar.SetRange(iCount, (iRows > 0) ? iRows : 1);
	this->Bar.SetValue(this->iTop);
	this->iTop = this->Bar.Value();
}

void TreeView::Changed(void)
{
	this->Layout();
	this->Invalidate();
}

void TreeView::EnsureVisible(TreeNode *pNode)
{
	const int iRow = pNode ? this->RowOf(pNode) : -1;
	if(iRow < 0)
	{
		return;
	}
	const int iRows = this->VisibleRows();
	int iTop = this->iTop;
	if(iRow < iTop)
	{
		iTop = iRow;
	}
	else if(iRow >= iTop + iRows)
	{
		iTop = iRow - iRows + 1;
	}
	if(iTop != this->iTop)
	{
		this->Bar.SetValue(iTop);
		this->iTop = this->Bar.Value();
		this->Invalidate();
	}
}

void TreeView::OnScroll(Component *pSender)
{
	this->iTop = this->Bar.Value();
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TreeView::OnDragOver(int iX, int iY)
{
	//Near the top or the bottom it scrolls, one row for each move.
	const Rect rInside = this->Inside();
	if(iY < rInside.iY + Painter::RowHeight() / 2 && this->iTop > 0)
	{
		this->EnsureVisible(this->NodeAtRow(this->iTop - 1));
	}
	else if(iY >= rInside.Bottom() - Painter::RowHeight() / 2)
	{
		TreeNode *pBelow = this->NodeAtRow(this->iTop + this->VisibleRows());
		if(pBelow)
		{
			this->EnsureVisible(pBelow);
		}
	}
	this->pDropNode = (iY >= rInside.iY) ? this->NodeAtRow(this->iTop + (iY - rInside.iY) / Painter::RowHeight()) : NULL;
}

void TreeView::OnDragLeave(void)
{
	this->pDropNode = NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TreeView::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const bool bFocused = this->ShowsFocus();
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
	const Rect rInside = this->Inside();
	const bool bEnabled = this->Enabled();
	int iY = rInside.iY;
	for(TreeNode *pNode = this->NodeAtRow(this->iTop); pNode && iY < rInside.Bottom(); pNode = NextShown(pNode), iY += Painter::RowHeight())
	{
		int iX = rInside.iX + 2 + pNode->Level() * INDENT;
		const int iMiddle = iY + Painter::RowHeight() / 2;
		if(pNode->HasChildren())
		{
			//A box with "+" or "-".
			pPainter->FillRect(iX + 3, iMiddle - 4, 9, 9, COLOR_CONTENT);
			pPainter->DrawRect(iX + 3, iMiddle - 4, 9, 9, COLOR_BORDER);
			pPainter->FillRect(iX + 5, iMiddle, 5, 1, COLOR_GLYPH);
			if(!pNode->bExpanded)
			{
				pPainter->FillRect(iX + 7, iMiddle - 2, 1, 5, COLOR_GLYPH);
			}
		}
		iX += GLYPH_WIDTH;
		if(pNode->uIcon)
		{
			pPainter->DrawIcon(iX, iY + (Painter::RowHeight() - ICON_SIZE) / 2, pNode->uIcon);
			iX += ICON_SIZE + ICON_GAP;
		}
		const int iTextWidth = Painter::TextWidth(pNode->Text()) + 6;
		uint uText = bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT;
		if(pNode->Selected())
		{
			pPainter->FillRect(iX - 3, iY, iTextWidth, Painter::RowHeight(), bFocused ? COLOR_SELECT : COLOR_SELECT_DIM);
			uText = bFocused ? COLOR_SELECT_TEXT : uText;
		}
		else if(this->bMultiSelect && bFocused && pNode == this->pSelected)
		{
			pPainter->DrawRect(iX - 3, iY, iTextWidth, Painter::RowHeight(), COLOR_SELECT); //The current node.
		}
		if(pNode == this->pDropNode && this->DropShown())
		{
			pPainter->DrawRect(iX - 3, iY, iTextWidth, Painter::RowHeight(), COLOR_SELECT);
			pPainter->DrawRect(iX - 2, iY + 1, iTextWidth - 2, Painter::RowHeight() - 2, COLOR_SELECT);
		}
		pPainter->DrawText(iX, iY + (Painter::RowHeight() - Painter::LineHeight()) / 2, pNode->Text(), uText);
	}
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER); //Over a cut off row.
}

void TreeView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	const Rect rInside = this->Inside();
	if(pMouse->iY < rInside.iY)
	{
		return;
	}
	TreeNode *pNode = this->NodeAtRow(this->iTop + (pMouse->iY - rInside.iY) / Painter::RowHeight());
	if(!pNode)
	{
		return;
	}
	const int iGlyphX = rInside.iX + 2 + pNode->Level() * INDENT;
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && pNode->HasChildren() && pMouse->iX >= iGlyphX && pMouse->iX < iGlyphX + GLYPH_WIDTH)
	{
		pNode->Toggle();
		return;
	}
	const bool bLeft = (pMouse->uChanged & MOUSEBUTTON_LEFT) != 0;
	const uint uModifiers = pMouse->uModifiers;
	this->bClickPending = false;
	if(!this->bMultiSelect)
	{
		this->SetSelectedNode(pNode);
	}
	else if(bLeft && (uModifiers & KEYMOD_SHIFT))
	{
		this->Select(pNode, (uModifiers & KEYMOD_CTRL) ? TREESELECT_RANGE_ADD : TREESELECT_RANGE);
	}
	else if(bLeft && (uModifiers & KEYMOD_CTRL) && !pNode->bSelected)
	{
		this->Select(pNode, TREESELECT_TOGGLE);
	}
	else if(pNode->bSelected)
	{
		//The selection stays, so that all of it can be dragged. A click selects only this one when it is
		//released, and with Ctrl all but this one.
		this->Select(pNode, TREESELECT_CURRENT);
		this->pAnchor = pNode;
		this->bClickPending = bLeft;
		this->bClickDeselects = (uModifiers & KEYMOD_CTRL) != 0;
	}
	else{
		this->Select(pNode, TREESELECT_ONLY);
	}
	this->bItemPressed = pNode->Selected();
}

void TreeView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	//bItemPressed is cleared when the node is dragged.
	if(this->bClickPending && this->bItemPressed && this->pSelected && (pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		this->Select(this->pSelected, this->bClickDeselects ? TREESELECT_TOGGLE : TREESELECT_ONLY);
	}
	this->bClickPending = false;
}

bool TreeView::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!this->Bar.IsNeeded())
	{
		return false;
	}
	this->Bar.SetValue(this->iTop + pMouse->iWheel * Application::Prefs()->WheelLines());
	this->OnScroll(&this->Bar);
	return true;
}

void TreeView::OnDoubleClick(void)
{
	//bItemPressed: on a node, not on its "+", which two quick clicks open and close, or below the nodes.
	if(this->bItemPressed && this->pSelected)
	{
		if(this->NodeActivated.IsEmpty())
		{
			this->pSelected->Toggle();
		}
		else{
			this->NodeActivated.Raise(this);
		}
	}
	Control::OnDoubleClick();
}

bool TreeView::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & KEYMOD_ALT)
	{
		return false;
	}
	if(pKey->uModifiers & KEYMOD_CTRL)
	{
		if(this->bMultiSelect && pKey->uKey == KEY_A)
		{
			this->SelectAll();
			return true;
		}
		if(this->bMultiSelect && pKey->uKey == KEY_SPACE && this->pSelected)
		{
			this->Select(this->pSelected, TREESELECT_TOGGLE);
			return true;
		}
		return false;
	}
	//Shift and a key that moves: the rows from the anchor.
	const int iMove = (this->bMultiSelect && (pKey->uModifiers & KEYMOD_SHIFT)) ? TREESELECT_RANGE : TREESELECT_ONLY;
	TreeNode *pNode = this->pSelected;
	if(!pNode)
	{
		if(this->Root.pFirstChild && pKey->uKey != KEY_RETURN && pKey->uKey != KEY_ESCAPE && pKey->uKey != KEY_TAB)
		{
			this->SetSelectedNode(this->Root.pFirstChild);
			return true;
		}
		return false;
	}
	const int iRow = this->RowOf(pNode);
	switch(pKey->uKey)
	{
		case KEY_ARROWUP:
			this->Select((iRow > 0) ? this->NodeAtRow(iRow - 1) : pNode, iMove);
			return true;
		case KEY_ARROWDOWN:
		{
			TreeNode *pNext = NextShown(pNode);
			this->Select(pNext ? pNext : pNode, iMove);
			return true;
		}
		case KEY_PAGEUP:
		{
			const int iTo = iRow - (this->VisibleRows() - 1);
			this->Select(this->NodeAtRow((iTo > 0) ? iTo : 0), iMove);
			return true;
		}
		case KEY_PAGEDOWN:
		{
			const int iCount = this->RowCount();
			const int iTo = iRow + (this->VisibleRows() - 1);
			this->Select(this->NodeAtRow((iTo < iCount) ? iTo : iCount - 1), iMove);
			return true;
		}
		case KEY_HOME:
			this->Select(this->Root.pFirstChild, iMove);
			return true;
		case KEY_END:
			this->Select(this->NodeAtRow(this->RowCount() - 1), iMove);
			return true;
		case KEY_ARROWRIGHT:
			if(pNode->HasChildren() && !pNode->bExpanded)
			{
				pNode->Expand();
			}
			else if(pNode->pFirstChild)
			{
				this->SetSelectedNode(pNode->pFirstChild);
			}
			return true;
		case KEY_ARROWLEFT:
			if(pNode->bExpanded && pNode->HasChildren())
			{
				pNode->Collapse();
			}
			else if(pNode->Parent())
			{
				this->SetSelectedNode(pNode->Parent());
			}
			return true;
		case KEY_RETURN:
			if(!this->NodeActivated.IsEmpty())
			{
				this->NodeActivated.Raise(this);
				return true;
			}
			return false;
	}
	return false;
}

void TreeView::OnResize(void)
{
	this->Layout();
	this->EnsureVisible(this->pSelected);
	Control::OnResize();
}

void TreeView::OnFontChanged(void)
{
	this->Layout();
	Control::OnFontChanged();
}

void TreeView::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void TreeView::OnLostFocus(void)
{
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

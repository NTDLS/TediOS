////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_LAYOUTTABLE_CPP_
#define _BROWSER_LAYOUTTABLE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tables of Layout.h. Their cells are first put in a grid, with colspan and rowspan. Then each column gets a width
        between that of its longest word and that of its longest line, and each row the height of its highest cell.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Layout.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_COLUMNS		256

//iTotal * iOf / iAll, also when the product does not fit in 32 bits.
static int Part(int iTotal, int iOf, int iAll)
{
	return (int)((double)iTotal * iOf / iAll);
}

static bool HasPadding(const STYLE *pStyle)
{
	return pStyle->iPadding[SIDE_TOP] || pStyle->iPadding[SIDE_RIGHT] || pStyle->iPadding[SIDE_BOTTOM] || pStyle->iPadding[SIDE_LEFT];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Layout::FreeGrid(GRID *pGrid)
{
	free(pGrid->pCells);
	free(pGrid->pMin);
	free(pGrid->pMax);
	free(pGrid->pPercent);
	free(pGrid->pWidth);
}

//The width around what is in the cell: the old cellpadding counts when its style has no padding.
int Layout::CellExtra(const GRID *pGrid, const HTMLNODE *pCell) const
{
	return (HasPadding(pCell->pStyle) ? 0 : pGrid->iPadding * 2) + pGrid->iBorder * 2;
}

//pBusy has for each column how many rows a cell from above still takes.
void Layout::AddRow(HTMLNODE *pRow, GRID *pGrid, int *pBusy)
{
	int iColumn = 0;
	for(HTMLNODE *pNode = pRow->pFirst; pNode; pNode = pNode->pNext)
	{
		if((pNode->uTag != TAG_TD && pNode->uTag != TAG_TH) || pNode->pStyle->uDisplay == DISPLAY_NONE)
		{
			continue;
		}
		while(iColumn < MAX_COLUMNS && pBusy[iColumn] > 0)
		{
			iColumn++;
		}
		if(iColumn >= MAX_COLUMNS)
		{
			break;
		}
		if(pGrid->iCells == pGrid->iCellSize)
		{
			const int iNew = pGrid->iCellSize ? pGrid->iCellSize * 2 : 32;
			CELL *pNew = (CELL *)realloc(pGrid->pCells, iNew * sizeof(CELL));
			if(!pNew)
			{
				this->bFailed = true;
				return;
			}
			pGrid->pCells = pNew;
			pGrid->iCellSize = iNew;
		}
		CELL *pCell = &pGrid->pCells[pGrid->iCells++];
		memset(pCell, 0, sizeof(CELL));
		pCell->pNode = pNode;
		pCell->iRow = pGrid->iRows;
		pCell->iColumn = iColumn;
		pCell->iColumns = HtmlDocument::Number(pNode, "colspan", 1);
		pCell->iColumns = (pCell->iColumns < 1) ? 1 : (pCell->iColumns > MAX_COLUMNS - iColumn) ? MAX_COLUMNS - iColumn : pCell->iColumns;
		pCell->iRows = HtmlDocument::Number(pNode, "rowspan", 1);
		pCell->iRows = (pCell->iRows < 1) ? 1 : (pCell->iRows > 1000) ? 1000 : pCell->iRows;
		for(int iBusy = 0; iBusy < pCell->iColumns; iBusy++)
		{
			pBusy[iColumn + iBusy] = pCell->iRows;
		}
		iColumn += pCell->iColumns;
		pGrid->iColumns = Larger(pGrid->iColumns, iColumn);
	}
	for(int iBusy = 0; iBusy < MAX_COLUMNS; iBusy++)
	{
		pBusy[iBusy] -= pBusy[iBusy] ? 1 : 0;
	}
	pGrid->iRows++;
}

//False if there is nothing in it. FreeGrid() it always.
bool Layout::MakeGrid(HTMLNODE *pTable, GRID *pGrid)
{
	memset(pGrid, 0, sizeof(GRID));
	const char *sBorder = HtmlDocument::Attribute(pTable, "border");
	pGrid->iBorder = (sBorder && strcmp(sBorder, "0") != 0) ? 1 : 0;
	pGrid->iSpacing = HtmlDocument::Number(pTable, "cellspacing", 2);
	pGrid->iPadding = HtmlDocument::Number(pTable, "cellpadding", 1);
	pGrid->iSpacing = (pGrid->iSpacing < 0 || pGrid->iSpacing > 100) ? 0 : pGrid->iSpacing;
	pGrid->iPadding = (pGrid->iPadding < 0 || pGrid->iPadding > 100) ? 0 : pGrid->iPadding;

	int *pBusy = (int *)calloc(MAX_COLUMNS, sizeof(int));
	if(!pBusy)
	{
		this->bFailed = true;
		return false;
	}
	for(HTMLNODE *pNode = pTable->pFirst; pNode; pNode = pNode->pNext)
	{
		if(pNode->uTag == TAG_TR && pNode->pStyle->uDisplay != DISPLAY_NONE)
		{
			this->AddRow(pNode, pGrid, pBusy);
		}
		else if((pNode->uTag == TAG_TBODY || pNode->uTag == TAG_THEAD || pNode->uTag == TAG_TFOOT) && pNode->pStyle->uDisplay != DISPLAY_NONE)
		{
			for(HTMLNODE *pRow = pNode->pFirst; pRow; pRow = pRow->pNext)
			{
				if(pRow->uTag == TAG_TR && pRow->pStyle->uDisplay != DISPLAY_NONE)
				{
					this->AddRow(pRow, pGrid, pBusy);
				}
			}
		}
	}
	free(pBusy);
	if(!pGrid->iCells || this->bFailed)
	{
		return false;
	}

	pGrid->pMin = (int *)calloc(pGrid->iColumns, sizeof(int));
	pGrid->pMax = (int *)calloc(pGrid->iColumns, sizeof(int));
	pGrid->pPercent = (int *)calloc(pGrid->iColumns, sizeof(int));
	pGrid->pWidth = (int *)calloc(pGrid->iColumns, sizeof(int));
	if(!pGrid->pMin || !pGrid->pMax || !pGrid->pPercent || !pGrid->pWidth)
	{
		this->bFailed = true;
		return false;
	}

	//The cells of one column first, then what those over more columns need in addition.
	for(int iPass = 0; iPass < 2; iPass++)
	{
		for(int iCell = 0; iCell < pGrid->iCells; iCell++)
		{
			const CELL *pCell = &pGrid->pCells[iCell];
			if((pCell->iColumns > 1) != (iPass == 1))
			{
				continue;
			}
			int iMin, iMax;
			this->Measure(pCell->pNode, &iMin, &iMax);
			iMin += this->CellExtra(pGrid, pCell->pNode);
			iMax += this->CellExtra(pGrid, pCell->pNode);
			const int iWidth = pCell->pNode->pStyle->iWidth;
			iMax = (iWidth >= 0) ? Larger(iWidth, iMin) : iMax;
			int iHasMin = 0, iHasMax = 0;
			for(int iColumn = 0; iColumn < pCell->iColumns; iColumn++)
			{
				iHasMin += pGrid->pMin[pCell->iColumn + iColumn];
				iHasMax += pGrid->pMax[pCell->iColumn + iColumn];
			}
			const int iGap = pGrid->iSpacing * (pCell->iColumns - 1);
			const int iMoreMin = Larger(0, iMin - iGap - iHasMin);
			const int iMoreMax = Larger(0, iMax - iGap - iHasMax);
			for(int iColumn = 0; iColumn < pCell->iColumns; iColumn++)
			{
				const int iAt = pCell->iColumn + iColumn;
				pGrid->pMin[iAt] += iMoreMin * (iColumn + 1) / pCell->iColumns - iMoreMin * iColumn / pCell->iColumns;
				pGrid->pMax[iAt] += iMoreMax * (iColumn + 1) / pCell->iColumns - iMoreMax * iColumn / pCell->iColumns;
			}
			if(CSS_IS_PERCENT(iWidth) && pCell->iColumns == 1)
			{
				pGrid->pPercent[pCell->iColumn] = Larger(pGrid->pPercent[pCell->iColumn], CSS_TO_PERCENT(iWidth));
			}
		}
	}
	for(int iColumn = 0; iColumn < pGrid->iColumns; iColumn++)
	{
		pGrid->pMax[iColumn] = Larger(pGrid->pMax[iColumn], pGrid->pMin[iColumn]);
	}
	return true;
}

//iRoom is the most that all columns can have, iWanted what they should fill, 0 for as little as they need.
void Layout::ShareWidth(GRID *pGrid, int iRoom, int iWanted)
{
	int iMin = 0, iMax = 0, iPercent = 0;
	for(int iColumn = 0; iColumn < pGrid->iColumns; iColumn++)
	{
		iMin += pGrid->pMin[iColumn];
		iMax += pGrid->pMax[iColumn];
		iPercent += pGrid->pPercent[iColumn];
	}
	const int iTotal = iWanted ? Larger(iWanted, iMin) : (iMax <= iRoom && !iPercent) ? iMax : Larger(iRoom, iMin);
	int iUsed = 0;
	int iGrow = 0; //How much the columns that share the rest would like to grow.
	for(int iColumn = 0; iColumn < pGrid->iColumns; iColumn++)
	{
		int iWidth = pGrid->pMin[iColumn];
		if(pGrid->pPercent[iColumn])
		{
			iWidth = Larger(iWidth, iTotal * pGrid->pPercent[iColumn] / Larger(100, iPercent));
		}
		else{
			iGrow += pGrid->pMax[iColumn] - pGrid->pMin[iColumn];
		}
		pGrid->pWidth[iColumn] = iWidth;
		iUsed += iWidth;
	}

	//Percentages can leave less than the others need at least: then they give it back.
	for(int iColumn = 0; iColumn < pGrid->iColumns && iUsed > iTotal; iColumn++)
	{
		const int iBack = pGrid->pWidth[iColumn] - pGrid->pMin[iColumn];
		const int iTake = (iBack < iUsed - iTotal) ? iBack : iUsed - iTotal;
		pGrid->pWidth[iColumn] -= iTake;
		iUsed -= iTake;
	}
	const int iRest = iTotal - iUsed;
	if(iRest <= 0)
	{
		return;
	}
	const int iShare = (iGrow < iRest) ? iGrow : iRest;
	int iGiven = 0;
	int iSeen = 0;
	for(int iColumn = 0; iColumn < pGrid->iColumns && iGrow; iColumn++)
	{
		if(!pGrid->pPercent[iColumn])
		{
			iSeen += pGrid->pMax[iColumn] - pGrid->pMin[iColumn];
			const int iUntil = Part(iShare, iSeen, iGrow);
			pGrid->pWidth[iColumn] += iUntil - iGiven;
			iGiven = iUntil;
		}
	}
	if(iRest > iShare && iWanted)
	{
		//More than they can use: in parts like their width, for the table that fills a given width.
		int iSum = 0, iDone = 0, iBefore = 0;
		for(int iColumn = 0; iColumn < pGrid->iColumns; iColumn++)
		{
			iSum += pGrid->pWidth[iColumn];
		}
		for(int iColumn = 0; iColumn < pGrid->iColumns; iColumn++)
		{
			iBefore += pGrid->pWidth[iColumn];
			const int iUntil = iSum ? Part(iRest - iShare, iBefore, iSum) : (iRest - iShare) * (iColumn + 1) / pGrid->iColumns;
			pGrid->pWidth[iColumn] += iUntil - iDone;
			iDone = iUntil;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Layout::Table(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink)
{
	const STYLE *pStyle = pNode->pStyle;
	const int iRoom = pFlow->iRight - pFlow->iLeft - pStyle->iMargin[SIDE_LEFT] - pStyle->iMargin[SIDE_RIGHT];

	//What is in the table but not in a cell, like its title, is above it.
	for(HTMLNODE *pChild = pNode->pFirst; pChild; pChild = pChild->pNext)
	{
		if(pChild->uTag != TAG_NONE && pChild->pStyle->uDisplay != DISPLAY_NONE && pChild->uTag != TAG_TR && pChild->uTag != TAG_TBODY
			&& pChild->uTag != TAG_THEAD && pChild->uTag != TAG_TFOOT)
		{
			if(pChild->pStyle->uDisplay == DISPLAY_INLINE)
			{
				this->Inline(pChild, pFlow, pLink);
			}
			else{
				this->EndLine(pFlow, pStyle->uAlign);
				this->Block(pChild, pFlow, pLink);
			}
		}
	}
	this->EndLine(pFlow, pStyle->uAlign);

	GRID Grid;
	int *pTops = NULL;
	if(this->MakeGrid(pNode, &Grid))
	{
		pTops = (int *)calloc(Grid.iRows + 1, sizeof(int)); //Where each row starts, and where the last ends.
	}
	if(!pTops)
	{
		FreeGrid(&Grid);
		return;
	}
	this->EndMargin(pFlow);
	const int iEdge = (Grid.iBorder || pStyle->uBorder[SIDE_LEFT]) ? 1 : 0;
	const int iGaps = Grid.iSpacing * (Grid.iColumns + 1) + iEdge * 2;
	const int iWanted = (pStyle->iWidth >= 0) ? pStyle->iWidth : CSS_IS_PERCENT(pStyle->iWidth) ? iRoom * CSS_TO_PERCENT(pStyle->iWidth) / 100 : 0;
	this->ShareWidth(&Grid, Larger(iRoom - iGaps, 1), iWanted ? Larger((iWanted > iRoom ? iRoom : iWanted) - iGaps, 1) : 0);
	int iWidth = iGaps;
	for(int iColumn = 0; iColumn < Grid.iColumns; iColumn++)
	{
		iWidth += Grid.pWidth[iColumn];
	}
	const int iLeft = pFlow->iLeft + pStyle->iMargin[SIDE_LEFT] + ((pStyle->bMarginAuto && iWidth < iRoom) ? (iRoom - iWidth) / 2 : 0);
	const int iTop = pFlow->iY;

	//Two items for the table, then two for each cell: their background and their border.
	const int iTableItem = this->iCount;
	this->Add(ITEM_BOX, pNode, pStyle);
	this->Add(ITEM_BORDER, pNode, iEdge && !pStyle->uBorder[SIDE_LEFT] ? NULL : pStyle);
	pTops[0] = iTop + iEdge + Grid.iSpacing;
	int iFirst = 0;
	for(int iRow = 0; iRow < Grid.iRows && !this->bFailed; iRow++)
	{
		int iHeight = 0;
		for(; iFirst < Grid.iCells && Grid.pCells[iFirst].iRow == iRow; iFirst++)
		{
			CELL *pCell = &Grid.pCells[iFirst];
			const STYLE *pCellStyle = pCell->pNode->pStyle;
			int iX = iLeft + iEdge + Grid.iSpacing;
			for(int iColumn = 0; iColumn < pCell->iColumn; iColumn++)
			{
				iX += Grid.pWidth[iColumn] + Grid.iSpacing;
			}
			int iCellWidth = Grid.iSpacing * (pCell->iColumns - 1);
			for(int iColumn = 0; iColumn < pCell->iColumns; iColumn++)
			{
				iCellWidth += (pCell->iColumn + iColumn < Grid.iColumns) ? Grid.pWidth[pCell->iColumn + iColumn] : 0;
			}

			pCell->iItems = this->iCount;
			for(uint uPart = 0; uPart < 2; uPart++)
			{
				LAYOUTITEM *pItem = this->Add(uPart ? ITEM_BORDER : ITEM_BOX, pCell->pNode, (uPart && Grid.iBorder) ? NULL : pCellStyle);
				if(pItem)
				{
					pItem->iX = iX;
					pItem->iY = pTops[iRow];
					pItem->iWidth = iCellWidth;
					const HTMLNODE *pRow = pCell->pNode->pParent;
					pItem->uBack = (pCellStyle->uBack != NO_COLOR) ? pCellStyle->uBack : (pRow->pStyle->uBack != NO_COLOR) ? pRow->pStyle->uBack
						: (pRow->pParent && pRow->pParent->uTag != TAG_TABLE) ? pRow->pParent->pStyle->uBack : NO_COLOR;
				}
			}
			const int iPadding = HasPadding(pCellStyle) ? 0 : Grid.iPadding;
			const int iAround = iPadding + Grid.iBorder;
			FLOW Flow;
			memset(&Flow, 0, sizeof(Flow));
			Flow.iFirst = -1;
			Flow.iLeft = iX + iAround + pCellStyle->iPadding[SIDE_LEFT] + pCellStyle->uBorder[SIDE_LEFT];
			Flow.iRight = Larger(iX + iCellWidth - iAround - pCellStyle->iPadding[SIDE_RIGHT] - pCellStyle->uBorder[SIDE_RIGHT], Flow.iLeft + 1);
			Flow.iY = pTops[iRow] + iAround + pCellStyle->iPadding[SIDE_TOP] + pCellStyle->uBorder[SIDE_TOP];
			this->Inside(pCell->pNode, &Flow, pLink);
			this->EndLine(&Flow, pCellStyle->uAlign);
			this->EndMargin(&Flow);
			pCell->iItemsEnd = this->iCount;
			pCell->iHeight = Flow.iY + iAround + pCellStyle->iPadding[SIDE_BOTTOM] + pCellStyle->uBorder[SIDE_BOTTOM] - pTops[iRow];
			if(pCell->iRows == 1)
			{
				iHeight = Larger(iHeight, Larger(pCell->iHeight, pCellStyle->iHeight));
			}
		}
		//A cell of more rows that ends here makes this row higher if it has to.
		for(int iCell = 0; iCell < iFirst; iCell++)
		{
			const CELL *pCell = &Grid.pCells[iCell];
			const bool bEnds = pCell->iRow + pCell->iRows - 1 == iRow || (iRow == Grid.iRows - 1 && pCell->iRow + pCell->iRows > iRow);
			if(pCell->iRows > 1 && bEnds)
			{
				iHeight = Larger(iHeight, pTops[pCell->iRow] + pCell->iHeight - pTops[iRow]);
			}
		}
		pTops[iRow + 1] = pTops[iRow] + iHeight + Grid.iSpacing;
	}

	//Now that the heights are known: the backgrounds, and what is in a cell goes to its middle or bottom.
	for(int iCell = 0; iCell < Grid.iCells && !this->bFailed; iCell++)
	{
		const CELL *pCell = &Grid.pCells[iCell];
		const int iLast = (pCell->iRow + pCell->iRows < Grid.iRows) ? pCell->iRow + pCell->iRows : Grid.iRows;
		const int iHeight = pTops[iLast] - Grid.iSpacing - pTops[pCell->iRow];
		this->pItems[pCell->iItems].iHeight = iHeight;
		this->pItems[pCell->iItems + 1].iHeight = iHeight;
		const char *sAlign = HtmlDocument::Attribute(pCell->pNode, "valign");
		sAlign = sAlign ? sAlign : HtmlDocument::Attribute(pCell->pNode->pParent, "valign");
		const int iFree = iHeight - pCell->iHeight;
		const int iDown = !sAlign || strcmpi(sAlign, "middle") == 0 || strcmpi(sAlign, "center") == 0 ? iFree / 2 : (strcmpi(sAlign, "bottom") == 0) ? iFree : 0;
		this->Move(pCell->iItems + 2, pCell->iItemsEnd, 0, (iDown > 0) ? iDown : 0);
	}

	pFlow->iY = pTops[Grid.iRows] + iEdge;
	for(int iItem = iTableItem; iItem < iTableItem + 2 && !this->bFailed; iItem++)
	{
		LAYOUTITEM *pItem = &this->pItems[iItem];
		pItem->iX = iLeft;
		pItem->iY = iTop;
		pItem->iWidth = iWidth;
		pItem->iHeight = pFlow->iY - iTop;
		pItem->uBack = pStyle->uBack;
	}
	free(pTops);
	FreeGrid(&Grid);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

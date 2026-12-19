////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_LAYOUT_CPP_
#define _BROWSER_LAYOUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Blocks and lines, see Layout.h. Tables are in LayoutTable.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Layout.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LINE_GAP		3		//Between the lines of a text.
#define TAB_SIZE		8
#define MARKER_GAP		8		//Between the marker of a list and the text.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Layout::Layout(void)
{
	this->pDocument = NULL;
	this->pSizes = NULL;
	this->uRun = 0;
	this->pItems = NULL;
	this->iCount = 0;
	this->iSize = 0;
	this->iViewWidth = 0;
	this->iPageWidth = 0;
	this->iPageHeight = 0;
	this->bFailed = false;
}

Layout::~Layout(void)
{
	free(this->pItems);
}

bool Layout::Run(HtmlDocument *pDocument, LayoutSizes *pSizes, int iWidth)
{
	this->pDocument = pDocument;
	this->pSizes = pSizes;
	this->uRun++;
	this->iCount = 0;
	this->iViewWidth = iWidth;
	this->iPageWidth = iWidth;
	this->bFailed = false;

	FLOW Flow;
	memset(&Flow, 0, sizeof(Flow));
	Flow.iRight = iWidth;
	Flow.iFirst = -1;
	this->Block(pDocument->Body(), &Flow, NULL);
	this->EndMargin(&Flow);
	this->iPageHeight = Flow.iY;
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		const LAYOUTITEM *pItem = &this->pItems[iItem];
		if(pItem->iX + pItem->iWidth > this->iPageWidth)
		{
			this->iPageWidth = pItem->iX + pItem->iWidth;
		}
	}
	return !this->bFailed;
}

int Layout::FindAnchor(const char *sName) const
{
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		const LAYOUTITEM *pItem = &this->pItems[iItem];
		if(pItem->uType == ITEM_ANCHOR)
		{
			const char *sId = HtmlDocument::Attribute(pItem->pNode, "id");
			const char *sOther = HtmlDocument::Attribute(pItem->pNode, "name");
			if((sId && strcmp(sId, sName) == 0) || (sOther && strcmp(sOther, sName) == 0))
			{
				return pItem->iY;
			}
		}
	}
	return -1;
}

LAYOUTITEM *Layout::Add(uint uType, HTMLNODE *pNode, const STYLE *pStyle)
{
	if(this->iCount == this->iSize)
	{
		const int iNew = this->iSize ? this->iSize * 2 : 256;
		LAYOUTITEM *pNew = (LAYOUTITEM *)realloc(this->pItems, iNew * sizeof(LAYOUTITEM));
		if(!pNew)
		{
			this->bFailed = true;
			return NULL;
		}
		this->pItems = pNew;
		this->iSize = iNew;
	}
	LAYOUTITEM *pItem = &this->pItems[this->iCount++];
	memset(pItem, 0, sizeof(LAYOUTITEM));
	pItem->uType = uType;
	pItem->uScale = 1;
	pItem->uBack = NO_COLOR;
	pItem->pNode = pNode;
	pItem->pStyle = pStyle;
	return pItem;
}

void Layout::Move(int iFirst, int iEnd, int iX, int iY)
{
	for(int iItem = iFirst; iItem < iEnd; iItem++)
	{
		this->pItems[iItem].iX += iX;
		this->pItems[iItem].iY += iY;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Layout::EndMargin(FLOW *pFlow)
{
	pFlow->iY += pFlow->iMargin;
	pFlow->iMargin = 0;
}

void Layout::StartLine(FLOW *pFlow)
{
	if(pFlow->iFirst < 0)
	{
		this->EndMargin(pFlow);
		pFlow->iFirst = this->iCount;
		pFlow->iX = pFlow->iLeft;
		pFlow->bSpace = false;
	}
}

//Puts what is on the line at the bottom of it, and at the left, center or right.
void Layout::EndLine(FLOW *pFlow, uint uAlign)
{
	if(pFlow->iFirst < 0)
	{
		return;
	}
	int iHeight = 0;
	bool bText = false;
	for(int iItem = pFlow->iFirst; iItem < this->iCount; iItem++)
	{
		const LAYOUTITEM *pItem = &this->pItems[iItem];
		iHeight = (pItem->iHeight > iHeight) ? pItem->iHeight : iHeight;
		bText = bText || pItem->uType == ITEM_TEXT;
	}
	const int iFree = pFlow->iRight - pFlow->iX;
	const int iMove = (iFree <= 0 || uAlign == TEXTALIGN_LEFT) ? 0 : (uAlign == TEXTALIGN_CENTER) ? iFree / 2 : iFree;
	for(int iItem = pFlow->iFirst; iItem < this->iCount; iItem++)
	{
		LAYOUTITEM *pItem = &this->pItems[iItem];
		pItem->iX += iMove;
		pItem->iY = pFlow->iY + ((pItem->uType == ITEM_ANCHOR) ? 0 : iHeight - pItem->iHeight);
	}
	pFlow->iY += iHeight + (bText ? LINE_GAP : 0);
	pFlow->iFirst = -1;
}

//The alignment of the block that an element is in.
uint Layout::LineAlign(HTMLNODE *pNode)
{
	while(pNode->pParent && (!pNode->pStyle || pNode->pStyle->uDisplay == DISPLAY_INLINE))
	{
		pNode = pNode->pParent;
	}
	return pNode->pStyle ? pNode->pStyle->uAlign : TEXTALIGN_LEFT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Adds a word to the line, or starts a new line for it.
void Layout::Word(HTMLNODE *pNode, const STYLE *pStyle, FLOW *pFlow, HTMLNODE *pLink, const char *pText, int iLength)
{
	const int iScale = pStyle->Scale();
	const int iWidth = iLength * CHAR_WIDTH * iScale;
	this->StartLine(pFlow);
	int iSpace = pFlow->bSpace ? CHAR_WIDTH * iScale : 0;
	if(pFlow->iX + iSpace + iWidth > pFlow->iRight && pFlow->iX > pFlow->iLeft && !pStyle->bNoWrap && !pStyle->bPre)
	{
		this->EndLine(pFlow, LineAlign(pNode));
		this->StartLine(pFlow);
		iSpace = 0;
	}

	//The text goes on from the word before: then they are one item.
	LAYOUTITEM *pLast = (this->iCount > pFlow->iFirst) ? &this->pItems[this->iCount - 1] : NULL;
	if(iSpace && pLast && pLast->uType == ITEM_TEXT && pLast->pNode == pNode && pLast->pText + pLast->iLength + 1 == pText)
	{
		pLast->iLength += iLength + 1;
		pLast->iWidth += iSpace + iWidth;
	}
	else{
		LAYOUTITEM *pItem = this->Add(ITEM_TEXT, pNode, pStyle);
		if(!pItem)
		{
			return;
		}
		pItem->uScale = iScale;
		pItem->pLink = pLink;
		pItem->pText = pText;
		pItem->iLength = iLength;
		pItem->iX = pFlow->iX + iSpace;
		pItem->iWidth = iWidth;
		pItem->iHeight = LINE_HEIGHT * iScale;
		pItem->uBack = pStyle->uBehind;
		const uint uTag = pNode->pParent ? pNode->pParent->uTag : TAG_NONE;
		pItem->iShift = (uTag == TAG_SUP) ? -5 : (uTag == TAG_SUB) ? 4 : 0;
	}
	pFlow->iX += iSpace + iWidth;
	pFlow->bSpace = false;
}

void Layout::Text(HTMLNODE *pNode, const STYLE *pStyle, FLOW *pFlow, HTMLNODE *pLink)
{
	const char *pText = pNode->sText;
	if(pStyle->bPre)
	{
		while(*pText)
		{
			int iLength = 0;
			while(pText[iLength] && pText[iLength] != '\n' && pText[iLength] != '\t')
			{
				iLength++;
			}
			if(iLength)
			{
				this->Word(pNode, pStyle, pFlow, pLink, pText, iLength);
			}
			pText += iLength;
			if(*pText == '\t')
			{
				this->StartLine(pFlow);
				const int iColumn = (pFlow->iX - pFlow->iLeft) / CHAR_WIDTH;
				pFlow->iX += (TAB_SIZE - iColumn % TAB_SIZE) * CHAR_WIDTH;
				pText++;
			}
			else if(*pText == '\n')
			{
				if(pFlow->iFirst < 0)
				{
					this->EndMargin(pFlow);
					pFlow->iY += LINE_HEIGHT * pStyle->Scale() + LINE_GAP;
				}
				this->EndLine(pFlow, LineAlign(pNode));
				pText++;
			}
		}
		return;
	}
	while(*pText)
	{
		if(IsSpace(*pText))
		{
			pFlow->bSpace = pFlow->bSpace || pFlow->iFirst >= 0;
			pText++;
			continue;
		}
		int iLength = 0;
		while(pText[iLength] && !IsSpace(pText[iLength]))
		{
			iLength++;
		}
		this->Word(pNode, pStyle, pFlow, pLink, pText, iLength);
		pText += iLength;
	}
}

//A picture or a field, in the line like a word.
void Layout::Thing(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink, uint uType, int iWidth, int iHeight)
{
	this->StartLine(pFlow);
	int iSpace = pFlow->bSpace ? CHAR_WIDTH : 0;
	if(pFlow->iX + iSpace + iWidth > pFlow->iRight && pFlow->iX > pFlow->iLeft && !pNode->pStyle->bNoWrap)
	{
		this->EndLine(pFlow, LineAlign(pNode));
		this->StartLine(pFlow);
		iSpace = 0;
	}
	LAYOUTITEM *pItem = this->Add(uType, pNode, pNode->pStyle);
	if(pItem)
	{
		pItem->pLink = pLink;
		pItem->iX = pFlow->iX + iSpace;
		pItem->iWidth = iWidth;
		pItem->iHeight = iHeight;
		pFlow->iX += iSpace + iWidth;
		pFlow->bSpace = false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What is known of its size: the attributes or the style, then the picture.
bool Layout::ImageBox(HTMLNODE *pNode, int iRoom, int *pWidth, int *pHeight)
{
	const STYLE *pStyle = pNode->pStyle;
	int iWidth = 0, iHeight = 0;
	const bool bThere = this->pSizes->ImageSize(pNode, &iWidth, &iHeight);
	int iWantedWidth = (pStyle->iWidth >= 0) ? pStyle->iWidth : CSS_IS_PERCENT(pStyle->iWidth) ? iRoom * CSS_TO_PERCENT(pStyle->iWidth) / 100
		: HtmlDocument::Number(pNode, "width", -1);
	int iWantedHeight = (pStyle->iHeight >= 0) ? pStyle->iHeight : HtmlDocument::Number(pNode, "height", -1);
	if(!bThere && (iWantedWidth < 0 || iWantedHeight < 0))
	{
		return false;
	}
	if(iWantedWidth < 0 && iWantedHeight < 0)
	{
		iWantedWidth = iWidth;
		iWantedHeight = iHeight;
	}
	else if(iWantedWidth < 0)
	{
		iWantedWidth = iHeight ? iWidth * iWantedHeight / iHeight : 0;
	}
	else if(iWantedHeight < 0)
	{
		iWantedHeight = iWidth ? iHeight * iWantedWidth / iWidth : 0;
	}
	const int iMost = (pStyle->iMaxWidth >= 0 && pStyle->iMaxWidth < iRoom) ? pStyle->iMaxWidth : iRoom;
	if(iWantedWidth > iMost && iMost > 0)
	{
		iWantedHeight = iWantedHeight * iMost / iWantedWidth;
		iWantedWidth = iMost;
	}
	*pWidth = iWantedWidth;
	*pHeight = iWantedHeight;
	return true;
}

void Layout::Label(HTMLNODE *pNode, TextBuffer *pOut)
{
	if(pNode->uTag == TAG_IMG)
	{
		const char *sAlt = HtmlDocument::Attribute(pNode, "alt");
		if(sAlt)
		{
			Charset::UTF8ToFont(pOut, sAlt);
		}
		else{
			pOut->Add("[picture]");
		}
		return;
	}
	const char *sName = HtmlDocument::Attribute(pNode, "title");
	sName = sName ? sName : HtmlDocument::Attribute(pNode, "name");
	sName = (sName && *sName) ? sName : HtmlDocument::Attribute(pNode, "src");
	pOut->Add("[Frame: ");
	Charset::UTF8ToFont(pOut, sName ? sName : "");
	pOut->Add("]");
}

//An element in a line: its text, picture or field, or a line break.
void Layout::Inline(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink)
{
	if(HtmlDocument::Attribute(pNode, "id") || (pNode->uTag == TAG_A && HtmlDocument::Attribute(pNode, "name")))
	{
		LAYOUTITEM *pItem = this->Add(ITEM_ANCHOR, pNode, pNode->pStyle);
		if(pItem)
		{
			pItem->iX = pFlow->iLeft;
			pItem->iY = pFlow->iY + pFlow->iMargin;
		}
	}
	int iWidth, iHeight;
	switch(pNode->uTag)
	{
		case TAG_BR:
			if(pFlow->iFirst < 0)
			{
				this->EndMargin(pFlow);
				pFlow->iY += LINE_HEIGHT + LINE_GAP;
			}
			this->EndLine(pFlow, LineAlign(pNode));
			return;
		case TAG_IMG:
			if(this->ImageBox(pNode, pFlow->iRight - pFlow->iLeft, &iWidth, &iHeight))
			{
				if(iWidth > 0 && iHeight > 0)
				{
					this->Thing(pNode, pFlow, pLink, ITEM_IMAGE, iWidth, iHeight);
				}
				return;
			}
			break;
		case TAG_INPUT:
		case TAG_SELECT:
		case TAG_TEXTAREA:
		case TAG_BUTTON:
			if(this->pSizes->FieldSize(pNode, &iWidth, &iHeight))
			{
				this->Thing(pNode, pFlow, NULL, ITEM_FIELD, iWidth, iHeight);
			}
			return;
	}
	if(pNode->uTag == TAG_IMG || pNode->uTag == TAG_FRAME || pNode->uTag == TAG_IFRAME)
	{
		TextBuffer Text;
		this->Label(pNode, &Text);
		char *sText = Text.Length() ? (char *)this->pDocument->Allocate(Text.Length() + 1) : NULL;
		if(sText)
		{
			strcpy(sText, Text.Text());
			this->Word(pNode, pNode->pStyle, pFlow, pNode->uTag == TAG_IMG ? pLink : pNode, sText, Text.Length());
		}
		return;
	}
	if(pNode->uTag == TAG_A && HtmlDocument::Attribute(pNode, "href"))
	{
		pLink = pNode;
	}
	this->Inside(pNode, pFlow, pLink);
}

void Layout::Inside(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink)
{
	for(HTMLNODE *pChild = pNode->pFirst; pChild && !this->bFailed; pChild = pChild->pNext)
	{
		if(pChild->uTag == TAG_NONE)
		{
			this->Text(pChild, pNode->pStyle, pFlow, pLink);
		}
		else if(pChild->pStyle->uDisplay == DISPLAY_INLINE)
		{
			this->Inline(pChild, pFlow, pLink);
		}
		else if(pChild->pStyle->uDisplay != DISPLAY_NONE)
		{
			this->EndLine(pFlow, LineAlign(pNode));
			this->Block(pChild, pFlow, pLink);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The bullet or the number of a list item, at the left of its first line.
void Layout::Marker(HTMLNODE *pNode, FLOW *pFlow)
{
	const STYLE *pStyle = pNode->pStyle;
	if(pStyle->uList == LIST_NONE)
	{
		return;
	}
	char sMarker[16] = "\xF9"; //A dot.
	if(pStyle->uList != LIST_BULLET)
	{
		int iNumber = HtmlDocument::Number(pNode->pParent, "start", 1);
		for(HTMLNODE *pItem = pNode->pParent->pFirst; pItem && pItem != pNode; pItem = pItem->pNext)
		{
			if(pItem->uTag == TAG_LI)
			{
				iNumber = HtmlDocument::Number(pItem, "value", iNumber) + 1;
			}
		}
		iNumber = HtmlDocument::Number(pNode, "value", iNumber);
		if(pStyle->uList == LIST_NUMBER || iNumber < 1 || iNumber > 26)
		{
			snprintf(sMarker, sizeof(sMarker), "%d.", iNumber);
		}
		else{
			snprintf(sMarker, sizeof(sMarker), "%c.", (pStyle->uList == LIST_LOWER ? 'a' : 'A') + iNumber - 1);
		}
	}
	const int iLength = strlen(sMarker);
	char *sText = (char *)this->pDocument->Allocate(iLength + 1);
	LAYOUTITEM *pItem = sText ? this->Add(ITEM_TEXT, pNode, pStyle) : NULL;
	if(pItem)
	{
		strcpy(sText, sMarker);
		pItem->uScale = pStyle->Scale();
		pItem->pText = sText;
		pItem->iLength = iLength;
		pItem->iWidth = iLength * CHAR_WIDTH * pItem->uScale;
		pItem->iHeight = LINE_HEIGHT * pItem->uScale;
		pItem->iX = pFlow->iLeft - pItem->iWidth - MARKER_GAP;
		pItem->iX = (pItem->iX < 0) ? 0 : pItem->iX;
		pItem->iY = pFlow->iY;
	}
}

void Layout::Block(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink)
{
	const STYLE *pStyle = pNode->pStyle;
	pFlow->iMargin = Larger(pFlow->iMargin, pStyle->iMargin[SIDE_TOP]);
	if(HtmlDocument::Attribute(pNode, "id"))
	{
		LAYOUTITEM *pItem = this->Add(ITEM_ANCHOR, pNode, pStyle);
		if(pItem)
		{
			pItem->iX = pFlow->iLeft;
			pItem->iY = pFlow->iY + pFlow->iMargin;
		}
	}
	if(pNode->uTag == TAG_TABLE && pStyle->uDisplay == DISPLAY_TABLE)
	{
		this->Table(pNode, pFlow, pLink);
		pFlow->iMargin = pStyle->iMargin[SIDE_BOTTOM];
		return;
	}

	//The room for it, and where it goes when it does not use all of that.
	int iLeft = pFlow->iLeft + pStyle->iMargin[SIDE_LEFT];
	int iRight = pFlow->iRight - pStyle->iMargin[SIDE_RIGHT];
	const int iRoom = iRight - iLeft;
	const int iExtra = pStyle->iPadding[SIDE_LEFT] + pStyle->iPadding[SIDE_RIGHT] + pStyle->uBorder[SIDE_LEFT] + pStyle->uBorder[SIDE_RIGHT];
	int iWidth = (pStyle->iWidth >= 0) ? pStyle->iWidth + iExtra : CSS_IS_PERCENT(pStyle->iWidth) ? iRoom * CSS_TO_PERCENT(pStyle->iWidth) / 100 : iRoom;
	if(pNode->uTag == TAG_HR && pStyle->iWidth == CSS_AUTO)
	{
		const int iPercent = HtmlDocument::Number(pNode, "width", 0);
		const char *sWidth = HtmlDocument::Attribute(pNode, "width");
		iWidth = !iPercent ? iRoom : (IndexOf(sWidth, '%') >= 0) ? iRoom * iPercent / 100 : iPercent;
	}
	const int iMost = (pStyle->iMaxWidth >= 0) ? pStyle->iMaxWidth + iExtra : CSS_IS_PERCENT(pStyle->iMaxWidth) ? iRoom * CSS_TO_PERCENT(pStyle->iMaxWidth) / 100 : iRoom;
	iWidth = (iWidth > iMost) ? iMost : iWidth;
	iWidth = (iWidth > iRoom || iWidth < 0) ? iRoom : iWidth; //Wider than the window is no use here.
	if(iWidth < iRoom)
	{
		const bool bCenter = pStyle->bMarginAuto || (pNode->uTag == TAG_HR && pStyle->uAlign != TEXTALIGN_RIGHT && !HtmlDocument::Attribute(pNode, "align"))
			|| (pNode->uTag == TAG_HR && pStyle->uAlign == TEXTALIGN_CENTER);
		iLeft += bCenter ? (iRoom - iWidth) / 2 : 0;
		iRight = iLeft + iWidth;
	}

	if(pNode->uTag == TAG_HR)
	{
		this->EndMargin(pFlow);
		LAYOUTITEM *pItem = this->Add(ITEM_RULE, pNode, pStyle);
		if(pItem)
		{
			const int iSize = HtmlDocument::Number(pNode, "size", 2);
			pItem->iX = iLeft;
			pItem->iY = pFlow->iY;
			pItem->iWidth = iWidth;
			pItem->iHeight = (iSize < 1) ? 1 : (iSize > 50) ? 50 : iSize;
			pFlow->iY += pItem->iHeight;
		}
		pFlow->iMargin = pStyle->iMargin[SIDE_BOTTOM];
		return;
	}

	const bool bBorder = pStyle->uBorder[SIDE_TOP] || pStyle->uBorder[SIDE_RIGHT] || pStyle->uBorder[SIDE_BOTTOM] || pStyle->uBorder[SIDE_LEFT];
	const bool bBack = pStyle->uBack != NO_COLOR && pNode->uTag != TAG_BODY && pNode->uTag != TAG_HTML; //That is the color of the whole page.
	if(bBorder || bBack || pStyle->iPadding[SIDE_TOP] || pStyle->uDisplay == DISPLAY_LISTITEM)
	{
		this->EndMargin(pFlow);
	}
	const int iTop = pFlow->iY;
	int iBack = -1, iLines = -1;
	if(bBack && this->Add(ITEM_BOX, pNode, pStyle))
	{
		iBack = this->iCount - 1;
	}
	if(bBorder && this->Add(ITEM_BORDER, pNode, pStyle))
	{
		iLines = this->iCount - 1;
	}

	FLOW Flow;
	memset(&Flow, 0, sizeof(Flow));
	Flow.iFirst = -1;
	Flow.iLeft = iLeft + pStyle->iPadding[SIDE_LEFT] + pStyle->uBorder[SIDE_LEFT];
	Flow.iRight = Larger(iRight - pStyle->iPadding[SIDE_RIGHT] - pStyle->uBorder[SIDE_RIGHT], Flow.iLeft + 1);
	Flow.iY = pFlow->iY + pStyle->iPadding[SIDE_TOP] + pStyle->uBorder[SIDE_TOP];
	Flow.iMargin = pFlow->iMargin;
	if(pStyle->uDisplay == DISPLAY_LISTITEM && pNode->pParent)
	{
		this->Marker(pNode, &Flow);
	}
	if(pNode->uTag == TAG_FRAME || pNode->uTag == TAG_IFRAME)
	{
		this->Inline(pNode, &Flow, pLink);
	}
	else{
		this->Inside(pNode, &Flow, pLink);
	}
	this->EndLine(&Flow, pStyle->uAlign);

	if(bBorder || bBack || pStyle->iPadding[SIDE_BOTTOM])
	{
		this->EndMargin(&Flow);
	}
	pFlow->iY = Flow.iY + pStyle->iPadding[SIDE_BOTTOM] + pStyle->uBorder[SIDE_BOTTOM];
	if(pStyle->iHeight > 0 && pStyle->iHeight < 5000 && pFlow->iY - iTop < pStyle->iHeight)
	{
		pFlow->iY = iTop + pStyle->iHeight;
	}
	pFlow->iMargin = Larger(Flow.iMargin, pStyle->iMargin[SIDE_BOTTOM]);
	for(int iBox = 0; iBox < 2; iBox++)
	{
		const int iItem = iBox ? iLines : iBack;
		if(iItem >= 0)
		{
			LAYOUTITEM *pItem = &this->pItems[iItem];
			pItem->iX = iLeft;
			pItem->iY = iTop;
			pItem->iWidth = iRight - iLeft;
			pItem->iHeight = pFlow->iY - iTop;
			pItem->uBack = pStyle->uBack;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Layout::MeasureEnd(MEASURE *pMeasure)
{
	pMeasure->iMax = Larger(pMeasure->iMax, pMeasure->iLine);
	pMeasure->iMin = Larger(pMeasure->iMin, pMeasure->iWord);
	pMeasure->iLine = 0;
	pMeasure->iWord = 0;
}

void Layout::MeasureThing(MEASURE *pMeasure, int iWidth)
{
	pMeasure->iLine += iWidth;
	pMeasure->iWord = iWidth;
	pMeasure->iMin = Larger(pMeasure->iMin, iWidth);
}

//pMin is the longest word or picture, pMax the longest line when there is all the room it wants. Both without the
//	margin of the element itself, but with its padding. They are kept until the next Run(): tables in tables ask often.
void Layout::Measure(HTMLNODE *pNode, int *pMin, int *pMax)
{
	if(pNode->uMeasured != this->uRun)
	{
		const STYLE *pStyle = pNode->pStyle;
		const int iExtra = pStyle->iPadding[SIDE_LEFT] + pStyle->iPadding[SIDE_RIGHT] + pStyle->uBorder[SIDE_LEFT] + pStyle->uBorder[SIDE_RIGHT];
		int iMin = 0, iMax = 0;
		if(pStyle->uDisplay == DISPLAY_TABLE)
		{
			GRID Grid;
			if(this->MakeGrid(pNode, &Grid))
			{
				iMin = iMax = Grid.iSpacing * (Grid.iColumns + 1);
				for(int iColumn = 0; iColumn < Grid.iColumns; iColumn++)
				{
					iMin += Grid.pMin[iColumn];
					iMax += Grid.pMax[iColumn];
				}
			}
			FreeGrid(&Grid);
		}
		else{
			MEASURE Inside;
			memset(&Inside, 0, sizeof(Inside));
			this->MeasureInside(pNode, &Inside);
			MeasureEnd(&Inside);
			iMin = Inside.iMin;
			iMax = Inside.iMax;
		}
		if(pStyle->iWidth >= 0 && pStyle->uDisplay != DISPLAY_CELL)
		{
			iMax = Larger(pStyle->iWidth, iMin);
			iMin = (pStyle->uDisplay == DISPLAY_TABLE) ? iMax : iMin;
		}
		pNode->iMinWidth = iMin + iExtra;
		pNode->iMaxWidth = Larger(iMin, iMax) + iExtra;
		pNode->uMeasured = this->uRun;
	}
	*pMin = pNode->iMinWidth;
	*pMax = pNode->iMaxWidth;
}

void Layout::MeasureInside(HTMLNODE *pNode, MEASURE *pMeasure)
{
	for(HTMLNODE *pChild = pNode->pFirst; pChild; pChild = pChild->pNext)
	{
		if(pChild->uTag == TAG_NONE)
		{
			const STYLE *pStyle = pNode->pStyle;
			const int iChar = CHAR_WIDTH * pStyle->Scale();
			for(const char *pText = pChild->sText; *pText; pText++)
			{
				if(*pText == '\n' && pStyle->bPre)
				{
					MeasureEnd(pMeasure);
				}
				else if(IsSpace(*pText) && !pStyle->bPre && !pStyle->bNoWrap)
				{
					pMeasure->iMin = Larger(pMeasure->iMin, pMeasure->iWord);
					pMeasure->iWord = 0;
					pMeasure->iLine += pMeasure->iLine ? iChar : 0;
				}
				else{
					const int iChars = (*pText == '\t') ? TAB_SIZE : 1;
					pMeasure->iWord += iChar * iChars;
					pMeasure->iLine += iChar * iChars;
				}
			}
			continue;
		}
		const STYLE *pStyle = pChild->pStyle;
		if(pStyle->uDisplay == DISPLAY_NONE)
		{
			continue;
		}
		if(pStyle->uDisplay != DISPLAY_INLINE)
		{
			int iMin, iMax;
			MeasureEnd(pMeasure);
			this->Measure(pChild, &iMin, &iMax);
			const int iMargins = pStyle->iMargin[SIDE_LEFT] + pStyle->iMargin[SIDE_RIGHT];
			pMeasure->iMin = Larger(pMeasure->iMin, iMin + iMargins);
			pMeasure->iMax = Larger(pMeasure->iMax, iMax + iMargins);
			continue;
		}
		int iWidth, iHeight;
		switch(pChild->uTag)
		{
			case TAG_BR:
				MeasureEnd(pMeasure);
				break;
			case TAG_INPUT:
			case TAG_SELECT:
			case TAG_TEXTAREA:
			case TAG_BUTTON:
				if(this->pSizes->FieldSize(pChild, &iWidth, &iHeight))
				{
					this->MeasureThing(pMeasure, iWidth);
				}
				break;
			case TAG_IMG:
				if(this->ImageBox(pChild, this->iViewWidth, &iWidth, &iHeight))
				{
					this->MeasureThing(pMeasure, iWidth);
				}
				else{
					TextBuffer Text;
					this->Label(pChild, &Text);
					this->MeasureThing(pMeasure, Text.Length() * CHAR_WIDTH);
				}
				break;
			default:
				this->MeasureInside(pChild, pMeasure);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

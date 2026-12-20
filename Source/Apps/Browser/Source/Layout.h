////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_LAYOUT_H_
#define _BROWSER_LAYOUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Layout: gives everything of a document a place, for a page of a width. The result is a list of items in the order in
        which they are drawn, with their places on the page. The styles have to be there, see Css.h.
    Blocks are under each other, and text, pictures and fields fill lines. Tables get columns as wide as what is in them
        needs. Nothing floats or is placed at a position: such pages are only longer than they should be.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Painter.h"
#include "Css.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

inline int Larger(int iA, int iB) { return (iA > iB) ? iA : iB; }

#define ITEM_TEXT		0
#define ITEM_BOX		1	//A background, uBack.
#define ITEM_BORDER		2	//The lines of pStyle->uBorder, or one around it if there is no style.
#define ITEM_IMAGE		3
#define ITEM_FIELD		4	//A control of a form.
#define ITEM_RULE		5	//<hr>
#define ITEM_ANCHOR		6	//Nothing to see: where an element with a name starts.

struct LAYOUTITEM {
	byte uType;				//ITEM_*
	byte uScale;			//Of ITEM_TEXT, how many times the size of the font.
	short iShift;			//Of ITEM_TEXT, down from the line, for <sub> and <sup>.
	int iX;
	int iY;
	int iWidth;
	int iHeight;
	uint uBack;				//NO_COLOR for none.
	const char *pText;
	int iLength;
	const STYLE *pStyle;
	HTMLNODE *pNode;		//The element, or the text.
	HTMLNODE *pLink;		//The <a> that it is in, NULL for none.
};

//The sizes of what the layout does not know itself.
class LayoutSizes {

public:
	virtual ~LayoutSizes(void) {}

	//The pixels of the picture of an <img>. False if it is not there (yet).
	virtual bool ImageSize(HTMLNODE *pNode, int *pWidth, int *pHeight) = 0;
	//The size of the control of an <input>, <select>, <button> or <textarea>. False if it has none, like a hidden one.
	virtual bool FieldSize(HTMLNODE *pNode, int *pWidth, int *pHeight) = 0;
};

class Layout {

public:
	Layout(void);
	~Layout(void);

	bool Run(HtmlDocument *pDocument, LayoutSizes *pSizes, int iWidth);	//False without memory.

	int Count(void) const { return this->iCount; }
	const LAYOUTITEM *Item(int iItem) const { return &this->pItems[iItem]; }
	int Width(void) const { return this->iPageWidth; }		//Can be more than the width that was asked.
	int Height(void) const { return this->iPageHeight; }
	int FindAnchor(const char *sName) const;				//Its y, -1 if there is none.

private:
	//The place where the next thing goes: between iLeft and iRight, from iY. One for the page and one for each cell.
	struct FLOW {
		int iLeft;
		int iRight;
		int iY;
		int iMargin;		//Below the block before. The margins of two blocks are one, the larger.
		int iX;				//In the line, which starts at iFirst.
		int iFirst;			//-1: there is no line.
		bool bSpace;		//A space comes before the next word.
		int iIndent;		//Of the first item of the line, which is at the right of the marker of a list.
	};

	struct CELL {
		HTMLNODE *pNode;
		int iRow;
		int iColumn;
		int iColumns;
		int iRows;
		int iItems;			//Its first item, and after the last.
		int iItemsEnd;
		int iHeight;
	};

	struct GRID {
		CELL *pCells;
		int iCells;
		int iCellSize;
		int iColumns;
		int iRows;
		int *pMin;			//Of each column.
		int *pMax;
		int *pPercent;		//0 if it is not given.
		int *pWidth;
		int iSpacing;
		int iPadding;
		int iBorder;		//The old attribute: 0 or 1 pixel around the cells.
	};

	struct MEASURE {
		int iLine;			//The line so far.
		int iWord;			//The word so far.
		int iMin;
		int iMax;
	};

	Layout(const Layout &);
	Layout &operator=(const Layout &);

	LAYOUTITEM *Add(uint uType, HTMLNODE *pNode, const STYLE *pStyle);	//NULL without memory.
	void Move(int iFirst, int iEnd, int iX, int iY);

	void Inside(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink);		//The children of an element.
	void Inline(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink);
	void Text(HTMLNODE *pNode, const STYLE *pStyle, FLOW *pFlow, HTMLNODE *pLink);
	void Word(HTMLNODE *pNode, const STYLE *pStyle, FLOW *pFlow, HTMLNODE *pLink, const char *pText, int iLength);
	void Block(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink);
	void Thing(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink, uint uType, int iWidth, int iHeight);
	void Table(HTMLNODE *pNode, FLOW *pFlow, HTMLNODE *pLink);
	void Marker(HTMLNODE *pNode, FLOW *pFlow);
	bool ImageBox(HTMLNODE *pNode, int iRoom, int *pWidth, int *pHeight);	//False: its text is displayed instead.
	void Label(HTMLNODE *pNode, TextBuffer *pOut);							//The text of a picture or a frame.
	void StartLine(FLOW *pFlow);
	void EndLine(FLOW *pFlow, uint uAlign);
	void EndMargin(FLOW *pFlow);											//What comes next is below it.
	static uint LineAlign(HTMLNODE *pNode);

	bool MakeGrid(HTMLNODE *pTable, GRID *pGrid);
	void AddRow(HTMLNODE *pRow, GRID *pGrid, int *pBusy);
	static void FreeGrid(GRID *pGrid);
	void ShareWidth(GRID *pGrid, int iRoom, int iWanted);
	int CellExtra(const GRID *pGrid, const HTMLNODE *pCell) const;

	void Measure(HTMLNODE *pNode, int *pMin, int *pMax);					//The widths that what is in it needs.
	void MeasureInside(HTMLNODE *pNode, MEASURE *pMeasure);
	void MeasureThing(MEASURE *pMeasure, int iWidth);
	static void MeasureEnd(MEASURE *pMeasure);

	HtmlDocument *pDocument;
	LayoutSizes *pSizes;
	uint uRun;				//Goes up, for uMeasured of the nodes.
	LAYOUTITEM *pItems;
	int iCount;
	int iSize;
	int iViewWidth;
	int iPageWidth;
	int iPageHeight;
	bool bFailed;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

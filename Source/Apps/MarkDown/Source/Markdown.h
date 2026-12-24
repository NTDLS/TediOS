////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWN_H_
#define _MARKDOWN_MARKDOWN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MarkdownDocument: reads Markdown, as on GitHub: headings, lists, tasks, quotes, code, tables, links and pictures. The simple tags of HTML
        for bold, links and pictures work too, the other ones are left out and their text stays.

    The result is a list of blocks in the order of the text. Those that hold others, like lists, have a block at their start and one at
        their end. The text of a block is spans, each with one style. Text for the font is in code page 437, addresses are UTF-8.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Blocks. The spans of the ones at the top are their text.
#define MDBLOCK_PARAGRAPH	0
#define MDBLOCK_HEADING		1	//iValue: 1 to 6.
#define MDBLOCK_CODE		2	//Each span is a line.
#define MDBLOCK_RULE		3
#define MDBLOCK_TABLE		4	//iValue: the columns, iCount: the rows with the head. That many MDBLOCK_CELL follow, row by row.
#define MDBLOCK_CELL		5	//iValue: MDALIGN_*.
#define MDBLOCK_QUOTE		6
#define MDBLOCK_QUOTE_END	7
#define MDBLOCK_LIST		8	//iValue: 1 when there is room between the items.
#define MDBLOCK_LIST_END	9
#define MDBLOCK_ITEM		10	//iValue: MDITEM_*. With MDITEM_NUMBER, its span is the number.
#define MDBLOCK_ITEM_END	11

#define MDITEM_BULLET		0
#define MDITEM_NUMBER		1
#define MDITEM_TASK			2	//Still to do.
#define MDITEM_DONE			3

#define MDALIGN_LEFT		0	//The same as TEXTALIGN_*.
#define MDALIGN_CENTER		1
#define MDALIGN_RIGHT		2

#define MDSTYLE_BOLD		0x01
#define MDSTYLE_ITALIC		0x02
#define MDSTYLE_CODE		0x04
#define MDSTYLE_STRIKE		0x08

#define MDSPAN_TEXT			0
#define MDSPAN_BREAK		1	//A new line.
#define MDSPAN_IMAGE		2	//Its text is for when there is no picture.

#define MD_MAX_COLUMNS		64	//Of a table.

typedef struct _tag_Markdown_Block {
	byte uType;
	int iValue;
	int iFirst;			//Its first span.
	int iCount;
} MDBLOCK;

typedef struct _tag_Markdown_Span {
	byte uType;
	byte uStyle;
	uint uText;			//Where it is in Text().
	int iLength;
	int iLink;			//For Address(), -1 if it is no link.
	int iImage;
} MDSPAN;

class MarkdownDocument {
public:
	MarkdownDocument(void);
	~MarkdownDocument(void);

	bool Parse(const char *pText, int iLength);		//False without memory: it is empty then.
	void Clear(void);

	int BlockCount(void) const { return this->iBlocks; }
	const MDBLOCK *Block(int iBlock) const { return &this->pBlocks[iBlock]; }
	int SpanCount(void) const { return this->iSpans; }
	const MDSPAN *Span(int iSpan) const { return &this->pSpans[iSpan]; }
	const char *Text(uint uText) const { return this->Letters.Text() + uText; }		//Not ended by a null.
	const char *Address(int iAddress) const { return this->Addresses.Text() + iAddress; }	//Of a link or a picture.

private:
	friend class MarkdownParser;

	MarkdownDocument(const MarkdownDocument &);
	MarkdownDocument &operator=(const MarkdownDocument &);

	MDBLOCK *pBlocks;
	int iBlocks;
	int iBlockCapacity;
	MDSPAN *pSpans;
	int iSpans;
	int iSpanCapacity;
	TextBuffer Letters;
	TextBuffer Addresses;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The line starts or ends code, like "```cpp". How many characters the fence has, or 0. *pChar is "`" or "~", *pInfo is where the text after
//	it starts. For the highlighter of the editor, too.
int MarkdownFence(const char *pLine, int iLength, char *pChar, int *pInfo);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

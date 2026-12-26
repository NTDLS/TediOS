////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWN_CPP_
#define _MARKDOWN_MARKDOWN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Markdown.h.

    First the lines become blocks. A quote or an item of a list is a list of lines again, without what is in front of them, so ParseBlocks()
        calls itself for it. Then the text of each block becomes spans: AddText() finds code, links and pictures, and Emphasis() pairs the
        * and _ that are left.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Markdown.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TAB_SIZE			4
#define CODE_INDENT			4			//Spaces in front of a line that make it code.
#define MAX_DEPTH			16			//Quotes and lists in each other. Deeper ones are text.
#define MAX_TEXT			32768		//Bytes of a paragraph that are searched for styles at once, so that no file takes too long.
#define MAX_LINK_TEXT		2000
#define MAX_FENCE			32
#define NAME_LISTS			256			//The names of links are in so many lists, to find them fast.
#define MAX_BRACKETS		32			//In each other in the address of a link.
#define HARD_BREAK			'\x01'		//Two spaces at the end of a line.

typedef struct _tag_Markdown_Line {
	const char *pText;
	int iLength;
} MDLINE;

//A run of * _ or ~ that can start or end a style.
typedef struct _tag_Markdown_Delimiter {
	int iSpan;
	char cChar;
	int iCount;			//Still to be paired.
	int iOriginal;
	bool bOpens;
	bool bCloses;
} DELIMITER;

//The start of an item of a list.
typedef struct _tag_Markdown_Marker {
	char cChar;			//"-", "*" or "+", "." or ")" after a number.
	int iNumber;		//-1 without one.
	int iContent;		//Where its text starts.
} MARKER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MarkdownParser {
public:
	MarkdownParser(MarkdownDocument *pDocument);
	~MarkdownParser(void);
	bool Run(const char *pText, int iLength);

private:
	//Blocks.
	void ParseBlocks(const MDLINE *pLines, int iCount, int iDepth);
	int Code(const MDLINE *pLines, int iCount, int iLine);
	int Fenced(const MDLINE *pLines, int iCount, int iLine);
	int Quote(const MDLINE *pLines, int iCount, int iLine, int iDepth);
	int List(const MDLINE *pLines, int iCount, int iLine, int iDepth);
	int Table(const MDLINE *pLines, int iCount, int iLine);
	int Paragraph(const MDLINE *pLines, int iCount, int iLine);
	void Item(const MARKER *pMarker, MDLINE *pLines, int iCount, int iDepth);
	void CodeLine(const char *pText, int iLength);
	int AddBlock(uint uType, int iValue);
	void EndBlock(int iBlock);				//Its spans are all there.

	//Text.
	void AddInline(const char *pText, int iLength, uint uStyle);
	void AddText(const char *pText, int iLength, int iLink);
	int Escape(const char *pText, int iLength, int iPos);
	int CodeSpan(const char *pText, int iLength, int iPos, int iLink);
	int Link(const char *pText, int iLength, int iPos, int iLink);
	int Tag(const char *pText, int iLength, int iPos, int *pLink);
	int BareAddress(const char *pText, int iLength, int iPos, int iLink);
	int Stars(const char *pText, int iLength, int iPos, int iLink);
	void Emphasis(int iFirst);
	void AddCharacter(uint uCode, int iLink);
	void AddLetters(const char *pText, int iLength, int iLink);	//As they are, in UTF-8.
	MDSPAN *AddSpan(uint uType, int iLink);
	void EndSpan(void) { this->bOpenSpan = false; }

	//Addresses.
	int AddAddress(const char *pText, int iLength);
	int AddRelative(const char *sStart, const char *pText, int iLength);
	void FindReferences(const MDLINE *pLines, int iCount);
	int FindReference(const char *pName, int iLength);

	template<class T> bool Grow(T **ppItems, int *pCapacity, int iCount);

	MarkdownDocument *pDoc;
	bool bFailed;			//No memory.
	bool bOpenSpan;			//The next letters go to the last span, when they have the same style.
	const char *pNoComment;	//No comment before this has an end. NULL: not known.
	uint uStyle;			//Of the tags that are open, and of the block.

	DELIMITER *pDelimiters;
	int iDelimiters;
	int iDelimiterCapacity;

	//"[name]: address"
	struct REFERENCE {
		const char *pName;
		int iNameLength;
		int iAddress;
		int iNext;			//In the same list, -1 after the last.
	};
	REFERENCE *pReferences;
	int iNameLists[NAME_LISTS];	//The first of each list, -1 for an empty one.
	int iReferences;
	int iReferenceCapacity;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Lines:

static int IndentOf(const MDLINE *pLine)
{
	int iIndent = 0;
	while(iIndent < pLine->iLength && pLine->pText[iIndent] == ' ')
	{
		iIndent++;
	}
	return iIndent;
}

static bool IsBlank(const MDLINE *pLine)
{
	return IndentOf(pLine) == pLine->iLength;
}

static MDLINE Without(const MDLINE *pLine, int iStart)
{
	MDLINE Rest;
	iStart = (iStart < pLine->iLength) ? iStart : pLine->iLength;
	Rest.pText = pLine->pText + iStart;
	Rest.iLength = pLine->iLength - iStart;
	return Rest;
}

static MDLINE Trimmed(const MDLINE *pLine)
{
	MDLINE Line = Without(pLine, IndentOf(pLine));
	while(Line.iLength > 0 && Line.pText[Line.iLength - 1] == ' ')
	{
		Line.iLength--;
	}
	return Line;
}

//The line starts or ends code, like "```cpp". How many characters the fence has, or 0. *pChar is "`" or "~", *pInfo is where the text after
//	it starts.
static int MarkdownFence(const char *pLine, int iLength, char *pChar, int *pInfo)
{
	int iPos = 0;
	while(iPos < iLength && iPos < CODE_INDENT && pLine[iPos] == ' ')
	{
		iPos++;
	}
	if(iPos == CODE_INDENT || iPos == iLength || (pLine[iPos] != '`' && pLine[iPos] != '~'))
	{
		return 0;
	}
	const char cChar = pLine[iPos];
	const int iStart = iPos;
	while(iPos < iLength && pLine[iPos] == cChar)
	{
		iPos++;
	}
	*pChar = cChar;
	*pInfo = iPos;
	const int iCount = iPos - iStart;
	for(; iPos < iLength && cChar == '`'; iPos++)
	{
		if(pLine[iPos] == '`')
		{
			return 0; //Code in a line of text.
		}
	}
	return (iCount >= 3) ? iCount : 0;
}

//The line ends the code that a fence of iCount characters started.
static bool EndsFence(const MDLINE *pLine, char cChar, int iCount)
{
	char cEnd;
	int iInfo;
	if(MarkdownFence(pLine->pText, pLine->iLength, &cEnd, &iInfo) < iCount || cEnd != cChar)
	{
		return false;
	}
	const MDLINE Rest = Without(pLine, iInfo);
	return IsBlank(&Rest);
}

//1 to 6, 0 if it is no heading. *pStart is where the text starts.
static int HeadingLevel(const MDLINE *pLine, int *pStart)
{
	int iPos = IndentOf(pLine);
	const int iFirst = iPos;
	while(iPos < pLine->iLength && pLine->pText[iPos] == '#')
	{
		iPos++;
	}
	const int iLevel = iPos - iFirst;
	if(iFirst >= CODE_INDENT || iLevel < 1 || iLevel > 6 || (iPos < pLine->iLength && pLine->pText[iPos] != ' '))
	{
		return 0;
	}
	*pStart = iPos;
	return iLevel;
}

//"---", "* * *" or "___"
static bool IsRule(const MDLINE *pLine)
{
	const MDLINE Line = Trimmed(pLine);
	if(IndentOf(pLine) >= CODE_INDENT || Line.iLength < 3 || (Line.pText[0] != '-' && Line.pText[0] != '*' && Line.pText[0] != '_'))
	{
		return false;
	}
	int iCount = 0;
	for(int iPos = 0; iPos < Line.iLength; iPos++)
	{
		if(Line.pText[iPos] != ' ' && Line.pText[iPos] != Line.pText[0])
		{
			return false;
		}
		iCount += (Line.pText[iPos] != ' ') ? 1 : 0;
	}
	return iCount >= 3;
}

//A line under a paragraph that makes it a heading: 1 for "===", 2 for "---", 0 for something else.
static int UnderlineLevel(const MDLINE *pLine)
{
	const MDLINE Line = Trimmed(pLine);
	if(IndentOf(pLine) >= CODE_INDENT || Line.iLength == 0 || (Line.pText[0] != '=' && Line.pText[0] != '-'))
	{
		return 0;
	}
	for(int iPos = 1; iPos < Line.iLength; iPos++)
	{
		if(Line.pText[iPos] != Line.pText[0])
		{
			return 0;
		}
	}
	return (Line.pText[0] == '=') ? 1 : 2;
}

static bool FindMarker(const MDLINE *pLine, MARKER *pMarker)
{
	const int iIndent = IndentOf(pLine);
	int iPos = iIndent;
	if(iIndent >= CODE_INDENT || iPos == pLine->iLength || IsRule(pLine))
	{
		return false;
	}
	pMarker->iNumber = -1;
	const int iFirst = iPos;
	int iNumber = 0;
	while(iPos < pLine->iLength && isdigit(pLine->pText[iPos]) && iPos - iFirst < 9)
	{
		iNumber = iNumber * 10 + pLine->pText[iPos++] - '0';
	}
	if(iPos == pLine->iLength)
	{
		return false;
	}
	const char cChar = pLine->pText[iPos];
	if(iPos > iFirst)
	{
		pMarker->iNumber = iNumber;
	}
	if((iPos > iFirst) ? (cChar != '.' && cChar != ')') : (cChar != '-' && cChar != '*' && cChar != '+'))
	{
		return false;
	}
	pMarker->cChar = cChar;
	iPos++;
	const MDLINE Rest = Without(pLine, iPos);
	const int iSpaces = IndentOf(&Rest);
	if(Rest.iLength > 0 && iSpaces == 0)
	{
		return false;
	}
	//More than four spaces: the item starts with code.
	pMarker->iContent = iPos + ((iSpaces == Rest.iLength || iSpaces > CODE_INDENT) ? 1 : iSpaces);
	return true;
}

//Where the "-->" of a comment ends, from iPos on. -1 if it does not end.
static int FindCommentEnd(const char *pText, int iLength, int iPos)
{
	for(; iPos + 3 <= iLength; iPos++)
	{
		if(strncmp(pText + iPos, "-->", 3) == 0)
		{
			return iPos + 3;
		}
	}
	return -1;
}

//A comment starts here and goes on in the next lines. One in a line is part of the text.
static bool StartsComment(const MDLINE *pLine)
{
	const MDLINE Line = Trimmed(pLine);
	return IndentOf(pLine) < CODE_INDENT && Line.iLength >= 4 && strncmp(Line.pText, "<!--", 4) == 0
		&& FindCommentEnd(Line.pText, Line.iLength, 4) < 0;
}

//Something else than text starts here, so a paragraph ends.
static bool StartsBlock(const MDLINE *pLine)
{
	const int iIndent = IndentOf(pLine);
	if(iIndent >= CODE_INDENT || iIndent == pLine->iLength)
	{
		return false;
	}
	int iAny;
	char cFence;
	MARKER Marker;
	if(pLine->pText[iIndent] == '>' || StartsComment(pLine) || HeadingLevel(pLine, &iAny) || IsRule(pLine) || MarkdownFence(pLine->pText, pLine->iLength, &cFence, &iAny))
	{
		return true;
	}
	if(!FindMarker(pLine, &Marker))
	{
		return false;
	}
	//Only a list with text, and one that starts at 1: a year at the start of a line is no list.
	const MDLINE Rest = Without(pLine, Marker.iContent);
	return !IsBlank(&Rest) && Marker.iNumber <= 1;
}

//The next cell of a row from *pPos, false after the last. A "|" at the start and the end of the row does not count.
static bool NextCell(const MDLINE *pRow, int *pPos, MDLINE *pCell)
{
	if(*pPos == 0 && pRow->iLength > 0 && pRow->pText[0] == '|')
	{
		*pPos = 1;
	}
	if(*pPos >= pRow->iLength)
	{
		return false;
	}
	int iEnd = *pPos;
	while(iEnd < pRow->iLength && pRow->pText[iEnd] != '|')
	{
		iEnd += (pRow->pText[iEnd] == '\\' && iEnd + 1 < pRow->iLength) ? 2 : 1;
	}
	MDLINE Cell;
	Cell.pText = pRow->pText + *pPos;
	Cell.iLength = iEnd - *pPos;
	*pCell = Trimmed(&Cell);
	*pPos = iEnd + 1;
	return true;
}

static int CountCells(const MDLINE *pRow)
{
	MDLINE Cell;
	int iPos = 0;
	int iCount = 0;
	while(NextCell(pRow, &iPos, &Cell))
	{
		iCount++;
	}
	return iCount;
}

//A table starts here: the next line is like "|---|:-:|", with as many cells. How many, 0 if it is none. pAlign gets MDALIGN_* of each.
static int TableColumns(const MDLINE *pLines, int iCount, int iLine, byte *pAlign)
{
	if(iLine + 1 >= iCount || IndentOf(&pLines[iLine]) >= CODE_INDENT || IndentOf(&pLines[iLine + 1]) >= CODE_INDENT)
	{
		return 0;
	}
	const MDLINE Under = Trimmed(&pLines[iLine + 1]);
	bool bBar = false;
	for(int iPos = 0; iPos < Under.iLength; iPos++)
	{
		const char cChar = Under.pText[iPos];
		bBar |= cChar == '|';
		if(cChar != '|' && cChar != '-' && cChar != ':' && cChar != ' ')
		{
			return 0;
		}
	}
	const MDLINE Head = Trimmed(&pLines[iLine]);
	const int iColumns = bBar ? CountCells(&Under) : 0;
	if(iColumns == 0 || iColumns > MD_MAX_COLUMNS || CountCells(&Head) != iColumns)
	{
		return 0;
	}
	MDLINE Cell;
	int iPos = 0;
	for(int iColumn = 0; NextCell(&Under, &iPos, &Cell); iColumn++)
	{
		if(Cell.iLength == 0)
		{
			return 0;
		}
		const bool bLeft = Cell.pText[0] == ':';
		const bool bRight = Cell.pText[Cell.iLength - 1] == ':';
		if(Cell.iLength <= (bLeft ? 1 : 0))
		{
			return 0;
		}
		pAlign[iColumn] = bRight ? (bLeft ? MDALIGN_CENTER : MDALIGN_RIGHT) : MDALIGN_LEFT;
	}
	return iColumns;
}

//"[name]: address". *pName is the name, *pAddress the address.
static bool IsReference(const MDLINE *pLine, MDLINE *pName, MDLINE *pAddress)
{
	const MDLINE Line = Trimmed(pLine);
	if(IndentOf(pLine) >= CODE_INDENT || Line.iLength < 5 || Line.pText[0] != '[' || Line.pText[1] == '^')
	{
		return false;
	}
	int iEnd = 1;
	while(iEnd < Line.iLength && Line.pText[iEnd] != ']')
	{
		iEnd++;
	}
	if(iEnd == 1 || iEnd + 1 >= Line.iLength || Line.pText[iEnd + 1] != ':')
	{
		return false;
	}
	pName->pText = Line.pText + 1;
	pName->iLength = iEnd - 1;
	MDLINE Rest = Without(&Line, iEnd + 2);
	Rest = Trimmed(&Rest);
	int iLength = 0;
	while(iLength < Rest.iLength && Rest.pText[iLength] != ' ')
	{
		iLength++;
	}
	const bool bAngles = iLength >= 2 && Rest.pText[0] == '<' && Rest.pText[iLength - 1] == '>';
	pAddress->pText = Rest.pText + (bAngles ? 1 : 0);
	pAddress->iLength = iLength - (bAngles ? 2 : 0);
	return iLength > 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MarkdownDocument::MarkdownDocument(void)
{
	this->pBlocks = NULL;
	this->iBlocks = 0;
	this->iBlockCapacity = 0;
	this->pSpans = NULL;
	this->iSpans = 0;
	this->iSpanCapacity = 0;
}

MarkdownDocument::~MarkdownDocument(void)
{
	free(this->pBlocks);
	free(this->pSpans);
}

void MarkdownDocument::Clear(void)
{
	this->iBlocks = 0;
	this->iSpans = 0;
	this->Letters.Clear();
	this->Addresses.Clear();
}

bool MarkdownDocument::Parse(const char *pText, int iLength)
{
	this->Clear();
	MarkdownParser Parser(this);
	if(!Parser.Run(pText, iLength))
	{
		this->Clear();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MarkdownParser::MarkdownParser(MarkdownDocument *pDocument)
{
	this->pDoc = pDocument;
	this->bFailed = false;
	this->bOpenSpan = false;
	this->pNoComment = NULL;
	this->uStyle = 0;
	this->pDelimiters = NULL;
	this->iDelimiters = 0;
	this->iDelimiterCapacity = 0;
	this->pReferences = NULL;
	this->iReferences = 0;
	this->iReferenceCapacity = 0;
	for(int iList = 0; iList < NAME_LISTS; iList++)
	{
		this->iNameLists[iList] = -1;
	}
}

MarkdownParser::~MarkdownParser(void)
{
	free(this->pDelimiters);
	free(this->pReferences);
}

//Makes room for one more item.
template<class T> bool MarkdownParser::Grow(T **ppItems, int *pCapacity, int iCount)
{
	if(iCount < *pCapacity)
	{
		return true;
	}
	const int iNew = *pCapacity ? *pCapacity * 2 : 64;
	T *pNew = (T *)realloc(*ppItems, iNew * sizeof(T));
	if(!pNew)
	{
		this->bFailed = true;
		return false;
	}
	*ppItems = pNew;
	*pCapacity = iNew;
	return true;
}

bool MarkdownParser::Run(const char *pText, int iLength)
{
	if(iLength >= 3 && memcmp((void *)pText, (void *)"\xEF\xBB\xBF", 3) == 0)
	{
		pText += 3; //The mark of UTF-8 that some editors write.
		iLength -= 3;
	}

	//The lines, with spaces for the tabs.
	int iLines = 1;
	int iTabs = 0;
	for(int iPos = 0; iPos < iLength; iPos++)
	{
		iLines += (pText[iPos] == '\n') ? 1 : 0;
		iTabs += (pText[iPos] == '\t') ? 1 : 0;
	}
	char *pExpanded = (char *)malloc(iLength + iTabs * (TAB_SIZE - 1) + 1);
	MDLINE *pLines = (MDLINE *)malloc(iLines * sizeof(MDLINE));
	if(!pExpanded || !pLines)
	{
		free(pExpanded);
		free(pLines);
		return false;
	}
	char *pOut = pExpanded;
	char *pStart = pExpanded;
	int iLine = 0;
	for(int iPos = 0; iPos <= iLength; iPos++)
	{
		if(iPos == iLength || pText[iPos] == '\n')
		{
			pLines[iLine].pText = pStart;
			pLines[iLine++].iLength = pOut - pStart;
			pStart = pOut;
		}
		else if(pText[iPos] == '\t')
		{
			do
			{
				*pOut++ = ' ';
			} while((pOut - pStart) % TAB_SIZE);
		}
		else if(pText[iPos] != '\r')
		{
			*pOut++ = pText[iPos] ? pText[iPos] : ' ';
		}
	}

	this->FindReferences(pLines, iLines);
	this->ParseBlocks(pLines, iLines, 0);
	free(pExpanded);
	free(pLines);
	return !this->bFailed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Blocks:

int MarkdownParser::AddBlock(uint uType, int iValue)
{
	if(!this->Grow(&this->pDoc->pBlocks, &this->pDoc->iBlockCapacity, this->pDoc->iBlocks))
	{
		return -1;
	}
	MDBLOCK *pBlock = &this->pDoc->pBlocks[this->pDoc->iBlocks];
	pBlock->uType = (byte)uType;
	pBlock->iValue = iValue;
	pBlock->iFirst = this->pDoc->iSpans;
	pBlock->iCount = 0;
	this->EndSpan();
	return this->pDoc->iBlocks++;
}

void MarkdownParser::EndBlock(int iBlock)
{
	if(iBlock >= 0)
	{
		this->pDoc->pBlocks[iBlock].iCount = this->pDoc->iSpans - this->pDoc->pBlocks[iBlock].iFirst;
	}
	this->EndSpan();
}

//iDepth: how many quotes and lists the lines are in.
void MarkdownParser::ParseBlocks(const MDLINE *pLines, int iCount, int iDepth)
{
	int iLine = 0;
	while(iLine < iCount && !this->bFailed)
	{
		const MDLINE *pLine = &pLines[iLine];
		const int iIndent = IndentOf(pLine);
		const char cFirst = (iIndent < pLine->iLength) ? pLine->pText[iIndent] : '\0';
		int iStart;
		char cFence;
		MARKER Marker;
		MDLINE Name;
		MDLINE Address;
		if(cFirst == '\0')
		{
			iLine++;
		}
		else if(iIndent >= CODE_INDENT)
		{
			iLine = this->Code(pLines, iCount, iLine);
		}
		else if(StartsComment(pLine))
		{
			for(iLine++; iLine < iCount && FindCommentEnd(pLines[iLine].pText, pLines[iLine].iLength, 0) < 0; iLine++)
			{
			}
			iLine++;
		}
		else if(MarkdownFence(pLine->pText, pLine->iLength, &cFence, &iStart))
		{
			iLine = this->Fenced(pLines, iCount, iLine);
		}
		else if(HeadingLevel(pLine, &iStart))
		{
			//The # at the end are not part of the text.
			const int iBlock = this->AddBlock(MDBLOCK_HEADING, HeadingLevel(pLine, &iStart));
			MDLINE Text = Without(pLine, iStart);
			Text = Trimmed(&Text);
			int iEnd = Text.iLength;
			while(iEnd > 0 && Text.pText[iEnd - 1] == '#')
			{
				iEnd--;
			}
			Text.iLength = (iEnd == 0 || Text.pText[iEnd - 1] == ' ') ? iEnd : Text.iLength;
			Text = Trimmed(&Text);
			this->AddInline(Text.pText, Text.iLength, 0);
			this->EndBlock(iBlock);
			iLine++;
		}
		else if(IsRule(pLine))
		{
			this->AddBlock(MDBLOCK_RULE, 0);
			iLine++;
		}
		else if(cFirst == '>' && iDepth < MAX_DEPTH)
		{
			iLine = this->Quote(pLines, iCount, iLine, iDepth);
		}
		else if(iDepth < MAX_DEPTH && FindMarker(pLine, &Marker))
		{
			iLine = this->List(pLines, iCount, iLine, iDepth);
		}
		else if(IsReference(pLine, &Name, &Address))
		{
			iLine++;
		}
		else{
			const int iNext = this->Table(pLines, iCount, iLine);
			iLine = (iNext > iLine) ? iNext : this->Paragraph(pLines, iCount, iLine);
		}
	}
}

void MarkdownParser::CodeLine(const char *pText, int iLength)
{
	this->EndSpan();
	this->uStyle = MDSTYLE_CODE;
	if(this->AddSpan(MDSPAN_TEXT, -1))
	{
		this->AddLetters(pText, iLength, -1);
	}
	this->uStyle = 0;
	this->EndSpan();
}

//Lines with four spaces in front of them.
int MarkdownParser::Code(const MDLINE *pLines, int iCount, int iLine)
{
	int iEnd = iLine;
	for(int iNext = iLine; iNext < iCount && (IndentOf(&pLines[iNext]) >= CODE_INDENT || IsBlank(&pLines[iNext])); iNext++)
	{
		iEnd = IsBlank(&pLines[iNext]) ? iEnd : iNext + 1;
	}
	const int iBlock = this->AddBlock(MDBLOCK_CODE, 0);
	for(; iLine < iEnd; iLine++)
	{
		const MDLINE Line = Without(&pLines[iLine], CODE_INDENT);
		this->CodeLine(Line.pText, Line.iLength);
	}
	this->EndBlock(iBlock);
	return iEnd;
}

int MarkdownParser::Fenced(const MDLINE *pLines, int iCount, int iLine)
{
	char cFence;
	int iInfo;
	const int iFence = MarkdownFence(pLines[iLine].pText, pLines[iLine].iLength, &cFence, &iInfo);
	const int iIndent = IndentOf(&pLines[iLine]);
	const int iBlock = this->AddBlock(MDBLOCK_CODE, 0);
	for(iLine++; iLine < iCount && !EndsFence(&pLines[iLine], cFence, iFence); iLine++)
	{
		const int iSpaces = IndentOf(&pLines[iLine]);
		const MDLINE Line = Without(&pLines[iLine], (iSpaces < iIndent) ? iSpaces : iIndent);
		this->CodeLine(Line.pText, Line.iLength);
	}
	this->EndBlock(iBlock);
	return (iLine < iCount) ? iLine + 1 : iLine;
}

//A paragraph in a quote goes on in lines without the ">".
int MarkdownParser::Quote(const MDLINE *pLines, int iCount, int iLine, int iDepth)
{
	int iEnd = iLine;
	while(iEnd < iCount && !IsBlank(&pLines[iEnd]))
	{
		const int iIndent = IndentOf(&pLines[iEnd]);
		if((iIndent >= CODE_INDENT || pLines[iEnd].pText[iIndent] != '>') && StartsBlock(&pLines[iEnd]))
		{
			break;
		}
		iEnd++;
	}
	MDLINE *pInside = (MDLINE *)malloc((iEnd - iLine) * sizeof(MDLINE));
	if(!pInside)
	{
		this->bFailed = true;
		return iEnd;
	}
	int iInside = 0;
	for(; iLine < iEnd; iLine++)
	{
		const int iIndent = IndentOf(&pLines[iLine]);
		MDLINE Line = pLines[iLine];
		if(iIndent < CODE_INDENT && Line.pText[iIndent] == '>')
		{
			Line = Without(&Line, iIndent + 1);
			Line = Without(&Line, (Line.iLength > 0 && Line.pText[0] == ' ') ? 1 : 0);
		}
		pInside[iInside++] = Line;
	}
	this->AddBlock(MDBLOCK_QUOTE, 0);
	this->ParseBlocks(pInside, iInside, iDepth + 1);
	this->AddBlock(MDBLOCK_QUOTE_END, 0);
	free(pInside);
	return iEnd;
}

void MarkdownParser::Item(const MARKER *pMarker, MDLINE *pLines, int iCount, int iDepth)
{
	int iKind = (pMarker->iNumber >= 0) ? MDITEM_NUMBER : MDITEM_BULLET;
	if(iCount > 0 && pLines[0].iLength >= 4 && pLines[0].pText[0] == '[' && pLines[0].pText[2] == ']' && pLines[0].pText[3] == ' '
		&& (pLines[0].pText[1] == ' ' || ToLower(pLines[0].pText[1]) == 'x'))
	{
		iKind = (pLines[0].pText[1] == ' ') ? MDITEM_TASK : MDITEM_DONE;
		pLines[0] = Without(&pLines[0], 4);
	}
	const int iBlock = this->AddBlock(MDBLOCK_ITEM, iKind);
	if(iKind == MDITEM_NUMBER)
	{
		char sNumber[16];
		snprintf(sNumber, sizeof(sNumber), "%d%c", pMarker->iNumber, pMarker->cChar);
		this->AddLetters(sNumber, strlen(sNumber), -1);
	}
	this->EndBlock(iBlock);
	this->ParseBlocks(pLines, iCount, iDepth + 1);
	this->AddBlock(MDBLOCK_ITEM_END, 0);
}

int MarkdownParser::List(const MDLINE *pLines, int iCount, int iLine, int iDepth)
{
	MARKER First;
	FindMarker(&pLines[iLine], &First);
	int iNumber = First.iNumber;
	const int iList = this->AddBlock(MDBLOCK_LIST, 0);
	MDLINE *pInside = (MDLINE *)malloc((iCount - iLine) * sizeof(MDLINE));
	this->bFailed |= pInside == NULL;
	bool bLoose = false;
	while(iLine < iCount && !this->bFailed)
	{
		MARKER Marker;
		if(!FindMarker(&pLines[iLine], &Marker) || Marker.cChar != First.cChar || (Marker.iNumber >= 0) != (First.iNumber >= 0))
		{
			break;
		}

		//The lines of the item are as far to the right as its text. A paragraph can go on in lines that are not.
		int iInside = 0;
		int iUsed = 1;			//Without the empty lines at the end.
		pInside[iInside++] = Without(&pLines[iLine++], Marker.iContent);
		bool bBlank = false;
		for(; iLine < iCount; iLine++)
		{
			const MDLINE *pLine = &pLines[iLine];
			MARKER Next;
			if(IsBlank(pLine))
			{
				if(iInside == 1 && IsBlank(&pInside[0]))
				{
					break; //An empty item has no text after an empty line.
				}
				bBlank = true;
				pInside[iInside++] = Without(pLine, pLine->iLength);
				continue;
			}
			if(IndentOf(pLine) >= Marker.iContent)
			{
				pInside[iInside] = Without(pLine, Marker.iContent);
				if(bBlank && IndentOf(&pInside[iInside]) <= 1 && !FindMarker(&pInside[iInside], &Next))
				{
					bLoose = true;
				}
				iInside++;
			}
			else if(bBlank || StartsBlock(pLine) || FindMarker(pLine, &Next))
			{
				break;
			}
			else{
				pInside[iInside++] = Without(pLine, IndentOf(pLine));
			}
			bBlank = false;
			iUsed = iInside;
		}
		Marker.iNumber = iNumber;
		iNumber += (iNumber >= 0) ? 1 : 0;	//Numbers go on from the first, whatever is written.
		this->Item(&Marker, pInside, iUsed, iDepth);

		//An empty line between two items: all of them get room.
		while(iLine < iCount && IsBlank(&pLines[iLine]))
		{
			bBlank = true;
			iLine++;
		}
		MARKER Next;
		if(bBlank && iLine < iCount && FindMarker(&pLines[iLine], &Next) && Next.cChar == First.cChar)
		{
			bLoose = true;
		}
	}
	free(pInside);
	if(iList >= 0)
	{
		this->pDoc->pBlocks[iList].iValue = bLoose ? 1 : 0;
	}
	this->AddBlock(MDBLOCK_LIST_END, 0);
	return iLine;
}

//The line after the table, or iLine if there is none.
int MarkdownParser::Table(const MDLINE *pLines, int iCount, int iLine)
{
	byte uAlign[MD_MAX_COLUMNS];
	const int iColumns = TableColumns(pLines, iCount, iLine, uAlign);
	if(iColumns == 0)
	{
		return iLine;
	}
	const int iTable = this->AddBlock(MDBLOCK_TABLE, iColumns);
	int iRows = 0;
	for(int iRow = iLine; iRow < iCount && !this->bFailed; iRow++)
	{
		if(iRow == iLine + 1)
		{
			continue; //The line under the head.
		}
		if(iRow > iLine && (IsBlank(&pLines[iRow]) || StartsBlock(&pLines[iRow])))
		{
			break;
		}
		const MDLINE Row = Trimmed(&pLines[iRow]);
		int iPos = 0;
		for(int iColumn = 0; iColumn < iColumns; iColumn++)
		{
			const int iCell = this->AddBlock(MDBLOCK_CELL, uAlign[iColumn]);
			MDLINE Cell;
			if(NextCell(&Row, &iPos, &Cell))
			{
				//"\|" is a "|", also in code.
				TextBuffer Text;
				for(int iChar = 0; iChar < Cell.iLength; iChar++)
				{
					iChar += (Cell.pText[iChar] == '\\' && iChar + 1 < Cell.iLength && Cell.pText[iChar + 1] == '|') ? 1 : 0;
					Text.Add(Cell.pText[iChar]);
				}
				this->AddInline(Text.Text(), Text.Length(), (iRows == 0) ? MDSTYLE_BOLD : 0);
			}
			this->EndBlock(iCell);
		}
		iRows++;
	}
	if(iTable >= 0)
	{
		this->pDoc->pBlocks[iTable].iCount = iRows;
	}
	return (iLine + iRows + 1 < iCount) ? iLine + iRows + 1 : iCount;
}

int MarkdownParser::Paragraph(const MDLINE *pLines, int iCount, int iLine)
{
	TextBuffer Text;
	byte uAlign[MD_MAX_COLUMNS];
	int iLevel = 0;
	int iEnd = iLine;
	for(; iEnd < iCount && !IsBlank(&pLines[iEnd]); iEnd++)
	{
		if(iEnd > iLine)
		{
			iLevel = UnderlineLevel(&pLines[iEnd]);
			if(iLevel || StartsBlock(&pLines[iEnd]) || TableColumns(pLines, iCount, iEnd, uAlign))
			{
				break;
			}
			//Two spaces at the end of a line start a new one.
			const MDLINE *pBefore = &pLines[iEnd - 1];
			const bool bBreak = pBefore->iLength >= 2 && pBefore->pText[pBefore->iLength - 1] == ' ' && pBefore->pText[pBefore->iLength - 2] == ' ';
			Text.Add(bBreak ? HARD_BREAK : '\n');
		}
		const MDLINE Line = Trimmed(&pLines[iEnd]);
		Text.Add(Line.pText, Line.iLength);
	}

	const int iSpans = this->pDoc->iSpans;
	const int iBlock = this->AddBlock(iLevel ? MDBLOCK_HEADING : MDBLOCK_PARAGRAPH, iLevel);
	this->AddInline(Text.Text(), Text.Length(), 0);
	this->EndBlock(iBlock);
	if(this->pDoc->iSpans == iSpans && iBlock >= 0)
	{
		this->pDoc->iBlocks--; //Only tags, or a comment.
	}
	return iEnd + (iLevel ? 1 : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Addresses:

//Without the "\" in front of punctuation.
int MarkdownParser::AddAddress(const char *pText, int iLength)
{
	const int iAddress = (int)this->pDoc->Addresses.Length();
	for(int iPos = 0; iPos < iLength; iPos++)
	{
		iPos += this->Escape(pText, iLength, iPos) ? 1 : 0;
		if(pText[iPos] != '\n' && pText[iPos] != HARD_BREAK)
		{
			this->pDoc->Addresses.Add(pText[iPos]);
		}
	}
	this->pDoc->Addresses.Add('\0');
	return iAddress;
}

//An address that starts with sStart, like "http://" for "www.example.com".
int MarkdownParser::AddRelative(const char *sStart, const char *pText, int iLength)
{
	const int iAddress = (int)this->pDoc->Addresses.Length();
	this->pDoc->Addresses.Add(sStart);
	this->AddAddress(pText, iLength);
	return iAddress;
}

//The list that a name is in. Capitals do not matter.
static uint NameList(const char *pName, int iLength)
{
	uint uHash = 0;
	for(int iPos = 0; iPos < iLength; iPos++)
	{
		uHash = uHash * 31 + (byte)ToLower(pName[iPos]);
	}
	return (uHash ^ (uHash >> 8)) % NAME_LISTS;
}

//They can be after the links that use them, so they are read first.
void MarkdownParser::FindReferences(const MDLINE *pLines, int iCount)
{
	char cFence = '\0';
	int iFence = 0;
	for(int iLine = 0; iLine < iCount; iLine++)
	{
		int iInfo;
		if(iFence)
		{
			iFence = EndsFence(&pLines[iLine], cFence, iFence) ? 0 : iFence;
			continue;
		}
		iFence = MarkdownFence(pLines[iLine].pText, pLines[iLine].iLength, &cFence, &iInfo);
		MDLINE Name;
		MDLINE Address;
		if(!iFence && IsReference(&pLines[iLine], &Name, &Address) && this->FindReference(Name.pText, Name.iLength) < 0 //The first one counts.
			&& this->Grow(&this->pReferences, &this->iReferenceCapacity, this->iReferences))
		{
			int *pList = &this->iNameLists[NameList(Name.pText, Name.iLength)];
			REFERENCE *pReference = &this->pReferences[this->iReferences];
			pReference->iNext = *pList;
			*pList = this->iReferences++;
			pReference->pName = Name.pText;
			pReference->iNameLength = Name.iLength;
			pReference->iAddress = this->AddAddress(Address.pText, Address.iLength);
		}
	}
}

//The address of a name, -1 if there is none. Capitals do not matter.
int MarkdownParser::FindReference(const char *pName, int iLength)
{
	for(int iReference = this->iNameLists[NameList(pName, iLength)]; iReference >= 0; iReference = this->pReferences[iReference].iNext)
	{
		if(this->pReferences[iReference].iNameLength == iLength && strnicmp(this->pReferences[iReference].pName, pName, iLength) == 0)
		{
			return this->pReferences[iReference].iAddress;
		}
	}
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spans:

MDSPAN *MarkdownParser::AddSpan(uint uType, int iLink)
{
	if(!this->Grow(&this->pDoc->pSpans, &this->pDoc->iSpanCapacity, this->pDoc->iSpans))
	{
		return NULL;
	}
	MDSPAN *pSpan = &this->pDoc->pSpans[this->pDoc->iSpans++];
	pSpan->uType = (byte)uType;
	pSpan->uStyle = (byte)this->uStyle;
	pSpan->uText = this->pDoc->Letters.Length();
	pSpan->iLength = 0;
	pSpan->iLink = iLink;
	pSpan->iImage = -1;
	this->bOpenSpan = uType == MDSPAN_TEXT;
	return pSpan;
}

void MarkdownParser::AddCharacter(uint uCode, int iLink)
{
	MDSPAN *pSpan = this->bOpenSpan ? &this->pDoc->pSpans[this->pDoc->iSpans - 1] : NULL;
	if(!pSpan || pSpan->uStyle != this->uStyle || pSpan->iLink != iLink)
	{
		pSpan = this->AddSpan(MDSPAN_TEXT, iLink);
		if(!pSpan)
		{
			return;
		}
	}
	const uint uBefore = this->pDoc->Letters.Length();
	Charset::AddForFont(&this->pDoc->Letters, uCode);
	pSpan->iLength += (int)(this->pDoc->Letters.Length() - uBefore);
}

void MarkdownParser::AddLetters(const char *pText, int iLength, int iLink)
{
	const char *pEnd = pText + iLength;
	while(pText < pEnd)
	{
		this->AddCharacter(Charset::NextUTF8(&pText, pEnd), iLink);
	}
}

//The text of a block. uStyle is what all of it has.
void MarkdownParser::AddInline(const char *pText, int iLength, uint uStyle)
{
	this->uStyle = uStyle;
	this->pNoComment = NULL;
	while(iLength > 0 && !this->bFailed)
	{
		int iPart = iLength;
		if(iPart > MAX_TEXT)
		{
			for(iPart = MAX_TEXT; iPart > 1 && pText[iPart - 1] != ' ' && pText[iPart - 1] != '\n'; iPart--)
			{
			}
			iPart = (iPart > 1) ? iPart : MAX_TEXT;
		}
		this->AddText(pText, iPart, -1);
		pText += iPart;
		iLength -= iPart;
	}
	this->uStyle = 0;
}

static bool IsPunctuation(char cChar)
{
	return cChar > ' ' && cChar < 0x7F && !IsLetterOrDigit(cChar);
}

static bool IsBlankChar(char cChar)
{
	return cChar == ' ' || cChar == '\n' || cChar == HARD_BREAK || cChar == '\0';
}

//The "\" at iPos makes the character after it a normal one.
int MarkdownParser::Escape(const char *pText, int iLength, int iPos)
{
	return pText[iPos] == '\\' && iPos + 1 < iLength && IsPunctuation(pText[iPos + 1]);
}

//How many times the character at iPos is there.
static int RunLength(const char *pText, int iLength, int iPos)
{
	int iEnd = iPos;
	while(iEnd < iLength && pText[iEnd] == pText[iPos])
	{
		iEnd++;
	}
	return iEnd - iPos;
}

//Where the "`" that end the code are which starts at iPos, -1 if it does not end.
static int FindCodeEnd(const char *pText, int iLength, int iPos)
{
	const int iTicks = RunLength(pText, iLength, iPos);
	int iEnd = iPos + iTicks;
	while(iEnd < iLength)
	{
		if(pText[iEnd] != '`')
		{
			iEnd++;
			continue;
		}
		const int iRun = RunLength(pText, iLength, iEnd);
		if(iRun == iTicks)
		{
			return iEnd;
		}
		iEnd += iRun;
	}
	return -1;
}

//iLink: the link that all of it is part of, -1 if there is none. Each function returns the position after what it found, or iPos if it is
//	not what it looks like.
void MarkdownParser::AddText(const char *pText, int iLength, int iLink)
{
	const int iFirst = this->iDelimiters;
	const bool bInLink = iLink >= 0;
	int iLastClose = iLength - 1;	//No link starts after the last "]".
	while(iLastClose >= 0 && pText[iLastClose] != ']')
	{
		iLastClose--;
	}
	bool bNoCode[MAX_FENCE];	//Code that starts with so many "`" does not end, so it is not looked for again.
	memset(bNoCode, 0, sizeof(bNoCode));
	int iPos = 0;
	while(iPos < iLength && !this->bFailed)
	{
		const char cChar = pText[iPos];
		int iNext = iPos;
		if(cChar == HARD_BREAK || (cChar == '\\' && iPos + 1 < iLength && pText[iPos + 1] == '\n'))
		{
			this->AddSpan(MDSPAN_BREAK, iLink);
			iNext = iPos + ((cChar == '\\') ? 2 : 1);
		}
		else if(cChar == '\n')
		{
			this->AddCharacter(' ', iLink);
			iNext = iPos + 1;
		}
		else if(this->Escape(pText, iLength, iPos))
		{
			this->AddCharacter(pText[iPos + 1], iLink);
			iNext = iPos + 2;
		}
		else if(cChar == '`')
		{
			const int iTicks = RunLength(pText, iLength, iPos);
			if(iTicks < MAX_FENCE && !bNoCode[iTicks])
			{
				iNext = this->CodeSpan(pText, iLength, iPos, iLink);
				bNoCode[iTicks] = iNext == iPos;
			}
			if(iNext == iPos)
			{
				this->AddLetters(pText + iPos, iTicks, iLink);
				iNext = iPos + iTicks;
			}
		}
		else if(iPos < iLastClose && ((cChar == '[' && !bInLink) || (cChar == '!' && pText[iPos + 1] == '[')))
		{
			iNext = this->Link(pText, iLength, iPos, iLink);
		}
		else if(cChar == '<')
		{
			iNext = this->Tag(pText, iLength, iPos, &iLink);
		}
		else if(cChar == '&')
		{
			const char *pAfter = pText + iPos;
			const uint uCode = Charset::Entity(&pAfter, pText + iLength);
			if(uCode)
			{
				this->AddCharacter(uCode, iLink);
				iNext = (int)(pAfter - pText);
			}
		}
		else if(cChar == '*' || cChar == '_' || cChar == '~')
		{
			iNext = this->Stars(pText, iLength, iPos, iLink);
		}
		else if((cChar == 'h' || cChar == 'w') && iLink < 0 && (iPos == 0 || !IsLetterOrDigit(pText[iPos - 1])))
		{
			iNext = this->BareAddress(pText, iLength, iPos, iLink);
		}
		if(iNext == iPos)
		{
			const char *pNext = pText + iPos;
			this->AddCharacter(Charset::NextUTF8(&pNext, pText + iLength), iLink);
			iNext = (int)(pNext - pText);
		}
		iPos = iNext;
	}
	this->Emphasis(iFirst);
	this->iDelimiters = iFirst;
}

int MarkdownParser::CodeSpan(const char *pText, int iLength, int iPos, int iLink)
{
	const int iEnd = FindCodeEnd(pText, iLength, iPos);
	if(iEnd < 0)
	{
		return iPos;
	}
	const int iTicks = RunLength(pText, iLength, iPos);
	int iFrom = iPos + iTicks;
	int iTo = iEnd;
	if(iTo - iFrom > 2 && pText[iFrom] == ' ' && pText[iTo - 1] == ' ')
	{
		iFrom++;	//For code that starts or ends with a "`".
		iTo--;
	}
	const uint uBefore = this->uStyle;
	this->uStyle |= MDSTYLE_CODE;
	this->EndSpan();
	this->AddLetters(pText + iFrom, iTo - iFrom, iLink); //A line break becomes a space.
	this->EndSpan();
	this->uStyle = uBefore;
	return iEnd + iTicks;
}

//Where the address of "(address "title")" is, from the "(" at iPos. The position after the ")", or iPos if it is none.
static int FindAddress(const char *pText, int iLength, int iPos, int *pStart, int *pEnd)
{
	int iAt = iPos + 1;
	while(iAt < iLength && IsBlankChar(pText[iAt]))
	{
		iAt++;
	}
	if(iAt < iLength && pText[iAt] == '<')
	{
		*pStart = ++iAt;
		while(iAt < iLength && pText[iAt] != '>' && pText[iAt] != '\n')
		{
			iAt++;
		}
		*pEnd = iAt++;
	}
	else{
		int iOpen = 0;
		*pStart = iAt;
		while(iAt < iLength && !IsBlankChar(pText[iAt]) && (pText[iAt] != ')' || iOpen > 0))
		{
			iOpen += (pText[iAt] == '(') ? 1 : (pText[iAt] == ')') ? -1 : 0;
			if(iOpen > MAX_BRACKETS)
			{
				return iPos;
			}
			iAt += (pText[iAt] == '\\' && iAt + 1 < iLength && IsPunctuation(pText[iAt + 1])) ? 2 : 1;
		}
		*pEnd = iAt;
	}
	while(iAt < iLength && IsBlankChar(pText[iAt]))
	{
		iAt++;
	}
	if(iAt < iLength && (pText[iAt] == '"' || pText[iAt] == '\'' || pText[iAt] == '('))
	{
		const char cEnd = (pText[iAt] == '(') ? ')' : pText[iAt];
		const int iTitle = iAt;
		for(iAt++; iAt < iLength && iAt - iTitle < MAX_LINK_TEXT && pText[iAt] != cEnd; iAt++)
		{
		}
		for(iAt++; iAt < iLength && IsBlankChar(pText[iAt]); iAt++)
		{
		}
	}
	return (iAt < iLength && pText[iAt] == ')' && *pEnd <= iAt) ? iAt + 1 : iPos;
}

//"[text](address)", "[text][name]", "[name]", and with a "!" in front a picture.
int MarkdownParser::Link(const char *pText, int iLength, int iPos, int iLink)
{
	const bool bImage = pText[iPos] == '!';
	const int iStart = iPos + (bImage ? 2 : 1);
	int iOpen = 1;
	int iEnd = iStart;
	while(iEnd < iLength && iEnd - iStart < MAX_LINK_TEXT)
	{
		if(pText[iEnd] == '`')
		{
			const int iCode = FindCodeEnd(pText, (iLength < iStart + MAX_LINK_TEXT) ? iLength : iStart + MAX_LINK_TEXT, iEnd);
			iEnd = ((iCode < 0) ? iEnd : iCode) + RunLength(pText, iLength, iEnd);
			continue;
		}
		iOpen += (pText[iEnd] == '[') ? 1 : (pText[iEnd] == ']') ? -1 : 0;
		if(iOpen == 0)
		{
			break;
		}
		iEnd += this->Escape(pText, iLength, iEnd) ? 2 : 1;
	}
	if(iOpen > 0 || iEnd >= iLength)
	{
		return iPos;
	}

	int iAfter = iEnd + 1;
	int iAddress = -1;
	if(iAfter < iLength && pText[iAfter] == '(')
	{
		int iFrom;
		int iTo;
		const int iNext = FindAddress(pText, iLength, iAfter, &iFrom, &iTo);
		if(iNext > iAfter)
		{
			iAddress = this->AddAddress(pText + iFrom, iTo - iFrom);
			iAfter = iNext;
		}
	}
	else if(iAfter < iLength && pText[iAfter] == '[')
	{
		int iTo = iAfter + 1;
		while(iTo < iLength && pText[iTo] != ']')
		{
			iTo++;
		}
		const bool bName = iTo > iAfter + 1;
		iAddress = (iTo == iLength) ? -1 : this->FindReference(bName ? pText + iAfter + 1 : pText + iStart, bName ? iTo - iAfter - 1 : iEnd - iStart);
		iAfter = (iAddress >= 0) ? iTo + 1 : iAfter;
	}
	if(iAddress < 0)
	{
		iAddress = this->FindReference(pText + iStart, iEnd - iStart);
	}
	if(iAddress < 0)
	{
		return iPos;
	}

	this->EndSpan();
	if(!bImage)
	{
		this->AddText(pText + iStart, iEnd - iStart, iAddress);
	}
	else{
		MDSPAN *pSpan = this->AddSpan(MDSPAN_IMAGE, iLink);
		if(pSpan)
		{
			pSpan->iImage = iAddress;
			const char *pAt = pText + iStart;
			while(pAt < pText + iEnd)
			{
				Charset::AddForFont(&this->pDoc->Letters, Charset::NextUTF8(&pAt, pText + iEnd));
			}
			pSpan->iLength = (int)(this->pDoc->Letters.Length() - pSpan->uText);
		}
	}
	this->EndSpan();
	return iAfter;
}

//The value of an attribute of a tag, which is the text from pTag to pEnd. False if it has none.
static bool Attribute(const char *pTag, const char *pEnd, const char *sName, MDLINE *pValue)
{
	const int iName = strlen(sName);
	for(const char *pAt = pTag; pAt + iName + 1 < pEnd; pAt++)
	{
		if(!IsBlankChar(pAt[0]) || strnicmp(pAt + 1, sName, iName) != 0 || pAt[iName + 1] != '=')
		{
			continue;
		}
		const char *pStart = pAt + iName + 2;
		const char cQuote = (pStart < pEnd && (*pStart == '"' || *pStart == '\'')) ? *pStart++ : '\0';
		const char *pStop = pStart;
		while(pStop < pEnd && (cQuote ? *pStop != cQuote : !IsBlankChar(*pStop)))
		{
			pStop++;
		}
		pValue->pText = pStart;
		pValue->iLength = (int)(pStop - pStart);
		return true;
	}
	return false;
}

//"<address>", a comment, or a tag of HTML. *pLink is the link that the text after it is part of.
int MarkdownParser::Tag(const char *pText, int iLength, int iPos, int *pLink)
{
	if(iPos + 4 <= iLength && strncmp(pText + iPos, "<!--", 4) == 0)
	{
		const int iAfter = (pText + iPos < this->pNoComment) ? -1 : FindCommentEnd(pText, iLength, iPos + 4);
		if(iAfter < 0)
		{
			this->pNoComment = pText + iLength; //None of the next ones ends either.
		}
		return (iAfter < 0) ? iPos : iAfter;
	}

	int iEnd = iPos + 1;
	bool bSpace = false;
	bool bMail = false;
	bool bColon = false;
	while(iEnd < iLength && iEnd - iPos < MAX_LINK_TEXT && pText[iEnd] != '>' && pText[iEnd] != '<')
	{
		bSpace |= IsBlankChar(pText[iEnd]);
		bMail |= pText[iEnd] == '@';
		bColon |= pText[iEnd] == ':';
		iEnd++;
	}
	if(iEnd >= iLength || pText[iEnd] != '>')
	{
		return iPos;
	}
	const char *pInside = pText + iPos + 1;
	const char *pEnd = pText + iEnd;
	if(!bSpace && (bMail || bColon) && IsLetterOrDigit(*pInside))
	{
		const int iAddress = this->AddRelative(bColon ? "" : "mailto:", pInside, (int)(pEnd - pInside));
		this->AddLetters(pInside, (int)(pEnd - pInside), iAddress);
		return iEnd + 1;
	}

	const bool bClose = *pInside == '/';
	pInside += bClose ? 1 : 0;
	char sName[12];
	uint uLength = 0;
	while(pInside < pEnd && IsLetterOrDigit(*pInside) && uLength < sizeof(sName) - 1)
	{
		sName[uLength++] = ToLower(*pInside++);
	}
	sName[uLength] = '\0';
	if(uLength == 0 || !IsLetter(sName[0]) || (pInside < pEnd && !IsBlankChar(*pInside) && *pInside != '/'))
	{
		return iPos;
	}

	static const struct {
		const char *sName;
		uint uStyle;
	} Styles[] = {
		{ "b", MDSTYLE_BOLD }, { "strong", MDSTYLE_BOLD }, { "i", MDSTYLE_ITALIC }, { "em", MDSTYLE_ITALIC }, { "code", MDSTYLE_CODE },
		{ "kbd", MDSTYLE_CODE }, { "s", MDSTYLE_STRIKE }, { "del", MDSTYLE_STRIKE }, { "strike", MDSTYLE_STRIKE }
	};
	for(uint uTag = 0; uTag < sizeof(Styles) / sizeof(Styles[0]); uTag++)
	{
		if(strcmp(Styles[uTag].sName, sName) == 0)
		{
			this->uStyle = bClose ? (this->uStyle & ~Styles[uTag].uStyle) : (this->uStyle | Styles[uTag].uStyle);
		}
	}
	MDLINE Value;
	if(strcmp(sName, "br") == 0)
	{
		this->AddSpan(MDSPAN_BREAK, *pLink);
	}
	else if(strcmp(sName, "a") == 0)
	{
		*pLink = (!bClose && Attribute(pInside, pEnd, "href", &Value)) ? this->AddAddress(Value.pText, Value.iLength) : -1;
	}
	else if(strcmp(sName, "img") == 0 && Attribute(pInside, pEnd, "src", &Value))
	{
		const int iAddress = this->AddAddress(Value.pText, Value.iLength);
		MDSPAN *pSpan = this->AddSpan(MDSPAN_IMAGE, *pLink);
		if(pSpan)
		{
			pSpan->iImage = iAddress;
			if(Attribute(pInside, pEnd, "alt", &Value))
			{
				const char *pStop = Value.pText + Value.iLength;
				while(Value.pText < pStop)
				{
					Charset::AddForFont(&this->pDoc->Letters, Charset::NextUTF8(&Value.pText, pStop));
				}
				pSpan->iLength = (int)(this->pDoc->Letters.Length() - pSpan->uText);
			}
		}
	}
	return iEnd + 1;
}

//An address in the text, without anything around it.
int MarkdownParser::BareAddress(const char *pText, int iLength, int iPos, int iLink)
{
	const char *pStart = pText + iPos;
	const int iRest = iLength - iPos;
	const bool bWww = iRest > 4 && strncmp(pStart, "www.", 4) == 0;
	if(!bWww && !(iRest > 7 && strncmp(pStart, "http://", 7) == 0) && !(iRest > 8 && strncmp(pStart, "https://", 8) == 0))
	{
		return iPos;
	}
	int iEnd = iPos;
	int iOpen = 0;
	while(iEnd < iLength && !IsBlankChar(pText[iEnd]) && pText[iEnd] != '<')
	{
		iOpen += (pText[iEnd] == '(') ? 1 : (pText[iEnd] == ')') ? -1 : 0;
		iEnd++;
	}
	//What ends the sentence is not part of it, and neither is a ")" that was opened before it.
	while(iEnd > iPos && (IndexOf(".,;:!?'\"*_~", pText[iEnd - 1]) >= 0 || (pText[iEnd - 1] == ')' && iOpen < 0)))
	{
		iOpen += (pText[iEnd - 1] == ')') ? 1 : 0;
		iEnd--;
	}
	const int iAddress = this->AddRelative(bWww ? "http://" : "", pStart, iEnd - iPos);
	this->AddLetters(pStart, iEnd - iPos, iAddress);
	return iEnd;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Bold and italic:

//They are text at first. Emphasis() takes away the ones that make a style.
int MarkdownParser::Stars(const char *pText, int iLength, int iPos, int iLink)
{
	const char cChar = pText[iPos];
	const int iCount = RunLength(pText, iLength, iPos);
	const int iEnd = iPos + iCount;
	const char cBefore = (iPos > 0) ? pText[iPos - 1] : ' ';
	const char cAfter = (iEnd < iLength) ? pText[iEnd] : ' ';
	const bool bLeft = !IsBlankChar(cAfter) && (!IsPunctuation(cAfter) || IsBlankChar(cBefore) || IsPunctuation(cBefore));
	const bool bRight = !IsBlankChar(cBefore) && (!IsPunctuation(cBefore) || IsBlankChar(cAfter) || IsPunctuation(cAfter));
	this->EndSpan();
	this->AddLetters(pText + iPos, iCount, iLink);
	this->EndSpan();
	if((!bLeft && !bRight) || (cChar == '~' && iCount != 2) || !this->Grow(&this->pDelimiters, &this->iDelimiterCapacity, this->iDelimiters))
	{
		return iEnd;
	}
	DELIMITER *pDelimiter = &this->pDelimiters[this->iDelimiters++];
	pDelimiter->iSpan = this->pDoc->iSpans - 1;
	pDelimiter->cChar = cChar;
	pDelimiter->iCount = pDelimiter->iOriginal = iCount;
	pDelimiter->bOpens = bLeft && (cChar != '_' || !bRight || IsPunctuation(cBefore));	//Not inside of a_name_like_this.
	pDelimiter->bCloses = bRight && (cChar != '_' || !bLeft || IsPunctuation(cAfter));
	return iEnd;
}

//Each one that can end a style looks back for the nearest one that can start it.
void MarkdownParser::Emphasis(int iFirst)
{
	//How far back it makes sense to look: before this, there was none for the same kind of end. Without it, long texts take very long.
	int iBottoms[3][2][3];
	for(int iBottom = 0; iBottom < 18; iBottom++)
	{
		iBottoms[iBottom / 6][iBottom / 3 % 2][iBottom % 3] = iFirst;
	}
	for(int iClose = iFirst; iClose < this->iDelimiters; iClose++)
	{
		DELIMITER *pClose = &this->pDelimiters[iClose];
		int *pBottom = &iBottoms[(pClose->cChar == '*') ? 0 : (pClose->cChar == '_') ? 1 : 2][pClose->bOpens ? 1 : 0][pClose->iOriginal % 3];
		for(int iOpen = iClose - 1; pClose->bCloses && pClose->iCount > 0 && iOpen >= *pBottom; iOpen--)
		{
			DELIMITER *pOpen = &this->pDelimiters[iOpen];
			if(pOpen->cChar != pClose->cChar || !pOpen->bOpens || pOpen->iCount == 0)
			{
				continue;
			}
			//Like "**a*b**": the one in the middle belongs to something else.
			if((pOpen->bCloses || pClose->bOpens) && (pOpen->iOriginal + pClose->iOriginal) % 3 == 0
				&& (pOpen->iOriginal % 3 != 0 || pClose->iOriginal % 3 != 0))
			{
				continue;
			}
			while(pOpen->iCount > 0 && pClose->iCount > 0)
			{
				const int iUse = (pOpen->iCount >= 2 && pClose->iCount >= 2) ? 2 : 1;
				const uint uAdd = (pOpen->cChar == '~') ? MDSTYLE_STRIKE : (iUse == 2) ? MDSTYLE_BOLD : MDSTYLE_ITALIC;
				for(int iSpan = pOpen->iSpan + 1; iSpan < pClose->iSpan; iSpan++)
				{
					this->pDoc->pSpans[iSpan].uStyle |= (byte)uAdd;
				}
				pOpen->iCount -= iUse;
				pClose->iCount -= iUse;
				this->pDoc->pSpans[pOpen->iSpan].iLength -= iUse;
				this->pDoc->pSpans[pClose->iSpan].iLength -= iUse;
			}
			for(int iBetween = iOpen + 1; iBetween < iClose; iBetween++)
			{
				this->pDelimiters[iBetween].iCount = 0; //They would overlap.
			}
		}
		if(pClose->bCloses && pClose->iCount > 0)
		{
			*pBottom = iClose;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

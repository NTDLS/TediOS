////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWNVIEW_CPP_
#define _MARKDOWN_MARKDOWNVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MarkdownView, see MarkdownView.h.

    Layout() turns the blocks of the document into runs of text and boxes behind them, each with its place. That is done once for a width,
        and drawing only takes the ones that can be seen.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "MarkdownView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PAGE_MARGIN			20		//At the left and the right.
#define PAGE_TOP			14
#define MIN_LINE_WIDTH		60
#define PARAGRAPH_GAP		10		//Under a paragraph.
#define TIGHT_GAP			3		//Under one in a list without empty lines.
#define HEADING_GAP			18		//Over a heading.
#define LINE_GAP			3		//Between the lines of a paragraph.
#define ITEM_INDENT			26
#define QUOTE_INDENT		16
#define CODE_PADDING		8
#define CELL_PADDING		8
#define CELL_GAP			4		//Over and under the text of a cell.
#define SCROLL_LINE			20		//For the arrows and the wheel.
#define MAX_PIECES			32		//Styles in one word.
#define MAX_NESTING			40		//Quotes, lists and items in each other. The parser stops at 16 of the first two.

#define FACE_BOLD			1
#define FACE_CODE			2
#define FACE_LEVEL			4		//Times the level of the heading.

#define BOX_FILL			0
#define BOX_LINE			1		//Around it.
#define BOX_BULLET			2
#define BOX_TASK			3
#define BOX_DONE			4

#define COLOR_LINK			RGB(0, 92, 184)
#define COLOR_QUOTE			RGB(96, 96, 96)
#define COLOR_QUOTE_BAR		RGB(200, 208, 216)
#define COLOR_CODE_BACK		RGB(244, 245, 247)
#define COLOR_INLINE_BACK	RGB(234, 237, 240)
#define COLOR_LINES			RGB(208, 212, 218)
#define COLOR_ITALIC		RGB(72, 72, 112)	//The font of the BIOS can not be slanted.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MarkdownView::MarkdownView(void)
{
	this->iImages = 0;
	this->sDirectory[0] = '\0';
	this->pRuns = NULL;
	this->iRuns = 0;
	this->iRunCapacity = 0;
	this->pBoxes = NULL;
	this->iBoxes = 0;
	this->iBoxCapacity = 0;
	this->pTops = NULL;
	this->iLayoutWidth = 0;
	this->iTotalHeight = 0;
	this->iTop = 0;
	this->iHover = -1;
	this->iPressed = -1;
	memset(this->Faces, 0, sizeof(this->Faces));
	this->SetTabStop(true);
	this->SetBackColor(COLOR_WINDOW);
	this->Bar.SetSmallChange(SCROLL_LINE);
	this->Bar.Scroll.Add(this, &MarkdownView::OnScroll);
	this->Add(&this->Bar);
}

MarkdownView::~MarkdownView(void)
{
	free(this->pRuns);
	free(this->pBoxes);
	free(this->pTops);
}

bool MarkdownView::SetMarkdown(const char *pText, int iLength, const char *sDirectory)
{
	this->SetHover(-1);
	this->iPressed = -1;
	strncpy(this->sDirectory, sDirectory, sizeof(this->sDirectory) - 1);
	this->sDirectory[sizeof(this->sDirectory) - 1] = '\0';
	const bool bOK = this->Doc.Parse(pText, iLength);
	this->LoadImages();
	this->iLayoutWidth = 0;
	this->Layout();
	this->Invalidate();
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Pictures:

static int HexDigit(char cChar)
{
	cChar = ToLower(cChar);
	return isdigit(cChar) ? cChar - '0' : cChar - 'a' + 10;
}

bool PathOfAddress(const char *sAddress, const char *sDirectory, char *sOut)
{
	const int iColon = IndexOf(sAddress, ':');
	const bool bDisk = iColon == 1 && IsLetter(sAddress[0]);
	if((iColon >= 0 && !bDisk) || sAddress[0] == '#' || sAddress[0] == '\0')
	{
		return false;
	}
	char sPath[APPLICATION_MAX_PATH];
	int iOut = 0;
	if(!bDisk)
	{
		//An address that starts with a "/" is from the top of the disk.
		const bool bTop = sAddress[0] == '/' || sAddress[0] == '\\';
		const int iLength = strlen(sDirectory);
		const int iCopy = (bTop && iLength > 2) ? 2 : iLength;
		if(iCopy + 1 >= (int)sizeof(sPath))
		{
			return false;
		}
		memcpy(sPath, sDirectory, iCopy);
		iOut = iCopy;
		if(!bTop && iOut > 0 && sPath[iOut - 1] != '\\')
		{
			sPath[iOut++] = '\\';
		}
	}
	for(; *sAddress && *sAddress != '#' && *sAddress != '?'; sAddress++)
	{
		if(iOut >= (int)sizeof(sPath) - 1)
		{
			return false;
		}
		char cChar = *sAddress;
		if(cChar == '%' && isxdigit(sAddress[1]) && isxdigit(sAddress[2]))
		{
			cChar = (char)(HexDigit(sAddress[1]) * 16 + HexDigit(sAddress[2]));
			sAddress += 2;
		}
		if((byte)cChar < ' ')
		{
			return false;
		}
		sPath[iOut++] = (cChar == '/') ? '\\' : cChar;
	}
	sPath[iOut] = '\0';
	return FullPath(sPath, sOut);
}

void MarkdownView::LoadImages(void)
{
	for(int iImage = 0; iImage < this->iImages; iImage++)
	{
		this->Images[iImage].Clear();
	}
	this->iImages = 0;
	for(int iSpan = 0; iSpan < this->Doc.SpanCount() && this->iImages < MDVIEW_MAX_IMAGES; iSpan++)
	{
		const MDSPAN *pSpan = this->Doc.Span(iSpan);
		char sPath[APPLICATION_MAX_PATH];
		if(pSpan->uType == MDSPAN_IMAGE && this->FindImage(pSpan->iImage) < 0)
		{
			//One that can't be loaded stays empty, so that it is tried only once.
			this->iImageAddress[this->iImages] = pSpan->iImage;
			if(PathOfAddress(this->Doc.Address(pSpan->iImage), this->sDirectory, sPath))
			{
				this->Images[this->iImages].Load(sPath);
			}
			this->iImages++;
		}
	}
}

//The picture with this address, -1 if there is none.
int MarkdownView::FindImage(int iAddress)
{
	for(int iImage = 0; iImage < this->iImages; iImage++)
	{
		if(strcmp(this->Doc.Address(this->iImageAddress[iImage]), this->Doc.Address(iAddress)) == 0)
		{
			return iImage;
		}
	}
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Fonts:

uint MarkdownView::FaceOf(int iLevel, uint uStyle)
{
	return iLevel * FACE_LEVEL + ((uStyle & MDSTYLE_BOLD) ? FACE_BOLD : 0) + ((uStyle & MDSTYLE_CODE) ? FACE_CODE : 0);
}

//The font of all windows, larger for headings. Code has it as well when all of its characters have the same width.
const MarkdownView::FACE *MarkdownView::Face(uint uFace)
{
	static const byte uPercent[7] = { 100, 200, 160, 130, 110, 100, 100 };
	FACE *pFace = &this->Faces[uFace];
	if(!pFace->bReady)
	{
		const uint uLevel = uFace / FACE_LEVEL;
		const bool bBold = (uFace & FACE_BOLD) != 0;
		const Font *pBase = Painter::TextFont();
		pFace->pFont = NULL;
		if(pBase)
		{
			const int iSize = pBase->Size() * uPercent[uLevel] / 100;
			const bool bOther = (uFace & FACE_CODE) && !pBase->IsFixedWidth();
			pFace->pFont = Font::Get(bOther ? "Cascadia Mono" : pBase->Name(), iSize, bBold);
		}
		pFace->iScale = (!pFace->pFont && uLevel == 1) ? 2 : 1;
		pFace->bTwice = bBold && (!pFace->pFont || !pFace->pFont->IsBold());
		pFace->bReady = true;
	}
	return pFace;
}

int MarkdownView::WidthOf(uint uFace, uint uText, int iLength)
{
	const FACE *pFace = this->Face(uFace);
	return pFace->pFont ? pFace->pFont->TextWidth(this->Doc.Text(uText), iLength) : iLength * CHAR_WIDTH * pFace->iScale;
}

int MarkdownView::HeightOf(uint uFace)
{
	const FACE *pFace = this->Face(uFace);
	return pFace->pFont ? pFace->pFont->Height() : LINE_HEIGHT * pFace->iScale;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Lines:

//The new one is cleared. NULL without memory: that text is missing then.
MarkdownView::RUN *MarkdownView::NewRun(void)
{
	if(this->iRuns == this->iRunCapacity)
	{
		const int iNew = this->iRunCapacity ? this->iRunCapacity * 2 : 256;
		RUN *pNew = (RUN *)realloc(this->pRuns, iNew * sizeof(RUN));
		if(!pNew)
		{
			return NULL;
		}
		this->pRuns = pNew;
		this->iRunCapacity = iNew;
	}
	RUN *pRun = &this->pRuns[this->iRuns++];
	memset(pRun, 0, sizeof(RUN));
	pRun->iLink = -1;
	pRun->iImage = -1;
	pRun->iSpan = -1;
	return pRun;
}

void MarkdownView::AddBox(const Rect &rArea, uint uShape, uint uColor)
{
	if(this->iBoxes == this->iBoxCapacity)
	{
		const int iNew = this->iBoxCapacity ? this->iBoxCapacity * 2 : 64;
		BOX *pNew = (BOX *)realloc(this->pBoxes, iNew * sizeof(BOX));
		if(!pNew)
		{
			return;
		}
		this->pBoxes = pNew;
		this->iBoxCapacity = iNew;
	}
	BOX *pBox = &this->pBoxes[this->iBoxes++];
	pBox->rArea = rArea;
	pBox->uShape = (byte)uShape;
	pBox->uColor = uColor;
}

//The height of the line is known now, so its runs get their place.
void MarkdownView::EndLine(FLOW *pFlow)
{
	int iHeight = this->HeightOf(this->FaceOf(pFlow->iLevel, 0));
	bool bImage = false;
	for(int iRun = pFlow->iFirstRun; iRun < this->iRuns; iRun++)
	{
		iHeight = (this->pRuns[iRun].iHeight > iHeight) ? this->pRuns[iRun].iHeight : iHeight;
		bImage |= this->pRuns[iRun].iImage >= 0;
	}
	const int iFree = pFlow->iRight - pFlow->iX;
	const int iShift = (iFree <= 0 || pFlow->iAlign == MDALIGN_LEFT) ? 0 : (pFlow->iAlign == MDALIGN_CENTER) ? iFree / 2 : iFree;
	for(int iRun = pFlow->iFirstRun; iRun < this->iRuns; iRun++)
	{
		RUN *pRun = &this->pRuns[iRun];
		pRun->iX += iShift;
		pRun->iY = pFlow->iY + (iHeight - pRun->iHeight) / (bImage ? 1 : 2); //Next to a picture, text is at the bottom.
	}
	pFlow->iY += iHeight + LINE_GAP;
	pFlow->iX = pFlow->iLeft;
	pFlow->iSpace = 0;
	pFlow->iFirstRun = this->iRuns;
}

//Words of the same span on the same line become one run.
void MarkdownView::AddRun(FLOW *pFlow, const PIECE *pPiece, int iSpace)
{
	RUN *pLast = (this->iRuns > pFlow->iFirstRun) ? &this->pRuns[this->iRuns - 1] : NULL;
	if(pLast && pLast->iSpan == pPiece->iSpan && pLast->iImage < 0 && pLast->uText + pLast->iLength + (iSpace ? 1 : 0) == pPiece->uText)
	{
		pLast->iLength += pPiece->iLength + (iSpace ? 1 : 0);
		pLast->iWidth += pPiece->iWidth + iSpace;
	}
	else{
		RUN *pRun = this->NewRun();
		if(pRun)
		{
			const MDSPAN *pSpan = this->Doc.Span(pPiece->iSpan);
			pRun->iX = pFlow->iX + iSpace;
			pRun->iWidth = pPiece->iWidth;
			pRun->iHeight = this->HeightOf(pPiece->uFace);
			pRun->uText = pPiece->uText;
			pRun->iLength = pPiece->iLength;
			pRun->iSpan = pPiece->iSpan;
			pRun->uFace = pPiece->uFace;
			pRun->uStyle = pSpan->uStyle;
			pRun->iLink = pSpan->iLink;
			pRun->uColor = (pSpan->iLink >= 0) ? COLOR_LINK : pFlow->uColor;
		}
	}
	pFlow->iX += iSpace + pPiece->iWidth;
}

void MarkdownView::AddWord(FLOW *pFlow, const PIECE *pPieces, int iPieces)
{
	int iWidth = 0;
	for(int iPiece = 0; iPiece < iPieces; iPiece++)
	{
		iWidth += pPieces[iPiece].iWidth;
	}
	if(pFlow->iX > pFlow->iLeft && pFlow->iX + pFlow->iSpace + iWidth > pFlow->iRight)
	{
		this->EndLine(pFlow);
	}
	int iSpace = (pFlow->iX > pFlow->iLeft) ? pFlow->iSpace : 0;
	pFlow->iSpace = 0;
	const bool bCut = iWidth > pFlow->iRight - pFlow->iLeft;
	for(int iPiece = 0; iPiece < iPieces; iPiece++)
	{
		if(!bCut)
		{
			this->AddRun(pFlow, &pPieces[iPiece], iSpace);
			iSpace = 0;
			continue;
		}
		//Longer than a line: it is cut where the line is full.
		PIECE Rest = pPieces[iPiece];
		while(Rest.iLength > 0)
		{
			PIECE Part = Rest;
			Part.iLength = 0;
			Part.iWidth = 0;
			while(Part.iLength < Rest.iLength)
			{
				const int iChar = this->WidthOf(Rest.uFace, Rest.uText + Part.iLength, 1);
				if(pFlow->iX + Part.iWidth + iChar > pFlow->iRight && (Part.iLength > 0 || pFlow->iX > pFlow->iLeft))
				{
					break;
				}
				Part.iWidth += iChar;
				Part.iLength++;
			}
			if(Part.iLength > 0)
			{
				this->AddRun(pFlow, &Part, 0);
				Rest.uText += Part.iLength;
				Rest.iLength -= Part.iLength;
			}
			if(Rest.iLength > 0)
			{
				this->EndLine(pFlow);
			}
		}
	}
}

//A picture that is wider than the line becomes smaller.
void MarkdownView::AddImage(FLOW *pFlow, int iSpan, int iImage)
{
	const Image *pImage = &this->Images[iImage];
	const int iRoom = pFlow->iRight - pFlow->iLeft;
	const int iWidth = (pImage->Width() > iRoom) ? iRoom : pImage->Width();
	int iHeight = (int)((ui64)pImage->Height() * (uint)iWidth / (uint)pImage->Width());
	iHeight = (iHeight > 0) ? iHeight : 1;
	if(pFlow->iX > pFlow->iLeft && pFlow->iX + pFlow->iSpace + iWidth > pFlow->iRight)
	{
		this->EndLine(pFlow);
	}
	pFlow->iX += (pFlow->iX > pFlow->iLeft) ? pFlow->iSpace : 0;
	pFlow->iSpace = 0;
	RUN *pRun = this->NewRun();
	if(pRun)
	{
		pRun->iX = pFlow->iX;
		pRun->iWidth = iWidth;
		pRun->iHeight = iHeight;
		pRun->iSpan = iSpan;
		pRun->iLink = this->Doc.Span(iSpan)->iLink;
		pRun->iImage = iImage;
	}
	pFlow->iX += iWidth;
}

//Returns where the text ends.
int MarkdownView::LayoutText(int iFirst, int iCount, int iLeft, int iRight, int iY, int iLevel, int iAlign, uint uColor)
{
	FLOW Flow;
	Flow.iLeft = iLeft;
	Flow.iRight = (iRight > iLeft + 1) ? iRight : iLeft + 1;
	Flow.iX = iLeft;
	Flow.iY = iY;
	Flow.iFirstRun = this->iRuns;
	Flow.iLevel = iLevel;
	Flow.iAlign = iAlign;
	Flow.uColor = uColor;
	Flow.iSpace = 0;

	PIECE Pieces[MAX_PIECES];	//Of the word. It can go on in the next span: "**bold**er".
	int iPieces = 0;
	for(int iSpan = iFirst; iSpan < iFirst + iCount; iSpan++)
	{
		const MDSPAN *pSpan = this->Doc.Span(iSpan);
		const int iImage = (pSpan->uType == MDSPAN_IMAGE) ? this->FindImage(pSpan->iImage) : -1;
		const bool bImage = iImage >= 0 && !this->Images[iImage].IsEmpty();
		if((pSpan->uType == MDSPAN_BREAK || bImage) && iPieces > 0)
		{
			this->AddWord(&Flow, Pieces, iPieces);
			iPieces = 0;
		}
		if(pSpan->uType == MDSPAN_BREAK)
		{
			this->EndLine(&Flow);
			continue;
		}
		if(bImage)
		{
			this->AddImage(&Flow, iSpan, iImage);
			continue;
		}

		const uint uFace = this->FaceOf(iLevel, pSpan->uStyle | (iLevel ? MDSTYLE_BOLD : 0));
		const char *pText = this->Doc.Text(pSpan->uText);
		int iStart = 0;
		for(int iChar = 0; iChar <= pSpan->iLength; iChar++)
		{
			if(iChar < pSpan->iLength && pText[iChar] != ' ')
			{
				continue;
			}
			if(iChar > iStart)
			{
				if(iPieces == MAX_PIECES)
				{
					this->AddWord(&Flow, Pieces, iPieces);
					iPieces = 0;
				}
				PIECE *pPiece = &Pieces[iPieces++];
				pPiece->uText = pSpan->uText + iStart;
				pPiece->iLength = iChar - iStart;
				pPiece->iSpan = iSpan;
				pPiece->uFace = (byte)uFace;
				pPiece->iWidth = this->WidthOf(uFace, pPiece->uText, pPiece->iLength);
			}
			if(iChar < pSpan->iLength)
			{
				if(iPieces > 0)
				{
					this->AddWord(&Flow, Pieces, iPieces);
					iPieces = 0;
				}
				Flow.iSpace = this->WidthOf(uFace, pSpan->uText + iChar, 1);
				iStart = iChar + 1;
			}
		}
	}
	if(iPieces > 0)
	{
		this->AddWord(&Flow, Pieces, iPieces);
	}
	if(this->iRuns > Flow.iFirstRun || Flow.iY == iY)
	{
		this->EndLine(&Flow);
	}
	return Flow.iY - LINE_GAP;
}

//Lines of code keep their spaces. The ones that are too long go on in the next line.
int MarkdownView::LayoutCode(const MDBLOCK *pBlock, int iLeft, int iRight, int iY)
{
	const uint uFace = this->FaceOf(0, MDSTYLE_CODE);
	const int iHeight = this->HeightOf(uFace);
	const int iChar = this->Face(uFace)->pFont ? this->Face(uFace)->pFont->CharWidth(' ') : CHAR_WIDTH;
	int iColumns = (iRight - iLeft - 2 * CODE_PADDING) / ((iChar > 0) ? iChar : 1);
	iColumns = (iColumns > 0) ? iColumns : 1;
	const int iBox = this->iBoxes;
	this->AddBox(Rect(iLeft, iY, iRight - iLeft, 0), BOX_FILL, COLOR_CODE_BACK);
	iY += CODE_PADDING;
	for(int iLine = 0; iLine < pBlock->iCount; iLine++)
	{
		const MDSPAN *pSpan = this->Doc.Span(pBlock->iFirst + iLine);
		int iStart = 0;
		do
		{
			const int iPart = (pSpan->iLength - iStart < iColumns) ? pSpan->iLength - iStart : iColumns;
			RUN *pRun = (iPart > 0) ? this->NewRun() : NULL;
			if(pRun)
			{
				pRun->iX = iLeft + CODE_PADDING;
				pRun->iY = iY;
				pRun->iWidth = iPart * iChar;
				pRun->iHeight = iHeight;
				pRun->uText = pSpan->uText + iStart;
				pRun->iLength = iPart;
				pRun->uFace = (byte)uFace;
				pRun->uColor = COLOR_TEXT;
			}
			iStart += iPart;
			iY += iHeight;
		} while(iStart < pSpan->iLength);
	}
	iY += CODE_PADDING;
	if(this->iBoxes > iBox)
	{
		this->pBoxes[iBox].rArea.iHeight = iY - this->pBoxes[iBox].rArea.iY;
	}
	return iY;
}

//How wide a cell is on one line, and how wide its longest word is.
void MarkdownView::Measure(const MDBLOCK *pBlock, int *pWidest, int *pNarrowest)
{
	int iLine = 0;
	int iWord = 0;
	*pWidest = 0;
	*pNarrowest = 0;
	for(int iSpan = pBlock->iFirst; iSpan <= pBlock->iFirst + pBlock->iCount; iSpan++)
	{
		const MDSPAN *pSpan = (iSpan < pBlock->iFirst + pBlock->iCount) ? this->Doc.Span(iSpan) : NULL;
		if(pSpan && pSpan->uType != MDSPAN_BREAK)
		{
			const int iImage = (pSpan->uType == MDSPAN_IMAGE) ? this->FindImage(pSpan->iImage) : -1;
			if(iImage >= 0 && !this->Images[iImage].IsEmpty())
			{
				iLine += this->Images[iImage].Width();
				continue;
			}
			const uint uFace = this->FaceOf(0, pSpan->uStyle);
			for(int iChar = 0; iChar < pSpan->iLength; iChar++)
			{
				const int iWidth = this->WidthOf(uFace, pSpan->uText + iChar, 1);
				iLine += iWidth;
				iWord = (*this->Doc.Text(pSpan->uText + iChar) == ' ') ? 0 : iWord + iWidth;
				*pNarrowest = (iWord > *pNarrowest) ? iWord : *pNarrowest;
			}
			continue;
		}
		*pWidest = (iLine > *pWidest) ? iLine : *pWidest;
		iLine = 0;
		iWord = 0;
	}
}

//The columns are as wide as their longest cell. When that is too much, those with long texts get less.
int MarkdownView::LayoutTable(int iBlock, int iLeft, int iRight, int iY, uint uColor)
{
	const MDBLOCK *pTable = this->Doc.Block(iBlock);
	const int iColumns = pTable->iValue;
	const int iRows = pTable->iCount;
	int iWidest[MD_MAX_COLUMNS];
	int iNarrowest[MD_MAX_COLUMNS];
	memset(iWidest, 0, sizeof(iWidest));
	memset(iNarrowest, 0, sizeof(iNarrowest));
	for(int iCell = 0; iCell < iRows * iColumns; iCell++)
	{
		int iWide;
		int iNarrow;
		const int iColumn = iCell % iColumns;
		this->Measure(this->Doc.Block(iBlock + 1 + iCell), &iWide, &iNarrow);
		iWidest[iColumn] = (iWide > iWidest[iColumn]) ? iWide : iWidest[iColumn];
		iNarrowest[iColumn] = (iNarrow > iNarrowest[iColumn]) ? iNarrow : iNarrowest[iColumn];
	}
	ui64 uWidest = 0;
	ui64 uNarrowest = 0;
	for(int iColumn = 0; iColumn < iColumns; iColumn++)
	{
		uWidest += iWidest[iColumn];
		uNarrowest += iNarrowest[iColumn];
	}
	int iRoom = iRight - iLeft - 1 - iColumns * (2 * CELL_PADDING + 1);
	iRoom = (iRoom > iColumns) ? iRoom : iColumns;
	int iTotal = 1;
	int iWidth[MD_MAX_COLUMNS];
	for(int iColumn = 0; iColumn < iColumns; iColumn++)
	{
		if(uWidest <= (ui64)iRoom)
		{
			iWidth[iColumn] = iWidest[iColumn];
		}
		else if(uNarrowest < (ui64)iRoom)
		{
			iWidth[iColumn] = iNarrowest[iColumn]
				+ (int)((ui64)(iWidest[iColumn] - iNarrowest[iColumn]) * ((ui64)iRoom - uNarrowest) / (uWidest - uNarrowest));
		}
		else{
			iWidth[iColumn] = (int)((ui64)iNarrowest[iColumn] * (ui64)iRoom / uNarrowest);
		}
		iWidth[iColumn] = (iWidth[iColumn] > 1) ? iWidth[iColumn] : 1;
		iTotal += iWidth[iColumn] + 2 * CELL_PADDING + 1;
	}

	const int iTop = iY;
	for(int iRow = 0; iRow < iRows; iRow++)
	{
		const int iBox = this->iBoxes;
		if(iRow == 0 || (iRow & 1) == 0)
		{
			this->AddBox(Rect(iLeft, iY, iTotal, 0), BOX_FILL, (iRow == 0) ? COLOR_INLINE_BACK : COLOR_CODE_BACK);
		}
		int iX = iLeft + 1 + CELL_PADDING;
		int iBottom = iY;
		for(int iColumn = 0; iColumn < iColumns; iColumn++)
		{
			const MDBLOCK *pCell = this->Doc.Block(iBlock + 1 + iRow * iColumns + iColumn);
			const int iEnd = this->LayoutText(pCell->iFirst, pCell->iCount, iX, iX + iWidth[iColumn], iY + 1 + CELL_GAP, 0, pCell->iValue, uColor);
			iBottom = (iEnd + CELL_GAP > iBottom) ? iEnd + CELL_GAP : iBottom;
			iX += iWidth[iColumn] + 2 * CELL_PADDING + 1;
		}
		if(this->iBoxes > iBox)
		{
			this->pBoxes[iBox].rArea.iHeight = iBottom - iY;
		}
		this->AddBox(Rect(iLeft, iY, iTotal, 1), BOX_FILL, COLOR_LINES);
		iY = iBottom;
	}
	this->AddBox(Rect(iLeft, iY, iTotal, 1), BOX_FILL, COLOR_LINES);
	int iX = iLeft;
	for(int iColumn = 0; iColumn <= iColumns; iColumn++)
	{
		this->AddBox(Rect(iX, iTop, 1, iY + 1 - iTop), BOX_FILL, COLOR_LINES);
		iX += (iColumn < iColumns) ? iWidth[iColumn] + 2 * CELL_PADDING + 1 : 0;
	}
	return iY + 1;
}

void MarkdownView::LayoutBlocks(int iWidth)
{
	//The quotes, lists and items that the current block is in.
	struct {
		int iLeft;
		int iY;
		bool bTight;
		uint uColor;
	} Outer[MAX_NESTING];
	int iDepth = 0;

	int iLeft = PAGE_MARGIN;
	const int iRight = (iWidth - PAGE_MARGIN > iLeft + MIN_LINE_WIDTH) ? iWidth - PAGE_MARGIN : iLeft + MIN_LINE_WIDTH;
	const int iText = this->HeightOf(this->FaceOf(0, 0));
	int iY = PAGE_TOP;
	int iGap = 0;				//Under the last block, before the next one.
	bool bTight = false;
	uint uColor = COLOR_TEXT;
	int iLists = 0;
	for(int iBlock = 0; iBlock < this->Doc.BlockCount(); iBlock++)
	{
		const MDBLOCK *pBlock = this->Doc.Block(iBlock);
		const bool bEnd = pBlock->uType == MDBLOCK_QUOTE_END || pBlock->uType == MDBLOCK_LIST_END || pBlock->uType == MDBLOCK_ITEM_END;
		if(!bEnd && pBlock->uType != MDBLOCK_LIST)
		{
			iY += (pBlock->uType == MDBLOCK_HEADING && iGap > 0) ? HEADING_GAP : iGap;
			iGap = 0;
		}
		if(this->pTops)
		{
			this->pTops[iBlock] = iY;
		}
		//At least a little room, however many quotes and lists there are.
		const int iFrom = (iLeft < iRight - MIN_LINE_WIDTH) ? iLeft : iRight - MIN_LINE_WIDTH;
		switch(pBlock->uType)
		{
			case MDBLOCK_PARAGRAPH:
				iY = this->LayoutText(pBlock->iFirst, pBlock->iCount, iFrom, iRight, iY, 0, MDALIGN_LEFT, uColor);
				iGap = bTight ? TIGHT_GAP : PARAGRAPH_GAP;
				break;

			case MDBLOCK_HEADING:
				iY = this->LayoutText(pBlock->iFirst, pBlock->iCount, iFrom, iRight, iY, pBlock->iValue, MDALIGN_LEFT,
					(pBlock->iValue == 6) ? COLOR_QUOTE : uColor);
				if(pBlock->iValue <= 2)
				{
					this->AddBox(Rect(iFrom, iY + 4, iRight - iFrom, 1), BOX_FILL, COLOR_LINES);
					iY += 5;
				}
				iGap = PARAGRAPH_GAP;
				break;

			case MDBLOCK_CODE:
				iY = this->LayoutCode(pBlock, iFrom, iRight, iY);
				iGap = PARAGRAPH_GAP;
				break;

			case MDBLOCK_RULE:
				this->AddBox(Rect(iFrom, iY + 6, iRight - iFrom, 2), BOX_FILL, COLOR_LINES);
				iY += 14;
				iGap = PARAGRAPH_GAP;
				break;

			case MDBLOCK_TABLE:
				iY = this->LayoutTable(iBlock, iFrom, iRight, iY, uColor);
				iGap = PARAGRAPH_GAP;
				for(int iCell = 0; iCell < pBlock->iValue * pBlock->iCount; iCell++)
				{
					iBlock++;
					if(this->pTops)
					{
						this->pTops[iBlock] = iY;
					}
				}
				break;

			case MDBLOCK_QUOTE:
			case MDBLOCK_LIST:
			case MDBLOCK_ITEM:
				if(iDepth < MAX_NESTING)
				{
					Outer[iDepth].iLeft = iLeft;
					Outer[iDepth].iY = iY;
					Outer[iDepth].bTight = bTight;
					Outer[iDepth].uColor = uColor;
				}
				iDepth++;
				if(pBlock->uType == MDBLOCK_QUOTE)
				{
					iLeft += QUOTE_INDENT;
					bTight = false;
					uColor = COLOR_QUOTE;
				}
				else if(pBlock->uType == MDBLOCK_LIST)
				{
					bTight = pBlock->iValue == 0;
					iLists++;
				}
				else{
					int iMark = ITEM_INDENT;
					if(pBlock->iValue == MDITEM_NUMBER && pBlock->iCount > 0)
					{
						const MDSPAN *pSpan = this->Doc.Span(pBlock->iFirst);
						const int iNumber = this->WidthOf(this->FaceOf(0, 0), pSpan->uText, pSpan->iLength);
						iMark = (iNumber + 12 > iMark) ? iNumber + 12 : iMark;
						RUN *pRun = this->NewRun();
						if(pRun)
						{
							pRun->iX = iFrom + iMark - 6 - iNumber;
							pRun->iY = iY;
							pRun->iWidth = iNumber;
							pRun->iHeight = iText;
							pRun->uText = pSpan->uText;
							pRun->iLength = pSpan->iLength;
							pRun->uColor = uColor;
						}
					}
					else if(pBlock->iValue == MDITEM_BULLET)
					{
						this->AddBox(Rect(iFrom + 12, iY + iText / 2 - 2, 5, 5), BOX_BULLET, uColor);
					}
					else{
						this->AddBox(Rect(iFrom + 6, iY + iText / 2 - 6, 13, 13), (pBlock->iValue == MDITEM_DONE) ? BOX_DONE : BOX_TASK, uColor);
					}
					iLeft += iMark;
				}
				break;

			case MDBLOCK_QUOTE_END:
			case MDBLOCK_LIST_END:
			case MDBLOCK_ITEM_END:
				iDepth--;
				if(iDepth >= MAX_NESTING || iDepth < 0)
				{
					break;
				}
				iLeft = Outer[iDepth].iLeft;
				bTight = Outer[iDepth].bTight;
				uColor = Outer[iDepth].uColor;
				if(pBlock->uType == MDBLOCK_ITEM_END)
				{
					if(iY < Outer[iDepth].iY + iText)
					{
						iY = Outer[iDepth].iY + iText; //An item without text.
						iGap = bTight ? TIGHT_GAP : PARAGRAPH_GAP;
					}
				}
				else if(pBlock->uType == MDBLOCK_QUOTE_END)
				{
					const int iStart = Outer[iDepth].iY;
					iY = (iY > iStart) ? iY : iStart + iText;
					this->AddBox(Rect((iLeft < iRight - MIN_LINE_WIDTH) ? iLeft : iRight - MIN_LINE_WIDTH, iStart, 4, iY - iStart), BOX_FILL, COLOR_QUOTE_BAR);
					iGap = PARAGRAPH_GAP;
				}
				else{
					iLists--;
					iGap = (iLists == 0) ? PARAGRAPH_GAP : iGap;
				}
				break;
		}
	}
	this->iTotalHeight = iY + PAGE_TOP;
}

//Again when the width, the font or the text is another one.
void MarkdownView::Layout(void)
{
	const int iWidth = this->iWidth - SCROLLBAR_SIZE;
	this->Bar.SetBounds(iWidth, 0, SCROLLBAR_SIZE, this->iHeight);
	if(iWidth != this->iLayoutWidth && iWidth > 0)
	{
		//With another width, the same block stays at the top.
		int iKeep = -1;
		int iOffset = 0;
		if(this->iLayoutWidth && this->pTops)
		{
			for(int iBlock = 0; iBlock < this->Doc.BlockCount() && this->pTops[iBlock] <= this->iTop; iBlock++)
			{
				iKeep = iBlock;
			}
			iOffset = (iKeep >= 0) ? this->iTop - this->pTops[iKeep] : 0;
		}
		free(this->pTops);
		this->pTops = (int *)calloc(this->Doc.BlockCount() + 1, sizeof(int));
		this->iRuns = 0;
		this->iBoxes = 0;
		this->iLayoutWidth = iWidth;
		this->LayoutBlocks(iWidth);
		if(iKeep >= 0 && this->pTops)
		{
			this->iTop = this->pTops[iKeep] + iOffset;
		}
	}
	this->Bar.SetRange(this->iTotalHeight, this->iHeight);
	this->ScrollTo(this->iTop);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing:

//Text of a font without a slanted one: each line of a character is moved a little further to the right.
void MarkdownView::PaintText(Painter *pPainter, const FACE *pFace, int iX, int iY, const char *pText, int iLength, uint uColor, bool bItalic)
{
	if(!pFace->pFont)
	{
		if(pFace->iScale == 1)
		{
			pPainter->DrawText(NULL, iX, iY, pText, uColor, iLength);
			return;
		}
		for(int iChar = 0; iChar < iLength; iChar++)
		{
			const char sChar[2] = { pText[iChar], '\0' };
			pPainter->DrawBiosTextScaled(iX + iChar * CHAR_WIDTH * pFace->iScale, iY, sChar, uColor, pFace->iScale);
		}
		return;
	}
	if(!bItalic)
	{
		pPainter->DrawText(pFace->pFont, iX, iY, pText, uColor, iLength);
		return;
	}
	const int iBase = pFace->pFont->Height() * 4 / 5; //The foot of the letters stays where it is.
	for(int iChar = 0; iChar < iLength; iChar++)
	{
		const FONTGLYPH *pGlyph = pFace->pFont->Glyph(pText[iChar]);
		for(int iRow = 0; iRow < pGlyph->iHeight; iRow++)
		{
			//In parts of 256 of a pixel, so that the edges stay smooth.
			const int iShift = (iBase - pGlyph->iTop - iRow) * 256 / 5 + 256;
			const int iWhole = iShift >> 8;
			const uint uPart = iShift & 255;
			const byte *pAlpha = pGlyph->pAlpha + iRow * pGlyph->iWidth;
			for(int iColumn = 0; iColumn <= pGlyph->iWidth; iColumn++)
			{
				const uint uHere = (iColumn < pGlyph->iWidth) ? pAlpha[iColumn] : 0;
				const uint uBefore = (iColumn > 0) ? pAlpha[iColumn - 1] : 0;
				const uint uAlpha = (uHere * (256 - uPart) + uBefore * uPart) >> 8;
				if(uAlpha)
				{
					pPainter->BlendPixel(iX + pGlyph->iLeft + iColumn + iWhole - 1, iY + pGlyph->iTop + iRow, uColor, uAlpha);
				}
			}
		}
		iX += pGlyph->iAdvance;
	}
}

void MarkdownView::PaintRun(Painter *pPainter, const RUN *pRun, int iY)
{
	if(pRun->iImage >= 0)
	{
		pPainter->DrawImage(Rect(pRun->iX, iY, pRun->iWidth, pRun->iHeight), &this->Images[pRun->iImage]);
		return;
	}
	const FACE *pFace = this->Face(pRun->uFace);
	const char *pText = this->Doc.Text(pRun->uText);
	const bool bItalic = (pRun->uStyle & MDSTYLE_ITALIC) != 0;
	const uint uColor = (bItalic && !pFace->pFont && pRun->iLink < 0) ? COLOR_ITALIC : pRun->uColor;
	if(pRun->uStyle & MDSTYLE_CODE)
	{
		pPainter->FillRect(pRun->iX - 2, iY, pRun->iWidth + 4, pRun->iHeight, COLOR_INLINE_BACK);
	}
	this->PaintText(pPainter, pFace, pRun->iX, iY, pText, pRun->iLength, uColor, bItalic);
	if(pFace->bTwice)
	{
		this->PaintText(pPainter, pFace, pRun->iX + 1, iY, pText, pRun->iLength, uColor, bItalic);
	}
	if(pRun->iLink >= 0)
	{
		pPainter->FillRect(pRun->iX, iY + pRun->iHeight - 2, pRun->iWidth, 1, uColor);
	}
	if(pRun->uStyle & MDSTYLE_STRIKE)
	{
		pPainter->FillRect(pRun->iX, iY + pRun->iHeight * 11 / 20, pRun->iWidth, 1, uColor);
	}
}

void MarkdownView::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const Rect rClip = pPainter->Clip();
	for(int iBox = 0; iBox < this->iBoxes; iBox++)
	{
		const BOX *pBox = &this->pBoxes[iBox];
		const Rect rArea = pBox->rArea.Offset(0, -this->iTop);
		if(rArea.Bottom() <= rClip.iY || rArea.iY >= rClip.Bottom())
		{
			continue;
		}
		switch(pBox->uShape)
		{
			case BOX_FILL:
				pPainter->FillRect(rArea, pBox->uColor);
				break;
			case BOX_BULLET:
				pPainter->FillRect(rArea.iX + 1, rArea.iY, 3, 5, pBox->uColor);
				pPainter->FillRect(rArea.iX, rArea.iY + 1, 5, 3, pBox->uColor);
				break;
			case BOX_TASK:
			case BOX_DONE:
				pPainter->DrawRect(rArea, COLOR_BORDER);
				for(int iLine = 0; iLine < 2 && pBox->uShape == BOX_DONE; iLine++)
				{
					pPainter->DrawLine(rArea.iX + 3, rArea.iY + 5 + iLine, rArea.iX + 5, rArea.iY + 7 + iLine, COLOR_SELECT);
					pPainter->DrawLine(rArea.iX + 5, rArea.iY + 7 + iLine, rArea.iX + 9, rArea.iY + 3 + iLine, COLOR_SELECT);
				}
				break;
		}
	}
	for(int iRun = 0; iRun < this->iRuns; iRun++)
	{
		const RUN *pRun = &this->pRuns[iRun];
		const int iY = pRun->iY - this->iTop;
		if(iY + pRun->iHeight > rClip.iY && iY < rClip.Bottom())
		{
			this->PaintRun(pPainter, pRun, iY);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Scrolling:

void MarkdownView::ScrollTo(int iTop)
{
	this->Bar.SetValue(iTop); //It stays inside of the range.
	if(this->Bar.Value() != this->iTop)
	{
		this->iTop = this->Bar.Value();
		this->Invalidate();
	}
}

void MarkdownView::ScrollToTop(void)
{
	this->ScrollTo(0);
}

void MarkdownView::OnScroll(Component *pSender)
{
	this->ScrollTo(this->Bar.Value());
}

//The name of a heading in an address, as on GitHub: small letters, "-" for spaces, and nothing for punctuation.
static bool IsHeadingName(const char *pText, int iLength, const char *sName)
{
	for(int iChar = 0; iChar < iLength; iChar++)
	{
		const char cChar = (pText[iChar] == ' ') ? '-' : ToLower(pText[iChar]);
		if((byte)cChar < 0x80 && !IsLetterOrDigit(cChar) && cChar != '-' && cChar != '_')
		{
			continue;
		}
		if(ToLower(*sName) != cChar)
		{
			return false;
		}
		sName++;
	}
	return *sName == '\0';
}

bool MarkdownView::ScrollToHeading(const char *sName)
{
	TextBuffer Wanted;
	Charset::UTF8ToFont(&Wanted, sName);
	for(int iBlock = 0; iBlock < this->Doc.BlockCount() && this->pTops; iBlock++)
	{
		const MDBLOCK *pBlock = this->Doc.Block(iBlock);
		if(pBlock->uType != MDBLOCK_HEADING)
		{
			continue;
		}
		TextBuffer Text;
		for(int iSpan = pBlock->iFirst; iSpan < pBlock->iFirst + pBlock->iCount; iSpan++)
		{
			Text.Add(this->Doc.Text(this->Doc.Span(iSpan)->uText), this->Doc.Span(iSpan)->iLength);
		}
		if(IsHeadingName(Text.Text(), Text.Length(), Wanted.Text()))
		{
			this->ScrollTo(this->pTops[iBlock] - PAGE_TOP);
			return true;
		}
	}
	return false;
}

bool MarkdownView::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->ScrollTo(this->iTop + pMouse->iWheel * Application::Prefs()->WheelLines() * SCROLL_LINE);
	return true;
}

bool MarkdownView::OnKeyDown(const KEYPRESS *pKey)
{
	const int iPage = (this->iHeight > 2 * SCROLL_LINE) ? this->iHeight - SCROLL_LINE : SCROLL_LINE;
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	switch(pKey->uKey)
	{
		case KEY_ARROWUP:	this->ScrollTo(this->iTop - SCROLL_LINE); return true;
		case KEY_ARROWDOWN:	this->ScrollTo(this->iTop + SCROLL_LINE); return true;
		case KEY_PAGEUP:	this->ScrollTo(this->iTop - iPage); return true;
		case KEY_SPACE:
		case KEY_PAGEDOWN:	this->ScrollTo(this->iTop + iPage); return true;
		case KEY_HOME:		this->ScrollTo(0); return true;
		case KEY_END:		this->ScrollTo(this->iTotalHeight); return true;
	}
	return false;
}

void MarkdownView::OnResize(void)
{
	this->Layout();
	Control::OnResize();
}

void MarkdownView::OnFontChanged(void)
{
	memset(this->Faces, 0, sizeof(this->Faces));
	this->iLayoutWidth = 0;
	this->Layout();
	Control::OnFontChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Links:

//The address of the link there, -1 if there is none.
int MarkdownView::LinkAt(int iX, int iY)
{
	iY += this->iTop;
	for(int iRun = 0; iRun < this->iRuns; iRun++)
	{
		const RUN *pRun = &this->pRuns[iRun];
		if(pRun->iLink >= 0 && Rect(pRun->iX, pRun->iY, pRun->iWidth, pRun->iHeight).Contains(iX, iY))
		{
			return pRun->iLink;
		}
	}
	return -1;
}

const char *MarkdownView::Link(void)
{
	return (this->iHover >= 0) ? this->Doc.Address(this->iHover) : "";
}

void MarkdownView::SetHover(int iLink)
{
	if(iLink != this->iHover)
	{
		this->iHover = iLink;
		this->LinkChanged.Raise(this);
	}
}

void MarkdownView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->SetHover(this->LinkAt(pMouse->iX, pMouse->iY));
	Control::OnMouseMove(pMouse);
}

void MarkdownView::OnMouseLeave(void)
{
	this->SetHover(-1);
	Control::OnMouseLeave();
}

void MarkdownView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->iPressed = this->LinkAt(pMouse->iX, pMouse->iY);
	}
	Control::OnMouseDown(pMouse);
}

void MarkdownView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	Control::OnMouseUp(pMouse);
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		const int iLink = this->LinkAt(pMouse->iX, pMouse->iY);
		const bool bClicked = iLink >= 0 && iLink == this->iPressed;
		this->iPressed = -1;
		if(bClicked)
		{
			this->SetHover(iLink);
			this->LinkClicked.Raise(this);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MARKDOWN_MARKDOWNVIEW_H_
#define _MARKDOWN_MARKDOWNVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MarkdownView: displays a MarkdownDocument, with headings, lists, tables and pictures. The lines are as wide as the control.

            this->View.SetMarkdown(pText, iLength, "C:\\Notes");	//Where its pictures are.
            this->View.LinkClicked.Add(this, &MarkDownForm::OnLink);	//View.Link() is the address.

    The arrows, Page Up, Page Down, Space, Home and End scroll.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"
#include "Markdown.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MDVIEW_MAX_IMAGES	64		//Different pictures of a document. The others only have their text.
#define MDVIEW_FACES		28		//7 sizes, each normal or bold, for text or code.

//Makes the path of a file of an address in a document in sDirectory. False for one that is not a file, like "http://...". sOut must have room
//	for APPLICATION_MAX_PATH characters.
bool PathOfAddress(const char *sAddress, const char *sDirectory, char *sOut);

class MarkdownView : public Control {
public:
	MarkdownView(void);
	virtual ~MarkdownView(void);

	//False without memory: it is empty then. Scrolls as far as it was before.
	bool SetMarkdown(const char *pText, int iLength, const char *sDirectory);
	void ScrollToTop(void);
	bool ScrollToHeading(const char *sName);	//"how-to-build" for "How to build". False if there is none.

	const char *Link(void);			//The address of the link that was clicked, or that the mouse is over. "" if there is none.
	EventHandler LinkClicked;
	EventHandler LinkChanged;		//The mouse is over another link, or over none.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);

private:
	//A font at the size of a heading, or bold, or for code.
	struct FACE {
		bool bReady;
		const Font *pFont;		//NULL: the one of the BIOS, iScale times its size.
		int iScale;
		bool bTwice;			//There is no bold one, so it is drawn twice.
	};

	//Text in one style on one line, or a picture. The positions are from the top of the document.
	struct RUN {
		int iX;
		int iY;
		int iWidth;
		int iHeight;
		uint uText;
		int iLength;
		int iSpan;
		byte uFace;
		byte uStyle;
		uint uColor;
		int iLink;
		int iImage;				//Of Images, -1 for text.
	};

	//What is behind the text: BOX_*.
	struct BOX {
		Rect rArea;
		byte uShape;
		uint uColor;
	};

	//A part of a word that has one style.
	struct PIECE {
		uint uText;
		int iLength;
		int iWidth;
		int iSpan;
		byte uFace;
	};

	//How the text of a block is placed.
	struct FLOW {
		int iLeft;
		int iRight;
		int iX;					//Where the next word goes.
		int iY;
		int iFirstRun;			//Of the line.
		int iLevel;				//Of the heading, 0 for text.
		int iAlign;
		uint uColor;
		int iSpace;				//The width of the space before the next word.
	};

	void Forget(void);
	void LoadImages(void);
	int FindImage(int iAddress);
	const FACE *Face(uint uFace);
	uint FaceOf(int iLevel, uint uStyle);
	int WidthOf(uint uFace, uint uText, int iLength);
	int HeightOf(uint uFace);

	void Layout(void);
	void LayoutBlocks(int iWidth);
	int LayoutText(int iFirst, int iCount, int iLeft, int iRight, int iY, int iLevel, int iAlign, uint uColor);
	void AddWord(FLOW *pFlow, const PIECE *pPieces, int iPieces);
	void AddImage(FLOW *pFlow, int iSpan, int iImage);
	void AddRun(FLOW *pFlow, const PIECE *pPiece, int iSpace);
	void EndLine(FLOW *pFlow);
	int LayoutCode(const MDBLOCK *pBlock, int iLeft, int iRight, int iY);
	int LayoutTable(int iBlock, int iLeft, int iRight, int iY, uint uColor);
	void Measure(const MDBLOCK *pBlock, int *pWidest, int *pNarrowest);
	RUN *NewRun(void);
	void AddBox(const Rect &rArea, uint uShape, uint uColor);

	void PaintRun(Painter *pPainter, const RUN *pRun, int iY);
	void PaintText(Painter *pPainter, const FACE *pFace, int iX, int iY, const char *pText, int iLength, uint uColor, bool bItalic);
	void ScrollTo(int iTop);
	void OnScroll(Component *pSender);
	int LinkAt(int iX, int iY);
	void SetHover(int iLink);

	MarkdownDocument Doc;
	Image Images[MDVIEW_MAX_IMAGES];
	int iImageAddress[MDVIEW_MAX_IMAGES];	//For Doc.Address().
	int iImages;
	char sDirectory[APPLICATION_MAX_PATH];

	FACE Faces[MDVIEW_FACES];
	RUN *pRuns;
	int iRuns;
	int iRunCapacity;
	BOX *pBoxes;
	int iBoxes;
	int iBoxCapacity;
	int *pTops;				//Where each block starts, for ScrollToHeading().
	int iLayoutWidth;		//The width that the lines were made for, 0 when they have to be made again.
	int iTotalHeight;

	ScrollBar Bar;
	int iTop;				//The first pixel of the document that is displayed.
	int iHover;				//The address of the link under the mouse, -1 for none.
	int iPressed;			//Of the one that the button went down on.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

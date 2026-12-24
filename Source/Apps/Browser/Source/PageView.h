////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_PAGEVIEW_H_
#define _BROWSER_PAGEVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PageView: displays a page, with scroll bars. It owns the document and what belongs to it: the style sheets, the pictures
        and the controls of its forms. ShowHtml() displays the page at once, and asks the loader for the rest, which the
        form gives to ResourceDone() when it is there.
    PageCanvas: the part of it that is drawn, without the scroll bars. The controls of the page are on it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Forms/Forms.h"

#include "Layout.h"
#include "Loader.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PageView;

class PageCanvas : public Control {

public:
	PageCanvas(void);
	PageView *pView;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	HTMLNODE *pPressed;		//The link that the button went down on.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FIELD_TEXT			0
#define FIELD_CHECK			1
#define FIELD_RADIO			2
#define FIELD_SUBMIT		3
#define FIELD_RESET			4
#define FIELD_BUTTON		5	//Only for scripts: it does nothing.
#define FIELD_SELECT		6
#define FIELD_AREA			7

class PageView : public Control, private LayoutSizes {

public:
	PageView(void);
	virtual ~PageView(void);

	void SetLoader(Loader *pLoader) { this->pLoader = pLoader; }
	void SetOptions(bool bPictures, bool bStyles);	//For the next ShowHtml().

	//sUrl is where the page is from, for its links. bLocal: it may load files of the disk.
	void ShowHtml(const char *sUrl, const char *pHtml, uint uLength, const char *sCharset, bool bLocal);
	//Of LOAD_STYLE or LOAD_IMAGE. Takes the picture of the job. Call Update() after the last one.
	void ResourceDone(LOADJOB *pJob);
	void UpdateLayout(void);			//When something came in since the last time.

	const char *Title(void);			//"" if there is none.
	const char *PageUrl(void) { return this->sUrl; }
	bool Refresh(uint *pSeconds, char *sOut);	//<meta http-equiv="refresh">: where the page wants to go on to. sOut needs URL_MAX.
	void ScrollToAnchor(const char *sName);		//Stays there while pictures come in, until the user scrolls.
	void ScrollTo(int iX, int iY);
	int ScrollX(void) { return this->iScrollX; }
	int ScrollY(void) { return this->iScrollY; }
	void FocusPage(void) { this->Canvas.Focus(); }

	EventHandler LinkClicked;			//TargetUrl() and TargetPost() say where to go.
	EventHandler HoverChanged;			//HoverUrl(), "" when the mouse is on no link.
	const char *TargetUrl(void) { return this->sTarget; }
	const char *TargetPost(void) { return this->Post.Length() ? this->Post.Text() : NULL; }
	const char *HoverUrl(void) { return this->sHover; }

protected:
	virtual void OnResize(void);

private:
	friend class PageCanvas;

	struct PICTURE {
		char *sUrl;
		Image *pImage;		//NULL until it is there, or when it can not be displayed.
		bool bDone;
	};
	struct SHEET {
		char *sText;		//NULL until it is there.
	};
	struct FIELD {
		HTMLNODE *pNode;
		Control *pControl;
		uint uKind;			//FIELD_*
	};

	void Close(void);							//Frees the page.
	void FindResources(void);
	void AddSheet(const char *sText, const char *sUrl);	//One of them is NULL.
	int AddPicture(const char *sLink);			//Its index, -1 if it can not have one.
	bool ResolveLink(const char *sLink, char *sOut);
	bool ResolveResource(const char *sLink, char *sOut);	//Of a picture or a style. False if the page may not have it.
	void ApplyStyles(void);
	void LayOut(void);							//Gives everything its place again.
	void PlaceFields(void);
	void SetScrollBars(void);
	void OnScrolled(Component *pSender);
	void UserScroll(int iX, int iY);

	virtual bool ImageSize(HTMLNODE *pNode, int *pWidth, int *pHeight);
	virtual bool FieldSize(HTMLNODE *pNode, int *pWidth, int *pHeight);
	FIELD *MakeField(HTMLNODE *pNode);
	static void SetFieldValue(FIELD *pField);	//As the page says, at the start and for a reset.
	FIELD *FieldOf(Component *pControl);
	void OnFieldClick(Component *pSender);
	void OnFieldEnter(Component *pSender);
	void OnRadioChanged(Component *pSender);
	void Submit(HTMLNODE *pForm, HTMLNODE *pButton);
	static void AddValue(TextBuffer *pOut, const char *sName, const char *sValue, bool bFont);

	HTMLNODE *LinkAt(int iX, int iY);			//On the canvas, NULL if there is none.
	void Hover(HTMLNODE *pLink);
	void FollowLink(HTMLNODE *pLink);
	void Paint(Painter *pPainter);
	void PaintText(Painter *pPainter, const LAYOUTITEM *pItem, int iX, int iY);
	void PaintBorder(Painter *pPainter, const LAYOUTITEM *pItem, int iX, int iY);

	PageCanvas Canvas;
	ScrollBar VBar;
	ScrollBar HBar;
	Loader *pLoader;
	bool bPictures;
	bool bStyles;

	HtmlDocument *pDocument;		//NULL before the first page.
	StyleSheet Styles;
	Layout Places;
	char sUrl[URL_MAX];
	char sBase[URL_MAX];
	bool bLocal;
	bool bStylesChanged;
	bool bLayoutChanged;
	uint uBack;						//The color of the page.

	PICTURE *pPictures;
	int iPictureCount;
	SHEET *pSheets;
	int iSheetCount;
	FIELD *pFields;
	int iFieldCount;

	int iScrollX;
	int iScrollY;
	char sAnchor[128];				//To stay at, "" for none.
	HTMLNODE *pHover;
	char sHover[URL_MAX];
	char sTarget[URL_MAX];
	TextBuffer Post;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

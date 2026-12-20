////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_BROWSERFORM_H_
#define _BROWSER_BROWSERFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The window of the browser: the menu, the buttons, the address, the page and the status bar.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Imaging/Icons.h"

#include "BrowserData.h"
#include "PageView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_VISITS		50		//That "Back" can go to.
#define MAX_MENU_MARKS	20		//Bookmarks in the menu, the page of the bookmarks has them all.

//A button with an icon instead of a text.
class IconButton : public Button {

public:
	IconButton(void) { this->pIcon = NULL; }
	void SetIcon(const char *sName, const char *sInstead);	//sInstead is the text when there is no such icon.

protected:
	virtual void OnPaint(Painter *pPainter);

private:
	const Image *pIcon;
};

class AddressBox : public TextBox {

public:
	EventHandler Enter;
	EventHandler Leave;			//Escape: the address of the page comes back.

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnGotFocus(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class BrowserForm : public Form {

public:
	BrowserForm(void);
	virtual ~BrowserForm(void);

	void Start(const char *sAddress);	//"" for the home page.

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	struct VISIT {
		char *sUrl;
		int iScroll;			//Where the page was when it was left.
	};

	//How a page is opened: as a new one, or one of those before.
	enum OPEN { OPEN_NEW, OPEN_AGAIN, OPEN_VISIT };

	void Open(const char *sUrl, const char *sPost, OPEN How, int iVisit = 0);
	void StopLoading(void);
	void PageDone(LOADJOB *pJob);
	void ShowAbout(const char *sUrl);				//One of the pages that the browser makes.
	void ShowError(const char *sUrl, const HttpResponse *pResponse);
	void ShowText(const char *sUrl, const TextBuffer *pText);
	void ShowPicture(const char *sUrl, bool bLocal);
	void Show(const char *sUrl, const char *pHtml, uint uLength, const char *sCharset, bool bLocal);
	void SaveAs(const char *sUrl, const char *pData, uint uLength);
	void AddVisit(const char *sUrl);
	void UpdateButtons(void);
	void UpdateStatus(void);
	void SetTitle(void);
	void ListPage(const PageList *pList, bool bHistory, TextBuffer *pOut);

	void OnTick(Component *pSender);
	void OnLink(Component *pSender);
	void OnHover(Component *pSender);
	void OnAddress(Component *pSender);
	void OnAddressLeave(Component *pSender);
	void OnBack(Component *pSender);
	void OnForward(Component *pSender);
	void OnReload(Component *pSender);				//Or stop, while a page is coming.
	void OnHome(Component *pSender);
	void OnOpenFile(Component *pSender);
	void OnOpenAddress(Component *pSender);
	void OnSave(Component *pSender);
	void OnSource(Component *pSender);
	void OnExit(Component *pSender);
	void OnMark(Component *pSender);
	void OnMarks(Component *pSender);
	void OnMarkItem(Component *pSender);
	void OnHistory(Component *pSender);
	void OnMarksOpening(Component *pSender);
	void OnViewOpening(Component *pSender);
	void OnPictures(Component *pSender);
	void OnStyles(Component *pSender);
	void OnAbout(Component *pSender);

	BrowserSettings Settings;
	PageList Marks;
	PageList History;
	Loader Loading;

	MainMenu Menu;
	ContextMenu *pMarksMenu;
	MenuItem *pPicturesItem;
	MenuItem *pStylesItem;
	IconButton Back;
	IconButton Forward;
	IconButton Reload;
	IconButton Home;
	IconButton Mark;
	AddressBox Address;
	PageView View;
	StatusBar Status;
	Timer Tick;

	char sWanted[URL_MAX];		//The page that is coming, "" if there is none.
	bool bMakeNext;				//It is an about: page, for the next tick: not in the middle of an event of this one.
	OPEN HowWanted;
	int iVisitWanted;
	int iScrollWanted;
	bool bPageLoading;
	bool bFailed;				//It displays why a page did not come.
	uint uStarted;				//GetTickCount()

	VISIT Visits[MAX_VISITS];
	int iVisits;
	int iVisit;					//The one that is displayed, -1 for none.

	TextBuffer Source;			//The page as it came, for "Save" and "Page source".
	char sRefresh[URL_MAX];		//Where the page wants to go on to, "" for nowhere.
	uint uRefreshAt;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_BROWSERDATA_H_
#define _BROWSER_BROWSERDATA_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the browser keeps in AppData\Browser: Settings.yaml, Bookmarks.yaml, History.yaml, the directory Downloads, and
        its first page, Start.html.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Url.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BROWSER_NAME		"Browser"
#define MAX_TITLE			120

//A list of pages in a file, the bookmarks or the history.
class PageList {

public:
	PageList(const char *sFile, uint uMaximum);	//uMaximum pages: more than that, and the first one goes.
	~PageList(void);

	struct PAGE {
		char sTitle[MAX_TITLE];	//In the characters of the font.
		char *sUrl;
		char sTime[20];			//"2026-12-19 14:30"
	};

	void Load(void);			//Nothing when there is no file.
	bool Save(void);
	void SetMaximum(uint uMaximum) { this->uMaximum = uMaximum; }
	void Add(const char *sTitle, const char *sUrl);	//With the time of now.
	void Remove(uint uIndex);
	void Clear(void);
	uint Count(void) const { return this->uCount; }
	const PAGE *Page(uint uIndex) const { return &this->pPages[uIndex]; }
	int Find(const char *sUrl) const;				//-1 if it is not there.

private:
	PageList(const PageList &);
	PageList &operator=(const PageList &);

	bool Append(const char *sTitle, const char *sUrl, const char *sTime);

	char sPath[APPLICATION_MAX_PATH];
	PAGE *pPages;
	uint uCount;
	uint uSize;
	uint uMaximum;
};

struct BrowserSettings {
	char sHome[URL_MAX];		//A complete address.
	char sSearch[URL_MAX];		//With %s for the words, "" for none.
	char sDownloads[APPLICATION_MAX_PATH];
	bool bPictures;
	bool bStyles;
	uint uHistory;				//How many pages it remembers, 0 for none.

	bool Load(char *sError, uint uSize);	//False if the file is wrong: then everything has its default.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

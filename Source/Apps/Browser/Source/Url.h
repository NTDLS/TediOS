////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_URL_H_
#define _BROWSER_URL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Addresses. A complete one is "http://name[:port]/path?query#part", "file:///C:/Folder/Page.html" for a file on a
        disk, or "about:history" for a page that the browser makes.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define URL_MAX			2048	//Including the null, for a complete address.
#define URL_MAX_HOST	256

namespace Url {
	//The complete address of a link on the page sBase: "../a.html", "/a", "//name/a", "?q=1", "#part" or a complete one.
	//	Spaces and characters that are not allowed become %XX. sOut needs URL_MAX. False if it is too long.
	bool Resolve(const char *sBase, const char *sLink, char *sOut);
	//What the user typed: an address without "http://", the path of a file, or words to search for. sSearch is the address
	//	of a search with %s where the words go, "" for none.
	bool FromTyped(const char *sText, const char *sSearch, char *sOut);
	bool FromPath(const char *sPath, char *sOut);	//"C:\Folder\Page.html" to "file:///C:/Folder/Page.html".
	bool ToPath(const char *sUrl, char *sOut);		//Back, without ? and #. sOut needs APPLICATION_MAX_PATH.

	bool Is(const char *sUrl, const char *sScheme);	//Is(sUrl, "http").
	bool IsWeb(const char *sUrl);					//http or https.
	uint DefaultPort(const char *sUrl);				//443 for https, 80 for http.
	bool Split(const char *sUrl, char *sHost, uint *pPort, char *sPath);	//Of http and https. sPath has the query, not the #. URL_MAX_HOST and URL_MAX.
	const char *Fragment(const char *sUrl);			//After the #, NULL if there is none.
	bool SamePage(const char *sUrl, const char *sOther);	//The same without the #.
	void FileName(const char *sUrl, char *sOut, uint uSize);	//The last name of the path, that a file can have. "page.html" if there is none.
	void Encode(TextBuffer *pOut, const char *sText);	//For a form: UTF-8 with %XX, and + for a space.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

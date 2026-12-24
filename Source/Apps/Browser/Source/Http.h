////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_HTTP_H_
#define _BROWSER_HTTP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Gets what is at an address: over HTTP/1.1 or HTTPS, or a file from a disk. It follows redirects, and takes bodies with a
        length, in chunks, or until the connection closes. No compression or cookies.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Url.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HTTP_MAX_BODY		(32 * 1024 * 1024)
#define HTTP_MAX_HEADERS	65536

class HttpResponse {

public:
	HttpResponse(void);

	bool Failed(void) const { return this->sError[0] != '\0'; }

	char sError[320];		//"" when there is a body, also when the status is an error like 404.
	uint uStatus;			//Like 200. 0 for a file.
	char sUrl[URL_MAX];		//Where it was in the end.
	char sType[96];			//Like "text/html", without capitals. "" if the server did not say.
	char sCharset[32];		//Like "utf-8", "" if the server did not say.
	TextBuffer Body;
};

//What another thread can see and do while it runs.
typedef struct _tag_Http_Progress {
	volatile bool bCancel;		//Set it to stop.
	volatile uint uReceived;	//Bytes so far.
	volatile uint uTotal;		//0 if it is not known.
} HTTPPROGRESS;

//sPost is the body of a form, NULL for GET. bLocal allows file: addresses. bStaySecure: what starts as HTTPS can not be sent on to
//	HTTP, for what a page consists of. False if it failed: pOut->sError says why.
bool HttpFetch(const char *sUrl, const char *sPost, bool bLocal, bool bStaySecure, HTTPPROGRESS *pProgress, HttpResponse *pOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

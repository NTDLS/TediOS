////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSERVER_H_
#define _WEBSERV_WEBSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The web server: WebServer waits for connections, and gives each one a WebSession on a thread of its own.

    It does HTTP/1.1 with GET and HEAD, and POST for the pages of applications. A connection stays open for the next request. There is no date
        in the answers, because the clock of the system has no time zone: a browser knows by the ETag whether a file has changed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"
#include "../../../Common/ServiceLog/ServiceLog.h"
#include "../../../Common/Web/WebText.h"
#include "WebSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WEB_REQUEST_SIZE	8192	//The longest request: its first line and its headers.
#define WEB_BUFFER_SIZE		32768	//A file is read and sent in pieces of this size.
#define WEB_HEADER_SIZE		1024	//Of an answer.
#define WEB_ETAG_SIZE		48
#define WEB_MAX_PAGE		(4 * 1024 * 1024)	//That an application can make.

class WebServer;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WebSession {
public:
	WebSession(void);

private:
	friend class WebServer;

	static int ThreadProc(void *pArgument);
	void Run(void);

	//The request:
	uint ReadRequest(void);								//The size of its headers, 0 if the connection is done.
	uint ParseRequest(char *pHeaders);					//The status if it is wrong, or 0.
	uint MakePath(void);								//sPath from sTarget. The status if that is wrong, or 0.

	//The answer:
	bool Answer(void);									//False if the connection can not be used any more.
	bool SendFile(const SYSFILEINFO *pInfo);
	bool SendListing(void);
	bool SendError(uint uStatus, const char *sLocation = NULL);
	bool SendPage(uint uStatus, const char *sHeaders, const char *sPage, uint uLength, const char *sType = NULL);
	uint WriteHeader(uint uStatus, const char *sType, uint uLength, const char *sHeaders);
	void Log(uint uStatus, uint uBytes);

	//The page of an application, see WebApplications.cpp:
	bool SendApplication(const WEBAPPLICATION *pApplication);
	bool ReadBody(char *pOut);							//What comes after the headers.
	uint RunApplication(const WEBAPPLICATION *pApplication, const char *pInput, uint uInput, WebText *pOutput); //The status if it failed, or 0.
	uint ApplicationFailed(const WEBAPPLICATION *pApplication, const char *sWhy, uint uStatus);
	bool SendOutput(const WEBAPPLICATION *pApplication, WebText *pOutput);

	WebServer *pServer;
	TcpConnection Connection;
	char sPeer[IP_TEXT_SIZE];
	uint uThread;
	volatile uint uFinished;	//The thread has ended, or is about to.

	char Request[WEB_REQUEST_SIZE + 1];
	uint uReceived;				//Bytes in Request, also of the next one when the browser does not wait.
	uint uRequestSize;			//Of its first line and headers.
	char cNext;					//The character after those, which is a null meanwhile.
	char sMethod[16];
	char *sTarget;				//In Request, as the browser sent it, without what is after the "?".
	const char *sQuery;			//That, or empty.
	const char *pHeaders;		//From the "\n" after the first line.
	uint uBodySize;				//What comes after the headers.
	bool bUnknownSize;			//The browser does not say how much that is.
	bool bHead;					//HEAD: the answer without the file.
	bool bKeepAlive;
	char sMatch[256];			//If-None-Match: the ETags that the browser has.
	char sPath[APPLICATION_MAX_PATH]; //The file or directory.

	byte Buffer[WEB_HEADER_SIZE + WEB_BUFFER_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WebServer {
public:
	WebServer(const WebSettings *pSettings);
	~WebServer(void);

	bool Start(void);	//False if the port is in use.
	void Run(void);		//Until CTRL+C.

private:
	friend class WebSession;

	uint Reap(bool bWait);	//Frees the sessions that ended. Returns how many are left.

	const WebSettings *pSettings;
	TcpListener Listener;
	WebSession **pSessions;
	volatile uint uSessions;
	volatile bool bStopping;
	ServiceLog *pLog;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

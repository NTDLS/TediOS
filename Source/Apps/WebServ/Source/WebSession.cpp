////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSESSION_CPP_
#define _WEBSERV_WEBSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebSession, see WebServer.h: reads the requests of one connection, and answers them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Web/WebRequest.h"
#include "WebServer.h"
#include "WebPages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebSession::WebSession(void)
{
	this->pServer = NULL;
	this->sPeer[0] = '\0';
	this->uThread = 0;
	this->uFinished = 0;
	this->uReceived = 0;
	this->sMethod[0] = '\0';
	this->uRequestSize = 0;
	this->cNext = '\0';
	this->sTarget = NULL;
	this->sQuery = "";
	this->pHeaders = "";
	this->uBodySize = 0;
	this->bUnknownSize = false;
	this->bHead = false;
	this->bKeepAlive = false;
	this->sMatch[0] = '\0';
	this->sPath[0] = '\0';
}

int WebSession::ThreadProc(void *pArgument)
{
	WebSession *pSession = (WebSession *)pArgument;
	pSession->Run();
	pSession->Connection.Close();
	AtomicSwap(&pSession->uFinished, 1); //Now the server may free it.
	return 0;
}

void WebSession::Run(void)
{
	SYSNETPEER Peer;
	if(!this->Connection.GetPeer(&Peer))
	{
		return;
	}
	Network::FormatIp(Peer.uRemoteIp, this->sPeer);

	do
	{
		const uint uSize = this->ReadRequest();
		if(!uSize)
		{
			return;
		}
		this->uRequestSize = uSize;
		this->cNext = this->Request[uSize]; //The first one of the body or of the next request, if that has come already.
		this->Request[uSize] = '\0';
		const uint uStatus = this->ParseRequest(this->Request);
		if(uStatus)
		{
			this->bKeepAlive = false; //Nobody knows where the next request would start.
			this->SendError(uStatus);
			return;
		}
		if(!this->Answer())
		{
			return;
		}
		this->Request[uSize] = this->cNext;
		this->uReceived -= uSize;
		memmove(this->Request, this->Request + uSize, this->uReceived);
	}
	while(this->bKeepAlive && !this->pServer->bStopping);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The request.

//Reads until the empty line after the headers. The whole request has to come in the idle time, also from a client that sends
//	it a byte at a time.
uint WebSession::ReadRequest(void)
{
	const uint uStart = GetTickCount();
	const uint uLimit = this->pServer->pSettings->uIdleTime;
	uint uChecked = 0;
	for(;;)
	{
		for(; uChecked + 4 <= this->uReceived; uChecked++)
		{
			if(strncmp(this->Request + uChecked, "\r\n\r\n", 4) == 0)
			{
				return uChecked + 4;
			}
		}
		if(this->uReceived == WEB_REQUEST_SIZE)
		{
			this->bKeepAlive = false;
			this->sMethod[0] = '\0';
			this->sTarget = NULL;
			this->SendError(431);
			return 0;
		}
		const uint uPassed = GetTickCount() - uStart;
		if(uPassed >= uLimit || this->pServer->bStopping)
		{
			return 0;
		}
		const uint uGot = this->Connection.Receive(this->Request + this->uReceived, WEB_REQUEST_SIZE - this->uReceived, uLimit - uPassed);
		if(uGot == 0 || uGot == NET_TIMEOUT || uGot == NET_ERROR)
		{
			return 0;
		}
		this->uReceived += uGot;
	}
}

//Takes the next word of the first line and ends it with a null. NULL if there is none.
static char *NextWord(char **ppText)
{
	char *sWord = *ppText;
	char *pEnd = sWord;
	while(*pEnd && *pEnd != ' ')
	{
		pEnd++;
	}
	*ppText = *pEnd ? pEnd + 1 : pEnd;
	*pEnd = '\0';
	return *sWord ? sWord : NULL;
}

uint WebSession::ParseRequest(char *pHeaders)
{
	this->sTarget = NULL;
	this->bHead = false;
	this->sMethod[0] = '\0';

	//The first line: "GET /folder/file.html?query HTTP/1.1".
	char *pEnd = pHeaders;
	while(*pEnd && *pEnd != '\r')
	{
		if((uchar)*pEnd < ' ' || (uchar)*pEnd > '~')
		{
			return 400;
		}
		pEnd++;
	}
	if(!*pEnd)
	{
		return 400; //A null in the line.
	}
	*pEnd = '\0';
	char *pLine = pHeaders;
	const char *sWord = NextWord(&pLine);
	char *sUrl = NextWord(&pLine);
	const char *sVersion = NextWord(&pLine);
	if(!sWord || !sUrl || !sVersion || *pLine || strlen(sWord) >= sizeof(this->sMethod))
	{
		return 400;
	}
	strcpy(this->sMethod, sWord);
	if(strncmp(sVersion, "HTTP/1.", 7) != 0)
	{
		return 505;
	}
	const bool bOld = strcmp(sVersion, "HTTP/1.0") == 0;

	//Also allowed: "http://name/folder/file.html".
	if(strnicmp(sUrl, "http://", 7) == 0)
	{
		sUrl += 7;
		while(*sUrl && *sUrl != '/')
		{
			sUrl++;
		}
	}
	if(*sUrl != '/')
	{
		return 400;
	}
	const int iQuery = IndexOf(sUrl, '?');
	this->sQuery = "";
	if(iQuery >= 0)
	{
		sUrl[iQuery] = '\0';
		this->sQuery = sUrl + iQuery + 1;
	}
	this->sTarget = sUrl;

	//The headers, which start at the "\n" after that line.
	const char *pRest = pEnd + 1;
	this->pHeaders = pRest;
	char sValue[64];
	if(!bOld && !WebRequest::FindHeader(pRest, "Host", sValue, sizeof(sValue)))
	{
		return 400;
	}
	this->bKeepAlive = !bOld;
	if(WebRequest::FindHeader(pRest, "Connection", sValue, sizeof(sValue)))
	{
		this->bKeepAlive = bOld ? (InStrI("keep-alive", sValue) >= 0) : (InStrI("close", sValue) < 0);
	}
	this->uBodySize = 0;
	if(WebRequest::FindHeader(pRest, "Content-Length", sValue, sizeof(sValue)))
	{
		for(const char *p = sValue; *p; p++)
		{
			if(*p < '0' || *p > '9')
			{
				return 400;
			}
			this->uBodySize = (this->uBodySize > 99999999) ? 999999999 : this->uBodySize * 10 + (*p - '0'); //Enough for a 413.
		}
	}
	this->bUnknownSize = WebRequest::FindHeader(pRest, "Transfer-Encoding", sValue, sizeof(sValue));
	if(this->uBodySize || this->bUnknownSize)
	{
		this->bKeepAlive = false; //Only for an application, what comes after the headers is read.
	}
	//When it gets busy, a connection that waits for its browser is in the way of others.
	if(this->pServer->uSessions > this->pServer->pSettings->uMaxClients * 3 / 4)
	{
		this->bKeepAlive = false;
	}
	if(!WebRequest::FindHeader(pRest, "If-None-Match", this->sMatch, sizeof(this->sMatch)))
	{
		this->sMatch[0] = '\0';
	}

	this->bHead = strcmp(this->sMethod, "HEAD") == 0;
	return (this->bHead || strcmp(this->sMethod, "GET") == 0 || strcmp(this->sMethod, "POST") == 0) ? 0 : 405;
}

//Nothing outside of the root can be reached: a name can not have a \ or a disk in it, and "." and ".." are refused. Browsers
//	have already worked those out.
uint WebSession::MakePath(void)
{
	strcpy(this->sPath, this->pServer->pSettings->sRoot);
	uint uLength = strlen(this->sPath);
	const char *p = this->sTarget;
	while(*p)
	{
		while(*p == '/')
		{
			p++;
		}
		if(!*p)
		{
			break;
		}
		if(uLength + 2 >= sizeof(this->sPath))
		{
			return 414;
		}
		this->sPath[uLength++] = '\\';
		const uint uName = uLength;
		while(*p && *p != '/')
		{
			char c = *p++;
			if(c == '%')
			{
				const int iHigh = HexValue(p[0]);
				const int iLow = (iHigh >= 0) ? HexValue(p[1]) : -1;
				if(iLow < 0)
				{
					return 400;
				}
				c = (char)(iHigh * 16 + iLow);
				p += 2;
			}
			if((uchar)c < ' ' || IndexOf("\\/:*?\"<>|", c) >= 0)
			{
				return 400;
			}
			if(uLength + 1 >= sizeof(this->sPath))
			{
				return 414;
			}
			this->sPath[uLength++] = c;
		}
		this->sPath[uLength] = '\0';
		if(strcmp(this->sPath + uName, ".") == 0 || strcmp(this->sPath + uName, "..") == 0)
		{
			return 400;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The answer.

bool WebSession::Answer(void)
{
	const WebSettings *pSettings = this->pServer->pSettings;
	const uint uStatus = this->MakePath();
	if(uStatus)
	{
		return this->SendError(uStatus);
	}

	const WEBAPPLICATION *pApplication = pSettings->ApplicationOf(this->sPath + strlen(pSettings->sRoot));
	if(pApplication)
	{
		return this->SendApplication(pApplication);
	}
	if(strcmp(this->sMethod, "POST") == 0)
	{
		return this->SendError(405);
	}

	const bool bRoot = strcmp(this->sPath, pSettings->sRoot) == 0;
	const bool bSlash = this->sTarget[strlen(this->sTarget) - 1] == '/';
	SYSFILEINFO Info;
	if(!bRoot && !FileSystem::GetFileInfo(this->sPath, &Info))
	{
		return this->SendError(404);
	}
	if(!bRoot && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return bSlash ? this->SendError(404) : this->SendFile(&Info);
	}
	if(!bSlash)
	{
		//Without the slash, the links in the page of the directory would be wrong. Never "//name", which is another server.
		const char *sFrom = this->sTarget;
		while(sFrom[0] == '/' && sFrom[1] == '/')
		{
			sFrom++;
		}
		return this->SendError(301, sFrom);
	}

	const uint uDirectory = strlen(this->sPath);
	for(uint uIndex = 0; uIndex < pSettings->uIndexCount; uIndex++)
	{
		snprintf(this->sPath + uDirectory, sizeof(this->sPath) - uDirectory, "\\%s", pSettings->sIndexes[uIndex]);
		if(FileSystem::GetFileInfo(this->sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return this->SendFile(&Info);
		}
	}
	this->sPath[uDirectory] = '\0';
	return pSettings->bListing ? this->SendListing() : this->SendError(403);
}

bool WebSession::SendFile(const SYSFILEINFO *pInfo)
{
	//The size and the time of the last change: another one when the file is saved again.
	const SYSFILETIME *pTime = &pInfo->Modified;
	char sTag[WEB_ETAG_SIZE];
	snprintf(sTag, sizeof(sTag), "\"%llu-%u-%u-%u-%u-%u-%u\"", pInfo->uSize, (uint)pTime->uYear, (uint)pTime->uMonth,
		(uint)pTime->uDay, (uint)pTime->uHour, (uint)pTime->uMinute, (uint)pTime->uSecond);
	//no-cache: the browser keeps it, but asks each time whether it has changed.
	char sHeaders[128];
	snprintf(sHeaders, sizeof(sHeaders), "ETag: %s\r\nCache-Control: no-cache\r\n", sTag);
	if(this->sMatch[0] && (InStr(sTag, this->sMatch) >= 0 || strcmp(this->sMatch, "*") == 0))
	{
		const uint uHeader = this->WriteHeader(304, NULL, 0, sHeaders);
		this->Log(304, 0);
		return this->Connection.Send(this->Buffer, uHeader) == uHeader;
	}

	File Input;
	if(!this->bHead && !Input.Open(this->sPath, FILE_READ))
	{
		return this->SendError(503); //It is there, but only so many files can be open, or another application writes it.
	}
	uint uUsed = this->WriteHeader(200, this->pServer->pSettings->TypeOf(this->sPath), pInfo->uSize, sHeaders);
	ui64 uLeft = this->bHead ? 0 : pInfo->uSize;
	ui64 uSent = 0;
	bool bSent = true;
	do
	{
		const uint uPart = (uLeft > WEB_BUFFER_SIZE) ? WEB_BUFFER_SIZE : (uint)uLeft;
		if(uPart && Input.Read(this->Buffer + uUsed, uPart) != uPart)
		{
			bSent = false; //The browser was told another size: closing the connection tells it that this is not all.
			break;
		}
		uLeft -= uPart;
		if(!uLeft)
		{
			Input.Close(); //Not held while the last part is sent.
		}
		bSent = this->Connection.Send(this->Buffer, uUsed + uPart) == uUsed + uPart;
		uSent += bSent ? uPart : 0;
		uUsed = 0;
	}
	while(bSent && uLeft);
	this->Log(200, uSent);
	return bSent;
}

bool WebSession::SendListing(void)
{
	WebText Page;
	if(!WriteListing(&Page, this->sPath, this->sTarget))
	{
		return this->SendError(500);
	}
	return this->SendPage(200, "Cache-Control: no-cache\r\n", Page.Text(), Page.Length());
}

//A small page that says what went wrong. sLocation is the directory of a 301, which gets a slash at the end.
bool WebSession::SendError(uint uStatus, const char *sLocation)
{
	char sHeaders[WEB_HEADER_SIZE / 2] = "";
	if(uStatus == 405)
	{
		strcpy(sHeaders, "Allow: GET, HEAD\r\n");
	}
	else if(uStatus == 503)
	{
		strcpy(sHeaders, "Retry-After: 1\r\n");
	}
	else if(sLocation)
	{
		if(strlen(sLocation) + 16 >= sizeof(sHeaders))
		{
			return this->SendError(414);
		}
		snprintf(sHeaders, sizeof(sHeaders), "Location: %s/\r\n", sLocation);
	}
	WebText Page;
	WriteErrorPage(&Page, uStatus);
	return this->SendPage(uStatus, sHeaders, Page.Text(), Page.Length());
}

//An answer from memory. HTML, if there is no sType.
bool WebSession::SendPage(uint uStatus, const char *sHeaders, const char *sPage, uint uLength, const char *sType)
{
	const bool bEmpty = uStatus == 204 || uStatus == 304; //These never have content.
	const uint uHeader = this->WriteHeader(uStatus, bEmpty ? NULL : sType ? sType : "text/html; charset=utf-8", uLength, sHeaders);
	const uint uBody = (this->bHead || bEmpty) ? 0 : uLength;
	this->Log(uStatus, uBody);
	if(uHeader + uBody <= sizeof(this->Buffer)) //In one piece, so in fewer packets.
	{
		memcpy(this->Buffer + uHeader, sPage, uBody);
		return this->Connection.Send(this->Buffer, uHeader + uBody) == uHeader + uBody;
	}
	return this->Connection.Send(this->Buffer, uHeader) == uHeader && this->Connection.Send(sPage, uBody) == uBody;
}

//Puts the headers of an answer in Buffer, and returns their size. Without sType, the answer has no content: a 304.
uint WebSession::WriteHeader(uint uStatus, const char *sType, ui64 uLength, const char *sHeaders)
{
	char sContent[WEB_TYPE_SIZE + 64] = "";
	if(sType)
	{
		snprintf(sContent, sizeof(sContent), "Content-Type: %s\r\nContent-Length: %llu\r\n", sType, uLength);
	}
	snprintf((char *)this->Buffer, WEB_HEADER_SIZE, "HTTP/1.1 %u %s\r\nServer: TediOS\r\n%s%sConnection: %s\r\n\r\n", uStatus,
		StatusText(uStatus), sContent, sHeaders, this->bKeepAlive ? "keep-alive" : "close");
	return strlen((const char *)this->Buffer);
}

//A line like "13:05:22 10.0.0.7 200 1234 GET /index.html".
void WebSession::Log(uint uStatus, ui64 uBytes)
{
	const WebSettings *pSettings = this->pServer->pSettings;
	if(!pSettings->bLog && !pSettings->bLogFile)
	{
		return;
	}
	char sLine[640];
	snprintf(sLine, sizeof(sLine), "%s %u %llu %s %s", this->sPeer, uStatus, uBytes, this->sMethod[0] ? this->sMethod : "-",
		this->sTarget ? this->sTarget : "-");
	this->pServer->pLog->Write(sLine, pSettings->bLog);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

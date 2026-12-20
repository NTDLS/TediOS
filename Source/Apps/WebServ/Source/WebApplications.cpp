////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBAPPLICATIONS_CPP_
#define _WEBSERV_WEBAPPLICATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of WebSession that makes a page by running an application: "applications" in Settings.yaml. The application gets the request,
        see "Common/Web/WebRequest.h", and what it prints is the page.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Web/WebRequest.h"
#include "WebServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool WebSession::SendApplication(const WEBAPPLICATION *pApplication)
{
	if(this->bUnknownSize)
	{
		return this->SendError(411);
	}
	if(this->uBodySize > this->pServer->pSettings->uMaxUpload)
	{
		return this->SendError(413);
	}

	//The request again, with the address of the browser as the first header, so that the browser can not send another one.
	char sStart[64];
	snprintf(sStart, sizeof(sStart), " HTTP/1.1\r\nX-Remote-Address: %s\r\n", this->sPeer);
	const char *Parts[] = { this->sMethod, " ", this->sTarget, *this->sQuery ? "?" : "", this->sQuery, sStart, this->pHeaders + 1 };
	const uint uParts = sizeof(Parts) / sizeof(Parts[0]);
	uint uInput = 0;
	for(uint uPart = 0; uPart < uParts; uPart++)
	{
		uInput += strlen(Parts[uPart]);
	}
	char *pInput = (char *)malloc(uInput + this->uBodySize);
	if(!pInput)
	{
		return this->SendError(503);
	}
	uInput = 0;
	for(uint uPart = 0; uPart < uParts; uPart++)
	{
		const uint uLength = strlen(Parts[uPart]);
		memcpy(pInput + uInput, Parts[uPart], uLength);
		uInput += uLength;
	}
	if(!this->ReadBody(pInput + uInput))
	{
		free(pInput);
		return false;
	}

	WebText Output;
	const uint uStatus = this->RunApplication(pApplication, pInput, uInput + this->uBodySize, &Output);
	free(pInput);
	return uStatus ? this->SendError(uStatus) : this->SendOutput(pApplication, &Output);
}

//The first part can have come together with the headers.
bool WebSession::ReadBody(char *pOut)
{
	uint uGot = this->uReceived - this->uRequestSize;
	uGot = (uGot > this->uBodySize) ? this->uBodySize : uGot;
	if(uGot)
	{
		memcpy(pOut, this->Request + this->uRequestSize, uGot);
		pOut[0] = this->cNext;
	}
	char sExpect[32];
	if(uGot < this->uBodySize && WebRequest::FindHeader(this->pHeaders, "Expect", sExpect, sizeof(sExpect)))
	{
		this->Connection.SendText("HTTP/1.1 100 Continue\r\n\r\n"); //It waits for this.
	}
	while(uGot < this->uBodySize)
	{
		const uint uPart = this->Connection.Receive(pOut + uGot, this->uBodySize - uGot, this->pServer->pSettings->uIdleTime);
		if(uPart == 0 || uPart == NET_TIMEOUT || uPart == NET_ERROR)
		{
			return false;
		}
		uGot += uPart;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs it until it ends, at most as long as the settings say.
uint WebSession::RunApplication(const WEBAPPLICATION *pApplication, const char *pInput, uint uInput, WebText *pOutput)
{
	char sWhy[96];
	PipedProcess Process;
	const uint uStarted = Process.Start(pApplication->sPath, pApplication->sArguments, pInput, uInput);
	if(uStarted != PROCESS_EXITED)
	{
		snprintf(sWhy, sizeof(sWhy), "did not start, error %u", uStarted);
		return this->ApplicationFailed(pApplication, sWhy, 503);
	}

	const uint uStart = GetTickCount();
	const uint uLimit = this->pServer->pSettings->uApplicationTime;
	for(;;)
	{
		const uint uPassed = GetTickCount() - uStart;
		const uint uGot = (uPassed < uLimit) ? Process.Read(this->Buffer, sizeof(this->Buffer), uLimit - uPassed) : PIPE_TIMEOUT;
		if(uGot == 0)
		{
			break;
		}
		if(uGot == PIPE_TIMEOUT || uGot == PIPE_ERROR)
		{
			//The destructor of PipedProcess terminates it. CTRL+C ends the wait too, before the time is up.
			const bool bStopped = GetTickCount() - uStart < uLimit;
			return this->ApplicationFailed(pApplication, bStopped ? "was terminated with the server" : "took too long", bStopped ? 503 : 504);
		}
		pOutput->AddBytes((const char *)this->Buffer, uGot);
		if(pOutput->Length() > WEB_MAX_PAGE || pOutput->Failed())
		{
			return this->ApplicationFailed(pApplication, "made a page that is too large", 500);
		}
	}

	int iExitCode;
	switch(Process.Close(&iExitCode))
	{
		case PROCESS_EXITED:
			if(iExitCode == 0)
			{
				return 0;
			}
			snprintf(sWhy, sizeof(sWhy), "exited with exit code %d", iExitCode);
			return this->ApplicationFailed(pApplication, sWhy, 500);
		case PROCESS_CRASHED:
			return this->ApplicationFailed(pApplication, "crashed", 500);
		case PROCESS_KILLED:
			return this->ApplicationFailed(pApplication, "was terminated", 500);
	}
	return this->ApplicationFailed(pApplication, "could not be loaded", 503);
}

//The browser only gets the number, the log says why. Returns the status.
uint WebSession::ApplicationFailed(const WEBAPPLICATION *pApplication, const char *sWhy, uint uStatus)
{
	char sLine[APPLICATION_MAX_PATH + 128];
	snprintf(sLine, sizeof(sLine), "%s %s", pApplication->sPath, sWhy);
	this->pServer->pLog->Write(sLine, true);
	return uStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Cuts the next line off, without its end. NULL after the last one.
static char *NextLine(char **ppText)
{
	char *sLine = *ppText;
	if(!*sLine)
	{
		return NULL;
	}
	char *pEnd = sLine;
	while(*pEnd && *pEnd != '\n')
	{
		pEnd++;
	}
	*ppText = *pEnd ? pEnd + 1 : pEnd;
	*pEnd = '\0';
	if(pEnd > sLine && pEnd[-1] == '\r')
	{
		pEnd[-1] = '\0';
	}
	return sLine;
}

//The value if sLine is the header sName, which has a ":" at the end. Else NULL.
static const char *HeaderValue(const char *sLine, const char *sName)
{
	const uint uLength = strlen(sName);
	if(strnicmp(sLine, sName, uLength) != 0)
	{
		return NULL;
	}
	sLine += uLength;
	while(*sLine == ' ')
	{
		sLine++;
	}
	return sLine;
}

//What the application printed: headers, an empty line and the page. Text without headers is from an application that knows nothing of
//	the web, like IPCONFIG.
bool WebSession::SendOutput(const WEBAPPLICATION *pApplication, WebText *pOutput)
{
	char *pText = (char *)pOutput->Text();
	const char *const pEnd = pText + pOutput->Length();
	while(*pText == '\r' || *pText == '\n')
	{
		pText++;
	}
	if(!HeaderValue(pText, "Content-Type:") && !HeaderValue(pText, "Status:") && !HeaderValue(pText, "Location:"))
	{
		return this->SendPage(200, "Cache-Control: no-store\r\n", pText, pEnd - pText, "text/plain; charset=utf-8");
	}

	uint uStatus = 0;
	char sType[WEB_TYPE_SIZE] = "text/html; charset=utf-8";
	char sHeaders[WEB_HEADER_SIZE / 2] = "";
	uint uHeaders = 0;
	bool bCache = false;
	const char *sLine;
	while((sLine = NextLine(&pText)) != NULL && *sLine)
	{
		const char *sValue;
		if((sValue = HeaderValue(sLine, "Status:")) != NULL)
		{
			uStatus = atoi(sValue);
			if(uStatus < 200 || uStatus > 599)
			{
				return this->SendError(this->ApplicationFailed(pApplication, "printed a status that does not exist", 500));
			}
			continue;
		}
		if((sValue = HeaderValue(sLine, "Content-Type:")) != NULL)
		{
			snprintf(sType, sizeof(sType), "%s", sValue);
			continue;
		}
		if(HeaderValue(sLine, "Content-Length:") || HeaderValue(sLine, "Connection:") || HeaderValue(sLine, "Transfer-Encoding:")
			|| HeaderValue(sLine, "Server:"))
		{
			continue; //These are from this server.
		}
		if(!uStatus && HeaderValue(sLine, "Location:"))
		{
			uStatus = 302;
		}
		bCache = bCache || HeaderValue(sLine, "Cache-Control:");
		if(IndexOf(sLine, ':') <= 0 || uHeaders + strlen(sLine) + 32 > sizeof(sHeaders))
		{
			return this->SendError(this->ApplicationFailed(pApplication, "printed headers that are wrong or too long", 500));
		}
		snprintf(sHeaders + uHeaders, sizeof(sHeaders) - uHeaders, "%s\r\n", sLine);
		uHeaders += strlen(sHeaders + uHeaders);
	}
	if(!bCache)
	{
		strcat(sHeaders, "Cache-Control: no-store\r\n");
	}
	return this->SendPage(uStatus ? uStatus : 200, sHeaders, pText, pEnd - pText, sType);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

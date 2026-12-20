////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_HTTP_CPP_
#define _BROWSER_HTTP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Http.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Http.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		8000
#define IDLE_TIMEOUT		30000	//Nothing came for this long.
#define WAIT_STEP			250		//How often it looks whether it was cancelled.
#define RECEIVE_STEP		32768
#define MAX_REDIRECTS		10

static const struct {
	const char *sExtension;
	const char *sType;
} gFileTypes[] = {
	{ ".html", "text/html" }, { ".htm", "text/html" }, { ".css", "text/css" }, { ".png", "image/png" }, { ".bmp", "image/bmp" },
	{ ".txt", "text/plain" }, { ".md", "text/plain" }, { ".log", "text/plain" }, { ".yaml", "text/plain" }, { ".json", "text/plain" },
	{ ".xml", "text/plain" }, { ".js", "text/plain" }, { ".csv", "text/plain" }, { ".ini", "text/plain" }, { ".bat", "text/plain" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpResponse::HttpResponse(void)
{
	this->sError[0] = '\0';
	this->bNeedsHttps = false;
	this->uStatus = 0;
	this->sUrl[0] = '\0';
	this->sType[0] = '\0';
	this->sCharset[0] = '\0';
}

static bool Fail(HttpResponse *pOut, const char *sError)
{
	CopyText(pOut->sError, sizeof(pOut->sError), sError);
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadLocalFile(const char *sUrl, HTTPPROGRESS *pProgress, HttpResponse *pOut)
{
	char sPath[APPLICATION_MAX_PATH];
	File Input;
	if(!Url::ToPath(sUrl, sPath))
	{
		return Fail(pOut, "This is not the address of a file.");
	}
	if(!Input.Open(sPath, FILE_READ))
	{
		snprintf(pOut->sError, sizeof(pOut->sError), "The file could not be opened: %s", FileSystem::LastErrorText());
		return false;
	}
	while(true)
	{
		if(pProgress->bCancel)
		{
			return Fail(pOut, "Stopped.");
		}
		if(pOut->Body.Length() > HTTP_MAX_BODY || !pOut->Body.Reserve(RECEIVE_STEP))
		{
			return Fail(pOut, "The file is too large.");
		}
		const uint uBytes = Input.Read(pOut->Body.Data() + pOut->Body.Length(), RECEIVE_STEP);
		if(uBytes == FILE_ERROR)
		{
			return Fail(pOut, "The file could not be read.");
		}
		if(!uBytes)
		{
			break;
		}
		pOut->Body.SetLength(pOut->Body.Length() + uBytes);
		pProgress->uReceived = pOut->Body.Length();
	}
	if(pOut->Body.Data())
	{
		pOut->Body.Cut(pOut->Body.Length());
	}
	const int iDot = LastIndexOf(sPath, '.');
	CopyText(pOut->sType, sizeof(pOut->sType), "application/octet-stream");
	for(uint uType = 0; iDot >= 0 && uType < sizeof(gFileTypes) / sizeof(gFileTypes[0]); uType++)
	{
		if(strcmpi(sPath + iDot, gFileTypes[uType].sExtension) == 0)
		{
			CopyText(pOut->sType, sizeof(pOut->sType), gFileTypes[uType].sType);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The value of a header, "" if there is none. sHeaders is the whole text of them.
static void GetHeader(const char *sHeaders, const char *sName, char *sOut, uint uSize)
{
	const uint uName = strlen(sName);
	sOut[0] = '\0';
	for(const char *pLine = sHeaders; *pLine; )
	{
		const char *pEnd = pLine;
		while(*pEnd && *pEnd != '\n')
		{
			pEnd++;
		}
		if(strnicmp(pLine, sName, uName) == 0 && pLine[uName] == ':')
		{
			pLine += uName + 1;
			uint uLength = 0;
			while(pLine < pEnd && uLength < uSize - 1)
			{
				sOut[uLength++] = *pLine++;
			}
			sOut[uLength] = '\0';
			Trim(sOut);
			return;
		}
		pLine = *pEnd ? pEnd + 1 : pEnd;
	}
}

//"text/html; charset=utf-8" to the type and the character set.
static void SplitType(const char *sValue, HttpResponse *pOut)
{
	CopyText(pOut->sType, sizeof(pOut->sType), sValue);
	LCase(pOut->sType);
	const int iCharset = InStr("charset=", pOut->sType);
	if(iCharset >= 0)
	{
		const char *pName = pOut->sType + iCharset + 8;
		uint uLength = 0;
		for(; *pName && *pName != ';' && uLength < sizeof(pOut->sCharset) - 1; pName++)
		{
			if(*pName != '"' && *pName != '\'' && *pName != ' ')
			{
				pOut->sCharset[uLength++] = *pName;
			}
		}
		pOut->sCharset[uLength] = '\0';
	}
	const int iEnd = IndexOf(pOut->sType, ';');
	if(iEnd >= 0)
	{
		pOut->sType[iEnd] = '\0';
	}
	Trim(pOut->sType);
}

//Where the headers end, the first byte of the body. 0 if not all of them are there.
static uint HeadersEnd(const char *pText, uint uLength)
{
	for(uint uAt = 0; uAt + 1 < uLength; uAt++)
	{
		if(pText[uAt] == '\n' && pText[uAt + 1] == '\n')
		{
			return uAt + 2;
		}
		if(uAt + 2 < uLength && pText[uAt] == '\n' && pText[uAt + 1] == '\r' && pText[uAt + 2] == '\n')
		{
			return uAt + 3;
		}
	}
	return 0;
}

//A body in chunks: each has its size in hexadecimal, a line break, the bytes, and a line break. The last has size 0.
//	The bytes are moved together in place, as far as they have come, and only what is not complete yet is left after them.
class ChunkReader {

public:
	ChunkReader(void) { this->uLeft = 0; this->uBodyEnd = 0; this->bDone = false; this->bInChunk = false; }

	//False if it is not in chunks. *pLength becomes the length of the body and what is left over.
	bool Read(char *pData, uint *pLength)
	{
		uint uAt = this->uBodyEnd;
		while(!this->bDone && uAt < *pLength)
		{
			if(this->bInChunk)
			{
				const uint uBytes = (*pLength - uAt < this->uLeft) ? *pLength - uAt : this->uLeft;
				memmove(pData + this->uBodyEnd, pData + uAt, uBytes);
				this->uBodyEnd += uBytes;
				this->uLeft -= uBytes;
				uAt += uBytes;
				this->bInChunk = this->uLeft > 0;
				continue;
			}
			//The line with the size, after the line break of the chunk before.
			uint uLine = uAt;
			while(uLine < *pLength && (pData[uLine] == '\r' || pData[uLine] == '\n'))
			{
				uLine++;
			}
			uint uSize = 0;
			uint uDigits = 0;
			while(uLine < *pLength && isxdigit(pData[uLine]) && uDigits < 8)
			{
				const char cDigit = ToLower(pData[uLine++]);
				uSize = uSize * 16 + (isdigit(cDigit) ? cDigit - '0' : cDigit - 'a' + 10);
				uDigits++;
			}
			while(uLine < *pLength && pData[uLine] != '\n')
			{
				uLine++;
			}
			if(uLine >= *pLength)
			{
				break; //The rest of the line has to come.
			}
			if(!uDigits || uSize > HTTP_MAX_BODY)
			{
				return false;
			}
			uAt = uLine + 1;
			this->uLeft = uSize;
			this->bInChunk = uSize > 0;
			this->bDone = !uSize;
		}
		const uint uRest = this->bDone ? 0 : *pLength - uAt;
		memmove(pData + this->uBodyEnd, pData + uAt, uRest);
		*pLength = this->uBodyEnd + uRest;
		return true;
	}

	uint uBodyEnd;		//The bytes of the body so far.
	bool bDone;

private:
	uint uLeft;			//Of this chunk.
	bool bInChunk;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One request, without following redirects: then sLocation is where to go.
static bool Request(const char *sUrl, const char *sPost, HTTPPROGRESS *pProgress, HttpResponse *pOut, char *sLocation)
{
	char sHost[URL_MAX_HOST];
	char sPath[URL_MAX];
	uint uPort, uIp;
	if(!Url::Split(sUrl, sHost, &uPort, sPath))
	{
		return Fail(pOut, "This address is not valid.");
	}
	if(!Network::Resolve(sHost, &uIp))
	{
		snprintf(pOut->sError, sizeof(pOut->sError), "There is no server named %s, or the network is not connected.", sHost);
		return false;
	}
	TcpConnection Connection;
	if(pProgress->bCancel || !Connection.Connect(uIp, uPort, CONNECT_TIMEOUT))
	{
		snprintf(pOut->sError, sizeof(pOut->sError), "%s does not answer.", sHost);
		return false;
	}

	TextBuffer Out;
	Out.Add(sPost ? "POST " : "GET ");
	Out.Add(sPath);
	Out.Add(" HTTP/1.1\r\nHost: ");
	Out.Add(sHost);
	if(uPort != 80)
	{
		Out.Add(':');
		Out.AddNumber(uPort);
	}
	Out.Add("\r\nUser-Agent: TediOS-Browser/1.0\r\nAccept: text/html, text/*;q=0.9, image/png, image/bmp, */*;q=0.5\r\n"
		"Accept-Encoding: identity\r\nConnection: close\r\n");
	if(sPost)
	{
		Out.Add("Content-Type: application/x-www-form-urlencoded\r\nContent-Length: ");
		Out.AddNumber(strlen(sPost));
		Out.Add("\r\n");
	}
	Out.Add("\r\n");
	if(sPost)
	{
		Out.Add(sPost);
	}
	if(Connection.Send(Out.Text(), Out.Length()) != Out.Length())
	{
		return Fail(pOut, "The request could not be sent.");
	}

	TextBuffer *pBody = &pOut->Body;
	ChunkReader Chunks;
	bool bInBody = false;
	bool bChunked = false;
	bool bHasLength = false;
	uint uTotal = 0;
	uint uWaited = 0;
	while(true)
	{
		if(pProgress->bCancel)
		{
			return Fail(pOut, "Stopped.");
		}
		if(!pBody->Reserve(RECEIVE_STEP))
		{
			return Fail(pOut, "There is not enough memory for it.");
		}
		const uint uBytes = Connection.Receive(pBody->Data() + pBody->Length(), RECEIVE_STEP, WAIT_STEP);
		if(uBytes == NET_TIMEOUT)
		{
			uWaited += WAIT_STEP;
			if(uWaited >= IDLE_TIMEOUT)
			{
				return Fail(pOut, "The server stopped answering.");
			}
			continue;
		}
		uWaited = 0;
		const bool bEnd = (uBytes == 0 || uBytes == NET_ERROR);
		if(!bEnd)
		{
			pBody->SetLength(pBody->Length() + uBytes);
			pBody->Cut(pBody->Length());
		}

		if(!bInBody)
		{
			const uint uHeaders = HeadersEnd(pBody->Text(), pBody->Length());
			if(!uHeaders)
			{
				if(bEnd || pBody->Length() > HTTP_MAX_HEADERS)
				{
					return Fail(pOut, "The answer of the server is not HTTP.");
				}
				continue;
			}
			TextBuffer Headers;
			Headers.Add(pBody->Text(), uHeaders);
			const uint uRest = pBody->Length() - uHeaders;
			memmove(pBody->Data(), pBody->Data() + uHeaders, uRest);
			pBody->Cut(uRest);
			if(strncmp(Headers.Text(), "HTTP/1.", 7) != 0 || Headers.Length() < 12)
			{
				return Fail(pOut, "The answer of the server is not HTTP.");
			}
			pOut->uStatus = atoi(Headers.Text() + 9);
			if(pOut->uStatus >= 100 && pOut->uStatus < 200)
			{
				continue; //Only "go on": the real answer comes after it.
			}

			char sValue[URL_MAX];
			GetHeader(Headers.Text(), "Location", sValue, sizeof(sValue));
			const uint uStatus = pOut->uStatus;
			if(sValue[0] && (uStatus == 301 || uStatus == 302 || uStatus == 303 || uStatus == 307 || uStatus == 308))
			{
				strcpy(sLocation, sValue);
				return true;
			}
			GetHeader(Headers.Text(), "Content-Type", sValue, sizeof(sValue));
			SplitType(sValue, pOut);
			GetHeader(Headers.Text(), "Content-Encoding", sValue, sizeof(sValue));
			if(sValue[0] && strcmpi(sValue, "identity") != 0)
			{
				return Fail(pOut, "The server sent it compressed, which was not asked for.");
			}
			GetHeader(Headers.Text(), "Transfer-Encoding", sValue, sizeof(sValue));
			bChunked = InStrI("chunked", sValue) >= 0;
			GetHeader(Headers.Text(), "Content-Length", sValue, sizeof(sValue));
			bHasLength = !bChunked && isdigit(sValue[0]);
			uTotal = bHasLength ? atoi(sValue) : 0;
			if(strlen(sValue) > 9 || uTotal > HTTP_MAX_BODY)
			{
				return Fail(pOut, "It is larger than 32 MB.");
			}
			if(uStatus == 204 || uStatus == 304)
			{
				bHasLength = true;
				uTotal = 0;
			}
			pProgress->uTotal = uTotal;
			bInBody = true;
		}

		if(bChunked)
		{
			uint uLength = pBody->Length();
			if(!Chunks.Read(pBody->Data(), &uLength))
			{
				return Fail(pOut, "The answer of the server is damaged.");
			}
			pBody->Cut(uLength);
		}
		pProgress->uReceived = pBody->Length();
		if(pBody->Length() > HTTP_MAX_BODY)
		{
			return Fail(pOut, "It is larger than 32 MB.");
		}
		if(bChunked ? Chunks.bDone : (bHasLength && pBody->Length() >= uTotal))
		{
			pBody->Cut(bChunked ? Chunks.uBodyEnd : uTotal);
			return true;
		}
		if(bEnd)
		{
			//Without a length this is how it ends.
			return (bChunked || bHasLength || uBytes == NET_ERROR) ? Fail(pOut, "The connection was lost before all of it was there.") : true;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool HttpFetch(const char *sUrl, const char *sPost, bool bLocal, HTTPPROGRESS *pProgress, HttpResponse *pOut)
{
	CopyText(pOut->sUrl, sizeof(pOut->sUrl), sUrl);
	for(uint uRedirects = 0; uRedirects <= MAX_REDIRECTS; uRedirects++)
	{
		if(Url::Is(pOut->sUrl, "file"))
		{
			//A page of the web must not see the files of this system.
			return bLocal ? ReadLocalFile(pOut->sUrl, pProgress, pOut) : Fail(pOut, "A page of the web can not open files.");
		}
		if(Url::Is(pOut->sUrl, "https"))
		{
			pOut->bNeedsHttps = true;
			return Fail(pOut, "This page is only there over HTTPS, which this browser can not do yet.");
		}
		if(!Url::Is(pOut->sUrl, "http"))
		{
			return Fail(pOut, "This browser can not open this kind of address.");
		}

		char sLocation[URL_MAX];
		char sNext[URL_MAX];
		sLocation[0] = '\0';
		pOut->Body.Clear();
		pOut->sCharset[0] = '\0';
		if(!Request(pOut->sUrl, sPost, pProgress, pOut, sLocation))
		{
			return false;
		}
		if(!sLocation[0])
		{
			return true;
		}
		if(!Url::Resolve(pOut->sUrl, sLocation, sNext))
		{
			return Fail(pOut, "The server sent it on to an address that is not valid.");
		}
		strcpy(pOut->sUrl, sNext);
		bLocal = false;
		if(pOut->uStatus != 307 && pOut->uStatus != 308)
		{
			sPost = NULL; //The form was taken, this is the page that follows.
		}
	}
	return Fail(pOut, "The server keeps sending it on to other addresses.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

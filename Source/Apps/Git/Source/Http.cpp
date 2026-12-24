////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_HTTP_CPP_
#define _GIT_HTTP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions and the class of Http.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Http.h"
#include "Output.h"
#include "../../../Common/Tls/TlsConnection.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		20000
#define ANSWER_TIMEOUT		120000		//A server can need long to put a large repository together.
#define BUFFER_SIZE			32768
#define MAX_HEADERS			200

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsUrl(const char *sText)
{
	if(InStr("://", sText) > 0)
	{
		return true;
	}
	const int iAt = IndexOf(sText, '@');
	const int iColon = IndexOf(sText, ':');
	return iAt > 0 && iColon > iAt && IndexOf(sText, '\\') < 0;
}

static int HexValue(char c)
{
	c = ToLower(c);
	return isdigit(c) ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

//The user or password of an address, where "%40" is a "@". False if it is too long.
static bool Decode(const char *pFrom, uint uLength, char *sOut, uint uSize)
{
	uint uOut = 0;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		char c = pFrom[uChar];
		if(c == '%' && uChar + 2 < uLength && HexValue(pFrom[uChar + 1]) >= 0 && HexValue(pFrom[uChar + 2]) >= 0)
		{
			c = (char)(HexValue(pFrom[uChar + 1]) * 16 + HexValue(pFrom[uChar + 2]));
			uChar += 2;
		}
		if(uOut + 1 >= uSize || !c)
		{
			return false;
		}
		sOut[uOut++] = c;
	}
	sOut[uOut] = '\0';
	return true;
}

bool ParseUrl(const char *sText, URL *pOut)
{
	memset(pOut, 0, sizeof(URL));
	if(strnicmp(sText, "https://", 8) == 0)
	{
		pOut->bSecure = true;
		sText += 8;
	}
	else if(strnicmp(sText, "http://", 7) == 0)
	{
		sText += 7;
	}
	else{
		return Fail("Git on TediOS can not use this kind of address, only https:// and http://: %s", sText);
	}
	uint uHost = 0;
	while(sText[uHost] && sText[uHost] != '/' && sText[uHost] != '?')
	{
		uHost++;
	}
	const char *sPath = sText + uHost;

	//"user:password@" is before the last "@".
	for(uint uAt = uHost; uAt-- > 0; )
	{
		if(sText[uAt] == '@')
		{
			uint uUser = 0;
			while(uUser < uAt && sText[uUser] != ':')
			{
				uUser++;
			}
			if(!Decode(sText, uUser, pOut->sUser, URL_MAX_USER)
				|| (uUser < uAt && !Decode(sText + uUser + 1, uAt - uUser - 1, pOut->sPassword, URL_MAX_USER)))
			{
				return Fail("The user or the password in the address is not valid.");
			}
			sText += uAt + 1;
			uHost -= uAt + 1;
			break;
		}
	}
	pOut->uPort = pOut->bSecure ? 443 : 80;
	for(uint uChar = 0; uChar < uHost; uChar++)
	{
		if(sText[uChar] == ':')
		{
			pOut->uPort = 0;
			for(uint uDigit = uChar + 1; uDigit < uHost && pOut->uPort < 100000; uDigit++)
			{
				pOut->uPort = isdigit(sText[uDigit]) ? pOut->uPort * 10 + (uint)(sText[uDigit] - '0') : 100000;
			}
			uHost = uChar;
			break;
		}
	}
	if(!uHost || uHost >= URL_MAX_HOST || !pOut->uPort || pOut->uPort > 65535 || strlen(sPath) + 1 >= URL_MAX_PATH)
	{
		return Fail("This address is not valid.");
	}
	memcpy(pOut->sHost, sText, uHost);
	for(uint uChar = 0; uChar < uHost; uChar++)
	{
		const char c = pOut->sHost[uChar];
		if(!isdigit(c) && !IsLower(ToLower(c)) && c != '.' && c != '-' && c != '_')
		{
			return Fail("This address is not valid.");
		}
	}
	//What does not belong into an address would end up in the request.
	uint uOut = 0;
	if(*sPath != '/')
	{
		pOut->sPath[uOut++] = '/';
	}
	for(; *sPath; sPath++)
	{
		if((byte)*sPath <= ' ' || (byte)*sPath >= 127)
		{
			if(uOut + 4 >= URL_MAX_PATH)
			{
				return Fail("This address is not valid.");
			}
			uOut += snprintf(pOut->sPath + uOut, 4, "%%%02X", (byte)*sPath);
			continue;
		}
		pOut->sPath[uOut++] = *sPath;
		if(uOut + 4 >= URL_MAX_PATH)
		{
			return Fail("This address is not valid.");
		}
	}
	pOut->sPath[uOut] = '\0';
	return true;
}

void FormatUrl(const URL *pUrl, char *sOut, uint uSize)
{
	char sPort[16];
	snprintf(sPort, sizeof(sPort), ":%u", pUrl->uPort);
	snprintf(sOut, uSize, "%s%s%s%s", pUrl->bSecure ? "https://" : "http://", pUrl->sHost,
		pUrl->uPort == (pUrl->bSecure ? 443u : 80u) ? "" : sPort, pUrl->sPath);
}

bool SameServer(const URL *pFirst, const URL *pSecond)
{
	return pFirst->bSecure == pSecond->bSecure && pFirst->uPort == pSecond->uPort && strcmpi(pFirst->sHost, pSecond->sHost) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpRequest::HttpRequest(void)
{
	this->pConnection = NULL;
	this->bSecure = false;
	this->pBuffer = (byte *)Allocate(NULL, BUFFER_SIZE);
	this->uFilled = 0;
	this->uPosition = 0;
	this->uStatus = 0;
	this->sType[0] = '\0';
	this->sLocation[0] = '\0';
	this->bChunked = false;
	this->bLength = false;
	this->bFirstChunk = true;
	this->bEnd = false;
	this->uLeft = 0;
}

HttpRequest::~HttpRequest(void)
{
	delete this->pConnection;
	free(this->pBuffer);
}

bool HttpRequest::Connect(const URL *pUrl)
{
	uint uIp;
	if(!Network::Resolve(pUrl->sHost, &uIp))
	{
		return Cancelled() ? false : Fail("The server %s was not found. Is the network connected?", pUrl->sHost);
	}
	this->bSecure = pUrl->bSecure;
	if(this->bSecure)
	{
		TlsConnection *pTls = new TlsConnection;
		this->pConnection = pTls;
		return pTls->Connect(pUrl->sHost, uIp, pUrl->uPort, CONNECT_TIMEOUT)
			|| (Cancelled() ? false : Fail("Could not connect to %s: %s", pUrl->sHost, pTls->ErrorText()));
	}
	this->pConnection = new TcpConnection;
	return this->pConnection->Connect(uIp, pUrl->uPort, CONNECT_TIMEOUT)
		|| (Cancelled() ? false : Fail("Could not connect to %s, port %u.", pUrl->sHost, pUrl->uPort));
}

bool HttpRequest::Send(const void *pData, uint uBytes)
{
	return !uBytes || this->pConnection->Send(pData, uBytes) == uBytes || (Cancelled() ? false : Fail("The connection to the server was lost."));
}

//Bytes of the answer into the empty buffer. 0 at the end, HTTP_FAILED after Fail().
uint HttpRequest::Fill(void)
{
	this->uPosition = 0;
	this->uFilled = 0;
	const uint uBytes = this->pConnection->Receive(this->pBuffer, BUFFER_SIZE, ANSWER_TIMEOUT);
	if(uBytes == NET_TIMEOUT)
	{
		if(!Cancelled())
		{
			Fail("The server does not answer.");
		}
		return HTTP_FAILED;
	}
	if(uBytes == NET_ERROR)
	{
		if(Cancelled())
		{
			return HTTP_FAILED;
		}
		if(this->bSecure && ((TlsConnection *)this->pConnection)->WasCutOff())
		{
			return 0;		//Whether this was all is known from the headers.
		}
		Fail("The connection to the server was lost.");
		return HTTP_FAILED;
	}
	this->uFilled = uBytes;
	return uBytes;
}

uint HttpRequest::ReadRaw(void *pOut, uint uMaxBytes)
{
	if(this->uPosition == this->uFilled)
	{
		const uint uResult = this->Fill();
		if(!uResult || uResult == HTTP_FAILED)
		{
			return uResult;
		}
	}
	uint uBytes = this->uFilled - this->uPosition;
	uBytes = (uBytes < uMaxBytes) ? uBytes : uMaxBytes;
	memcpy(pOut, this->pBuffer + this->uPosition, uBytes);
	this->uPosition += uBytes;
	return uBytes;
}

//A line without its end. What does not fit is left out.
bool HttpRequest::ReadLine(char *sOut, uint uSize)
{
	uint uLength = 0;
	char c;
	while(true)
	{
		const uint uResult = this->ReadRaw(&c, 1);
		if(uResult != 1)
		{
			return uResult ? false : Fail("The answer of the server is not complete.");
		}
		if(c == '\n')
		{
			break;
		}
		if(uLength + 1 < uSize)
		{
			sOut[uLength++] = c;
		}
	}
	uLength -= (uLength && sOut[uLength - 1] == '\r') ? 1 : 0;
	sOut[uLength] = '\0';
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//If the line is this header: its value, otherwise NULL.
static const char *HeaderValue(const char *sLine, const char *sName)
{
	const uint uLength = strlen(sName);
	if(strnicmp(sLine, sName, uLength) != 0 || sLine[uLength] != ':')
	{
		return NULL;
	}
	sLine += uLength + 1;
	while(*sLine == ' ' || *sLine == '\t')
	{
		sLine++;
	}
	return sLine;
}

bool HttpRequest::Start(const URL *pUrl, const char *sAuthorization, const char *sContentType, const char *sAccept, const ByteBuffer *pBody,
	const char *sBodyFile, Progress *pShown)
{
	ByteBuffer Headers;
	File Input;
	ui64 uFileSize = 0;
	if(sBodyFile)
	{
		if(!Input.Open(sBodyFile, FILE_READ))
		{
			return FailFile("Could not open", sBodyFile);
		}
		uFileSize = Input.Size();
	}
	if(!this->Connect(pUrl))
	{
		return false;
	}
	Headers.AddText(pBody ? "POST " : "GET ");
	Headers.AddText(pUrl->sPath);
	Headers.AddFormat(" HTTP/1.1\r\nHost: %s", pUrl->sHost);
	if(pUrl->uPort != (pUrl->bSecure ? 443u : 80u))
	{
		Headers.AddFormat(":%u", pUrl->uPort);
	}
	Headers.AddFormat("\r\nUser-Agent: %s\r\nAccept: %s\r\nConnection: close\r\n", GIT_AGENT, sAccept);
	if(sAuthorization && sAuthorization[0])
	{
		Headers.AddFormat("Authorization: %s\r\n", sAuthorization);
	}
	if(pBody)
	{
		Headers.AddFormat("Content-Type: %s\r\nContent-Length: %llu\r\n", sContentType, (ui64)pBody->Size() + uFileSize);
	}
	Headers.AddText("\r\n");
	if(!this->Send(Headers.Data(), (uint)Headers.Size()) || (pBody && !this->Send(pBody->Data(), (uint)pBody->Size())))
	{
		return false;
	}
	for(ui64 uSent = 0; uSent < uFileSize; )
	{
		const uint uBytes = Input.Read(this->pBuffer, BUFFER_SIZE);
		if(!uBytes || uBytes == FILE_ERROR)
		{
			return FailFile("Could not read", sBodyFile);
		}
		if(!this->Send(this->pBuffer, uBytes))
		{
			return false;
		}
		uSent += uBytes;
		if(pShown)
		{
			pShown->UpdateBytes(uSent);
		}
	}

	char sLine[URL_MAX_PATH + URL_MAX_HOST + 64];
	do {
		if(!this->ReadLine(sLine, sizeof(sLine)))
		{
			return false;
		}
		const int iSpace = IndexOf(sLine, ' ');
		if(strncmp(sLine, "HTTP/1.", 7) != 0 || iSpace < 0)
		{
			return Fail("%s does not answer like a web server.", pUrl->sHost);
		}
		this->uStatus = 0;
		for(const char *sDigit = sLine + iSpace + 1; isdigit(*sDigit) && this->uStatus < 1000; sDigit++)
		{
			this->uStatus = this->uStatus * 10 + (uint)(*sDigit - '0');
		}
		for(uint uHeader = 0; ; uHeader++)
		{
			const char *sValue;
			if(uHeader > MAX_HEADERS)
			{
				return Fail("The answer of the server has too many headers.");
			}
			if(!this->ReadLine(sLine, sizeof(sLine)))
			{
				return false;
			}
			if(!sLine[0])
			{
				break;
			}
			if((sValue = HeaderValue(sLine, "Content-Type")) != NULL)
			{
				snprintf(this->sType, sizeof(this->sType), "%s", sValue);
			}
			else if((sValue = HeaderValue(sLine, "Location")) != NULL)
			{
				snprintf(this->sLocation, sizeof(this->sLocation), "%s", sValue);
			}
			else if((sValue = HeaderValue(sLine, "Transfer-Encoding")) != NULL)
			{
				this->bChunked = (InStrI("chunked", sValue) >= 0);
			}
			else if((sValue = HeaderValue(sLine, "Content-Length")) != NULL)
			{
				this->bLength = isdigit(*sValue);
				for(this->uLeft = 0; isdigit(*sValue); sValue++)
				{
					this->uLeft = this->uLeft * 10 + (uint)(*sValue - '0');
				}
			}
		}
	} while(this->uStatus / 100 == 1);		//"100 Continue" comes before the answer.
	if(this->bChunked)
	{
		this->bLength = false;
		this->uLeft = 0;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint HttpRequest::Read(void *pOut, uint uMaxBytes)
{
	if(this->bEnd || !uMaxBytes)
	{
		return 0;
	}
	if(this->bChunked && !this->uLeft)
	{
		//The size of the next chunk, in hexadecimal. There is an empty line after each chunk.
		char sLine[256];
		if((!this->bFirstChunk && !this->ReadLine(sLine, sizeof(sLine))) || !this->ReadLine(sLine, sizeof(sLine)))
		{
			return HTTP_FAILED;
		}
		this->bFirstChunk = false;
		if(HexValue(sLine[0]) < 0)
		{
			Fail("The answer of the server is not valid.");
			return HTTP_FAILED;
		}
		for(const char *sDigit = sLine; HexValue(*sDigit) >= 0 && this->uLeft < ((ui64)1 << 56); sDigit++)
		{
			this->uLeft = this->uLeft * 16 + (uint)HexValue(*sDigit);
		}
		if(!this->uLeft)
		{
			this->bEnd = true;
			return 0;
		}
	}
	if(this->bLength && !this->uLeft)
	{
		this->bEnd = true;
		return 0;
	}
	const bool bLimit = this->bLength || this->bChunked;
	const uint uBytes = this->ReadRaw(pOut, (bLimit && this->uLeft < uMaxBytes) ? (uint)this->uLeft : uMaxBytes);
	if(uBytes == HTTP_FAILED)
	{
		return uBytes;
	}
	if(!uBytes)
	{
		this->bEnd = true;
		if(bLimit)
		{
			Fail("The connection to the server was lost.");
			return HTTP_FAILED;
		}
		return 0;
	}
	this->uLeft -= bLimit ? uBytes : 0;
	return uBytes;
}

bool HttpRequest::ReadExact(void *pOut, uint uBytes)
{
	for(uint uDone = 0; uDone < uBytes; )
	{
		const uint uRead = this->Read((byte *)pOut + uDone, uBytes - uDone);
		if(!uRead || uRead == HTTP_FAILED)
		{
			return uRead ? false : Fail("The answer of the server is not complete.");
		}
		uDone += uRead;
	}
	return true;
}

bool HttpRequest::FailStatus(const URL *pUrl)
{
	char sText[512];
	uint uLength = 0;
	const char *sReason = (this->uStatus == 401) ? "the user or the password is wrong" : (this->uStatus == 403) ? "this is not allowed"
		: (this->uStatus == 404) ? "there is no such repository" : (this->uStatus / 100 == 5) ? "the server has a problem" : "it did not work";
	//Many servers say more in the text, but some have a page with HTML there.
	if(strnicmp(this->sType, "text/plain", 10) == 0)
	{
		uint uRead;
		while(uLength < sizeof(sText) - 1 && (uRead = this->Read(sText + uLength, sizeof(sText) - 1 - uLength)) != 0 && uRead != HTTP_FAILED)
		{
			uLength += uRead;
		}
	}
	sText[uLength] = '\0';
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		sText[uChar] = ((byte)sText[uChar] < ' ') ? ' ' : sText[uChar];
	}
	Trim(sText);
	return Fail("%s: %s (%u).%s%s", pUrl->sHost, sReason, this->uStatus, sText[0] ? "\nThe server says: " : "", sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

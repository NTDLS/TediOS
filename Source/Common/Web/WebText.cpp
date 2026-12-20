////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEB_WEBTEXT_CPP_
#define _WEB_WEBTEXT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebText.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "WebText.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebText::WebText(void)
{
	this->pText = NULL;
	this->uLength = 0;
	this->uSize = 0;
	this->bFailed = false;
}

WebText::~WebText(void)
{
	free(this->pText);
}

void WebText::Add(const char *sText)
{
	this->AddBytes(sText, strlen(sText));
}

//There is always a null after the text.
void WebText::AddBytes(const char *pBytes, uint uCount)
{
	if(this->uLength + uCount + 1 > this->uSize)
	{
		const uint uNew = (this->uLength + uCount + 1) * 2;
		char *pNew = (char *)realloc(this->pText, uNew);
		if(!pNew)
		{
			this->bFailed = true;
			return;
		}
		this->pText = pNew;
		this->uSize = uNew;
	}
	memcpy(this->pText + this->uLength, pBytes, uCount);
	this->uLength += uCount;
	this->pText[this->uLength] = '\0';
}

void WebText::AddHtml(const char *sText)
{
	for(; *sText; sText++)
	{
		const char sChar[2] = { *sText, '\0' };
		switch(*sText)
		{
			case '<':	this->Add("&lt;"); break;
			case '>':	this->Add("&gt;"); break;
			case '&':	this->Add("&amp;"); break;
			case '"':	this->Add("&quot;"); break;
			default:	this->Add(sChar); break;
		}
	}
}

void WebText::AddUrl(const char *sText)
{
	for(; *sText; sText++)
	{
		char sChar[8] = { *sText, '\0' };
		if(!isalnum((uchar)*sText) && IndexOf("-_.~", *sText) < 0)
		{
			snprintf(sChar, sizeof(sChar), "%%%02X", (uint)(uchar)*sText);
		}
		this->Add(sChar);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

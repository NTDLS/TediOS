////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_BROWSERDATA_CPP_
#define _BROWSER_BROWSERDATA_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of BrowserData.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"

#include "BrowserData.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_HOME		"Start.html"
#define DEFAULT_SEARCH		"https://frogfind.com/?q=%s"
#define DEFAULT_HISTORY		200
#define MAX_HISTORY			2000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PageList::PageList(const char *sFile, uint uMaximum)
{
	AppSettings::GetPath(BROWSER_NAME, sFile, this->sPath);
	this->pPages = NULL;
	this->uCount = 0;
	this->uSize = 0;
	this->uMaximum = uMaximum;
}

PageList::~PageList(void)
{
	this->Clear();
	free(this->pPages);
}

void PageList::Clear(void)
{
	while(this->uCount)
	{
		free(this->pPages[--this->uCount].sUrl);
	}
}

void PageList::Remove(uint uIndex)
{
	if(uIndex < this->uCount)
	{
		free(this->pPages[uIndex].sUrl);
		this->uCount--;
		memmove(&this->pPages[uIndex], &this->pPages[uIndex + 1], (this->uCount - uIndex) * sizeof(PAGE));
	}
}

int PageList::Find(const char *sUrl) const
{
	for(uint uPage = 0; uPage < this->uCount; uPage++)
	{
		if(strcmp(this->pPages[uPage].sUrl, sUrl) == 0)
		{
			return uPage;
		}
	}
	return -1;
}

bool PageList::Append(const char *sTitle, const char *sUrl, const char *sTime)
{
	if(!this->uMaximum)
	{
		return true;
	}
	while(this->uCount >= this->uMaximum)
	{
		this->Remove(0);
	}
	if(this->uCount == this->uSize)
	{
		const uint uNew = this->uSize ? this->uSize * 2 : 32;
		PAGE *pNew = (PAGE *)realloc(this->pPages, uNew * sizeof(PAGE));
		if(!pNew)
		{
			return false;
		}
		this->pPages = pNew;
		this->uSize = uNew;
	}
	PAGE *pPage = &this->pPages[this->uCount];
	pPage->sUrl = CopyString(sUrl);
	if(!pPage->sUrl)
	{
		return false;
	}
	CopyText(pPage->sTitle, sizeof(pPage->sTitle), *sTitle ? sTitle : sUrl);
	CopyText(pPage->sTime, sizeof(pPage->sTime), sTime);
	this->uCount++;
	return true;
}

void PageList::Add(const char *sTitle, const char *sUrl)
{
	SystemDate Date;
	SystemTime Time;
	char sTime[20];
	GetDate(&Date);
	GetTime(&Time);
	snprintf(sTime, sizeof(sTime), "%04u-%02u-%02u %02u:%02u", (uint)Date.Year, (uint)Date.Month, (uint)Date.Date, (uint)Time.Hour, (uint)Time.Minute);
	this->Append(sTitle, sUrl, sTime);
}

void PageList::Load(void)
{
	DataDocument Data;
	this->Clear();
	if(!Data.Load(this->sPath))
	{
		return;
	}
	const DataNode *pPages = Data.Find("pages");
	for(const DataNode *pPage = pPages ? pPages->First() : NULL; pPage; pPage = pPage->Next())
	{
		const DataNode *pUrl = pPage->Child("url");
		const DataNode *pTitle = pPage->Child("title");
		const DataNode *pTime = pPage->Child("time");
		if(pUrl && pUrl->Text())
		{
			TextBuffer Title;
			Charset::UTF8ToFont(&Title, (pTitle && pTitle->Text()) ? pTitle->Text() : "");
			this->Append(Title.Text(), pUrl->Text(), (pTime && pTime->Text()) ? pTime->Text() : "");
		}
	}
}

//Between double quotes, as YAML wants it.
static void AddQuoted(TextBuffer *pOut, const char *sText)
{
	pOut->Add('"');
	for(; *sText; sText++)
	{
		if(*sText == '"' || *sText == '\\')
		{
			pOut->Add('\\');
		}
		pOut->Add((byte)*sText < ' ' ? ' ' : *sText);
	}
	pOut->Add('"');
}

//A new file that then takes the place of the old one, so that a full disk does not lose the list.
bool PageList::Save(void)
{
	TextBuffer Out;
	Out.Add("# Browser writes this file.\r\npages:\r\n");
	for(uint uPage = 0; uPage < this->uCount; uPage++)
	{
		TextBuffer Title;
		Charset::FontToUTF8(&Title, this->pPages[uPage].sTitle);
		Out.Add("  - title: ");
		AddQuoted(&Out, Title.Text());
		Out.Add("\r\n    url: ");
		AddQuoted(&Out, this->pPages[uPage].sUrl);
		Out.Add("\r\n    time: ");
		AddQuoted(&Out, this->pPages[uPage].sTime);
		Out.Add("\r\n");
	}

	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	if(!FileSystem::MakeTemporary(this->sPath, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return false;
	}
	const bool bWritten = Output.Write(Out.Text(), Out.Length()) == Out.Length();
	Output.Close();
	if(!bWritten || !FileSystem::Replace(sTemporary, this->sPath))
	{
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool BrowserSettings::Load(char *sError, uint uSize)
{
	char sPath[APPLICATION_MAX_PATH];
	DataDocument Data;
	AppSettings::GetPath(BROWSER_NAME, "Settings.yaml", sPath);
	const bool bRead = Data.Load(sPath) || Data.Error() == DATA_ERROR_FILE;
	if(!bRead)
	{
		snprintf(sError, uSize, "%s, line %u: %s", sPath, Data.ErrorLine(), Data.ErrorText());
	}
	this->bPictures = Data.GetBool("pictures", true);
	this->bStyles = Data.GetBool("styles", true);
	const int iHistory = Data.GetInt("history", DEFAULT_HISTORY);
	this->uHistory = (iHistory < 0) ? 0 : (iHistory > MAX_HISTORY) ? MAX_HISTORY : iHistory;
	const char *sSearch = Data.GetText("search", DEFAULT_SEARCH);
	CopyText(this->sSearch, sizeof(this->sSearch), sSearch);

	//A name is a file or a directory in AppData\Browser.
	const char *sDownloads = Data.GetText("downloads", "Downloads");
	if(sDownloads[0] && sDownloads[1] == ':')
	{
		CopyText(this->sDownloads, sizeof(this->sDownloads), sDownloads);
	}
	else{
		AppSettings::GetPath(BROWSER_NAME, sDownloads, this->sDownloads);
	}
	const char *sHome = Data.GetText("home", DEFAULT_HOME);
	if(InStr("://", sHome) >= 0 || Url::Is(sHome, "about") || (sHome[0] && sHome[1] == ':'))
	{
		if(!Url::FromTyped(sHome, "", this->sHome))
		{
			strcpy(this->sHome, "about:blank");
		}
	}
	else{
		AppSettings::GetPath(BROWSER_NAME, sHome, sPath);
		Url::FromPath(sPath, this->sHome);
	}
	return bRead;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

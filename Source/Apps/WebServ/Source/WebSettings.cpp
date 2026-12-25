////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSETTINGS_CPP_
#define _WEBSERV_WEBSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Text/Text.h"
#include "WebSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_TYPE	"application/octet-stream"	//Browsers save it.

static const struct {
	const char *sExtension;
	const char *sType;
} gTypes[] = {
	{ "html", "text/html; charset=utf-8" },
	{ "htm", "text/html; charset=utf-8" },
	{ "css", "text/css; charset=utf-8" },
	{ "js", "text/javascript; charset=utf-8" },
	{ "mjs", "text/javascript; charset=utf-8" },
	{ "json", "application/json" },
	{ "xml", "application/xml" },
	{ "txt", "text/plain; charset=utf-8" },
	{ "md", "text/plain; charset=utf-8" },
	{ "csv", "text/csv; charset=utf-8" },
	{ "yaml", "text/plain; charset=utf-8" },
	{ "png", "image/png" },
	{ "jpg", "image/jpeg" },
	{ "jpeg", "image/jpeg" },
	{ "gif", "image/gif" },
	{ "bmp", "image/bmp" },
	{ "svg", "image/svg+xml" },
	{ "ico", "image/x-icon" },
	{ "webp", "image/webp" },
	{ "pdf", "application/pdf" },
	{ "zip", "application/zip" },
	{ "wasm", "application/wasm" },
	{ "mp3", "audio/mpeg" },
	{ "wav", "audio/wav" },
	{ "mp4", "video/mp4" },
	{ "woff", "font/woff" },
	{ "woff2", "font/woff2" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText, uSize - 1);
	sOut[uSize - 1] = '\0';
}

WebSettings::WebSettings(void)
{
	this->uPort = WEB_DEFAULT_PORT;
	this->sRoot[0] = '\0';
	this->uIndexCount = 0;
	this->bListing = false;
	this->uMaxClients = WEB_DEFAULT_CLIENTS;
	this->uIdleTime = WEB_DEFAULT_IDLE * 1000;
	this->bLog = true;
	this->bLogFile = true;
	this->uApplicationTime = WEB_DEFAULT_SECONDS * 1000;
	this->uMaxUpload = WEB_DEFAULT_UPLOAD * 1024;
	this->uTypeCount = 0;
	this->uApplicationCount = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebSettings::~WebSettings(void)
{
	for(uint uApplication = 0; uApplication < this->uApplicationCount; uApplication++)
	{
		free(this->Applications[uApplication].sArguments);
	}
}

bool WebSettings::Load(void)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(WEB_NAME, "Settings.yaml", sPath);

	DataDocument Data;
	if(!Data.Load(sPath) && Data.Error() != DATA_ERROR_FILE) //Without the file, everything has its default.
	{
		printf("%s, line %u: %s\n", sPath, Data.ErrorLine(), Data.ErrorText());
		return false;
	}

	const int iPort = Data.GetInt("port", WEB_DEFAULT_PORT);
	const int iClients = Data.GetInt("maxClients", WEB_DEFAULT_CLIENTS);
	const int iIdle = Data.GetInt("idleSeconds", WEB_DEFAULT_IDLE);
	if(iPort < 1 || iPort > 65535 || iClients < 1 || iClients > WEB_MAX_CLIENTS || iIdle < 1 || iIdle > 3600)
	{
		printf("%s: port is 1 to 65535, maxClients 1 to %u, and idleSeconds 1 to 3600.\n", sPath, WEB_MAX_CLIENTS);
		return false;
	}
	const int iSeconds = Data.GetInt("applicationSeconds", WEB_DEFAULT_SECONDS);
	const int iUpload = Data.GetInt("maxUploadKB", WEB_DEFAULT_UPLOAD);
	if(iSeconds < 1 || iSeconds > 3600 || iUpload < 1 || iUpload > WEB_MAX_UPLOAD)
	{
		printf("%s: applicationSeconds is 1 to 3600, and maxUploadKB 1 to %u.\n", sPath, WEB_MAX_UPLOAD);
		return false;
	}
	this->uApplicationTime = iSeconds * 1000;
	this->uMaxUpload = iUpload * 1024;
	this->uPort = iPort;
	this->uMaxClients = iClients;
	this->uIdleTime = iIdle * 1000;
	this->bListing = Data.GetBool("listing", false);
	this->bLog = Data.GetBool("log", true);
	this->bLogFile = Data.GetBool("logFile", true);

	const DataNode *pIndex = Data.Find("index");
	if(!pIndex)
	{
		this->AddIndex("index.html");
		this->AddIndex("index.htm");
	}
	else if(pIndex->Kind() == DATA_LIST)
	{
		for(const DataNode *pName = pIndex->First(); pName; pName = pName->Next())
		{
			this->AddIndex(pName->Text());
		}
	}
	else{
		this->AddIndex(pIndex->Text());
	}

	const DataNode *pTypes = Data.Find("types");
	for(const DataNode *pType = pTypes ? pTypes->First() : NULL; pType && this->uTypeCount < WEB_MAX_TYPES; pType = pType->Next())
	{
		if(pType->Text())
		{
			TYPE *pNew = &this->Types[this->uTypeCount++];
			CopyText(pNew->sExtension, sizeof(pNew->sExtension), pType->Name());
			CopyText(pNew->sType, sizeof(pNew->sType), pType->Text());
		}
	}

	const DataNode *pApplications = Data.Find("applications");
	for(const DataNode *pApplication = pApplications ? pApplications->First() : NULL; pApplication; pApplication = pApplication->Next())
	{
		if(!this->AddApplication(pApplication->Name(), pApplication->Text()))
		{
			return false;
		}
	}
	return this->SetRoot(Data.GetText("root", WEB_DEFAULT_ROOT));
}

//sUrl is like "/guestbook", sCommand is the application and its arguments.
bool WebSettings::AddApplication(const char *sUrl, const char *sCommand)
{
	if(!sUrl || !sCommand || this->uApplicationCount == WEB_MAX_APPLICATIONS)
	{
		printf("applications: each line is an address and an application, like \"/guestbook: GuestBook\", and there are at most %u.\n",
			WEB_MAX_APPLICATIONS);
		return false;
	}
	WEBAPPLICATION *pNew = &this->Applications[this->uApplicationCount];
	while(*sUrl == '/')
	{
		sUrl++;
	}
	pNew->sUrl[0] = '\\';
	CopyText(pNew->sUrl + 1, sizeof(pNew->sUrl) - 1, sUrl);
	uint uUrl = strlen(pNew->sUrl);
	for(uint uAt = 0; uAt < uUrl; uAt++)
	{
		if(pNew->sUrl[uAt] == '/')
		{
			pNew->sUrl[uAt] = '\\';
		}
	}
	while(uUrl && pNew->sUrl[uUrl - 1] == '\\')
	{
		pNew->sUrl[--uUrl] = '\0';
	}

	char sApplication[APPLICATION_MAX_PATH] = "";
	if(!NextArgument(&sCommand, sApplication, sizeof(sApplication)) || !FindInstalledApplication(sApplication, pNew->sPath))
	{
		printf("applications: there is no application %s for /%s.\n", sApplication, sUrl);
		return false;
	}
	if(IsWindowApplication(pNew->sPath))
	{
		printf("applications: %s has a window, so it can not make a page.\n", sApplication);
		return false;
	}
	while(*sCommand == ' ')
	{
		sCommand++;
	}
	pNew->sArguments = DuplicateText(sCommand);
	if(!pNew->sArguments)
	{
		printf("applications: there is not enough memory.\n");
		return false;
	}
	this->uApplicationCount++;
	return true;
}

const WEBAPPLICATION *WebSettings::ApplicationOf(const char *sName) const
{
	for(uint uApplication = 0; uApplication < this->uApplicationCount; uApplication++)
	{
		const WEBAPPLICATION *pApplication = &this->Applications[uApplication];
		const uint uLength = strlen(pApplication->sUrl);
		if(strnicmp(sName, pApplication->sUrl, uLength) == 0 && (!sName[uLength] || (uLength && sName[uLength] == '\\')))
		{
			return pApplication;
		}
	}
	return NULL;
}

void WebSettings::AddIndex(const char *sName)
{
	if(sName && *sName && this->uIndexCount < WEB_MAX_INDEXES)
	{
		CopyText(this->sIndexes[this->uIndexCount++], FILE_MAX_NAME, sName);
	}
}

//A complete path like "C:\Site", or a directory in AppData\WebServ.
bool WebSettings::SetRoot(const char *sText)
{
	char sPath[APPLICATION_MAX_PATH];
	if(sText[0] && sText[1] == ':')
	{
		CopyText(sPath, sizeof(sPath), sText);
	}
	else{
		AppSettings::GetPath(WEB_NAME, sText, sPath);
	}
	if(!FullPath(sPath, this->sRoot))
	{
		printf("The path of the root is too long.\n");
		return false;
	}
	const uint uLength = strlen(this->sRoot);
	if(uLength && this->sRoot[uLength - 1] == '\\')
	{
		this->sRoot[uLength - 1] = '\0';
	}
	SYSFILEINFO Info;
	const bool bWholeDisk = strlen(this->sRoot) == 2;
	if(!bWholeDisk && (!FileSystem::GetFileInfo(this->sRoot, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		printf("There is no directory %s, see root in AppData\\%s\\Settings.yaml.\n", this->sRoot, WEB_NAME);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Those of the settings come first, so they can also replace one that is built in.
const char *WebSettings::TypeOf(const char *sFile) const
{
	const int iDot = LastIndexOf(sFile, '.');
	const char *sExtension = (iDot >= 0) ? sFile + iDot + 1 : "";
	for(uint uType = 0; uType < this->uTypeCount; uType++)
	{
		if(strcmpi(this->Types[uType].sExtension, sExtension) == 0)
		{
			return this->Types[uType].sType;
		}
	}
	for(uint uType = 0; uType < sizeof(gTypes) / sizeof(gTypes[0]); uType++)
	{
		if(strcmpi(gTypes[uType].sExtension, sExtension) == 0)
		{
			return gTypes[uType].sType;
		}
	}
	return DEFAULT_TYPE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

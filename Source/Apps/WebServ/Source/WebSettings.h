////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSETTINGS_H_
#define _WEBSERV_WEBSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The settings of the web server, from AppData\WebServ\Settings.yaml. They are read once, at the start. What is not in
        the file has its default, also when there is no file.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WEB_NAME				"WebServ"	//The directory in AppData.
#define WEB_DEFAULT_PORT		80
#define WEB_DEFAULT_ROOT		"Site"
#define WEB_DEFAULT_CLIENTS		32
#define WEB_MAX_CLIENTS			256
#define WEB_DEFAULT_IDLE		15			//Seconds.
#define WEB_MAX_INDEXES			8
#define WEB_MAX_TYPES			32			//Of the settings, next to those that are built in.
#define WEB_EXTENSION_SIZE		16
#define WEB_TYPE_SIZE			80
#define WEB_MAX_APPLICATIONS	32
#define WEB_DEFAULT_SECONDS		10			//That an application can take.
#define WEB_DEFAULT_UPLOAD		1024		//KB
#define WEB_MAX_UPLOAD			8192

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A page that is made by running an application.
struct WEBAPPLICATION {
	char sUrl[APPLICATION_MAX_PATH];	//Like "\guestbook", as a file of that name in the root. Empty for "/".
	char sPath[APPLICATION_MAX_PATH];
	char *sArguments;					//Allocated.
};

class WebSettings {
public:
	WebSettings(void);
	~WebSettings(void);
	bool Load(void);		//False after displaying what is wrong.

	//The Content-Type of a file, by its extension.
	const char *TypeOf(const char *sFile) const;

	//The application for a file in the root, like "\guestbook", or for what would be in it. NULL if there is none.
	const WEBAPPLICATION *ApplicationOf(const char *sName) const;

	uint uPort;
	char sRoot[APPLICATION_MAX_PATH];				//The directory of the site, without a \ at the end.
	char sIndexes[WEB_MAX_INDEXES][FILE_MAX_NAME];	//The files that are the page of a directory, the first one that is there.
	uint uIndexCount;
	bool bListing;			//Display what is in a directory that has no such file.
	uint uMaxClients;		//Connections at the same time.
	uint uIdleTime;			//Milliseconds that a connection can be silent.
	bool bLog;				//Print each request.
	bool bLogFile;			//Write them to a file too.
	uint uApplicationTime;	//Milliseconds that an application can take for a page.
	uint uMaxUpload;		//Bytes that a browser can send to an application.

private:
	WebSettings(const WebSettings &);
	WebSettings &operator=(const WebSettings &);
	bool SetRoot(const char *sText);
	void AddIndex(const char *sName);
	bool AddApplication(const char *sUrl, const char *sCommand);

	struct TYPE {
		char sExtension[WEB_EXTENSION_SIZE];
		char sType[WEB_TYPE_SIZE];
	};
	TYPE Types[WEB_MAX_TYPES];
	uint uTypeCount;
	WEBAPPLICATION Applications[WEB_MAX_APPLICATIONS];
	uint uApplicationCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

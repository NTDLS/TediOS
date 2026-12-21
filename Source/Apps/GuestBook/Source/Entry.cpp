////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GUESTBOOK_ENTRY_CPP_
#define _GUESTBOOK_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    GUESTBOOK: a page of the web server where visitors leave a message, and an example of an application that makes a page. It is
        started by WEBSERV for each request, see "applications" in AppData\WebServ\Settings.yaml and "Common/Web/WebRequest.h".

    The messages are in AppData\GuestBook\Messages.txt, a line for each: the time, the name and the text, which are encoded
        like in an address. To remove a message, remove its line.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Application/API.h"
#include "../../../Common/Web/WebRequest.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APP_NAME		"GuestBook"
#define NAME_SIZE		161			//40 characters of up to 4 bytes, and the null.
#define TEXT_SIZE		2001		//500
#define MAX_FILE		(256 * 1024) //Then it is full, so that nobody can fill the disk.
#define SHOWN			50			//Messages on the page, the last ones.
#define OPEN_TRIES		30			//Another visitor can be writing: it tries again after OPEN_WAIT milliseconds.
#define OPEN_WAIT		100

static const char gStyle[] = "<style>body{font-family:sans-serif;max-width:36em;margin:2em auto;padding:0 1em;color:#222}"
	"h1{color:#0057a0}.message{border-top:1px solid #ccc;padding:.5em 0}.time{color:#666}.problem{color:#b00020}</style>";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool OpenMessages(File *pFile, uint uMode)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(APP_NAME, "Messages.txt", sPath);
	for(uint uTry = 0; uTry < OPEN_TRIES; uTry++)
	{
		if(pFile->Open(sPath, uMode))
		{
			return true;
		}
		Sleep(OPEN_WAIT);
	}
	return false;
}

//0 if there is no file yet.
static uint MessagesSize(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath(APP_NAME, "Messages.txt", sPath);
	return !FileSystem::GetFileInfo(sPath, &Info) ? 0 : (Info.uSize > 0xFFFFFFFFull) ? 0xFFFFFFFFu : (uint)Info.uSize;
}

//Returns what went wrong, or NULL.
static const char *SaveMessage(const char *sName, const char *sText)
{
	if(MessagesSize() > MAX_FILE)
	{
		return "The guest book is full.";
	}
	SystemDate Date;
	SystemTime Time;
	char sTime[32];
	GetDate(&Date);
	GetTime(&Time);
	snprintf(sTime, sizeof(sTime), "%04d-%02d-%02d %02d:%02d ", Date.Year, Date.Month, Date.Date, Time.Hour, Time.Minute);
	WebText Line;
	Line.Add(sTime);
	Line.AddUrl(sName);
	Line.Add(" ");
	Line.AddUrl(sText);
	Line.Add("\r\n");

	char sDirectory[APPLICATION_MAX_PATH];
	AppSettings::GetPath(APP_NAME, "", sDirectory);
	sDirectory[strlen(sDirectory) - 1] = '\0'; //Without the last backslash.
	FileSystem::CreateDirectory(sDirectory); //The first time, there is none.
	File Output;
	if(Line.Failed() || !OpenMessages(&Output, FILE_WRITE | FILE_CREATE | FILE_APPEND)
		|| Output.Write(Line.Text(), Line.Length()) != Line.Length())
	{
		return "The message could not be saved.";
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Text of a visitor, with its line breaks.
static void AddLines(WebText *pPage, const char *sText)
{
	for(; *sText; sText++)
	{
		const char sChar[2] = { *sText, '\0' };
		if(*sText == '\n')
		{
			pPage->Add("<br>");
		}
		else if(*sText != '\r')
		{
			pPage->AddHtml(sChar);
		}
	}
}

//A line of the file: "2026-12-19 13:05 name text".
static void AddMessage(WebText *pPage, const char *pLine, uint uLength)
{
	uint uSpaces[3];
	uint uCount = 0;
	for(uint uAt = 0; uAt < uLength && uCount < 3; uAt++)
	{
		if(pLine[uAt] == ' ')
		{
			uSpaces[uCount++] = uAt;
		}
	}
	if(uCount < 3)
	{
		return; //Not from this application.
	}
	char sTime[32];
	char sName[NAME_SIZE];
	char sText[TEXT_SIZE];
	WebRequest::Decode(pLine, uSpaces[1], sTime, sizeof(sTime));
	WebRequest::Decode(pLine + uSpaces[1] + 1, uSpaces[2] - uSpaces[1] - 1, sName, sizeof(sName));
	WebRequest::Decode(pLine + uSpaces[2] + 1, uLength - uSpaces[2] - 1, sText, sizeof(sText));
	pPage->Add("<div class=\"message\"><b>");
	pPage->AddHtml(sName);
	pPage->Add("</b> <span class=\"time\">");
	pPage->AddHtml(sTime);
	pPage->Add("</span><br>");
	AddLines(pPage, sText);
	pPage->Add("</div>\n");
}

//The last one first.
static void AddMessages(WebText *pPage)
{
	const uint uSize = MessagesSize();
	if(!uSize)
	{
		pPage->Add("<p>There are no messages yet. Yours can be the first one!</p>");
		return;
	}
	File Input;
	char *pFile = (char *)malloc(uSize);
	const uint uRead = (pFile && OpenMessages(&Input, FILE_READ)) ? Input.Read(pFile, uSize) : FILE_ERROR;
	Input.Close();
	if(uRead == FILE_ERROR)
	{
		free(pFile);
		pPage->Add("<p class=\"problem\">The messages can not be read now.</p>");
		return;
	}

	uint uShown = 0;
	uint uEnd = uRead;
	while(uEnd > 0 && uShown < SHOWN)
	{
		while(uEnd > 0 && (pFile[uEnd - 1] == '\r' || pFile[uEnd - 1] == '\n'))
		{
			uEnd--;
		}
		uint uStart = uEnd;
		while(uStart > 0 && pFile[uStart - 1] != '\n')
		{
			uStart--;
		}
		if(uEnd > uStart)
		{
			AddMessage(pPage, pFile + uStart, uEnd - uStart);
			uShown++;
		}
		uEnd = uStart;
	}
	free(pFile);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Removes the spaces and line breaks at both ends.
static void TrimText(char *sText)
{
	uint uStart = 0;
	uint uEnd = strlen(sText);
	while(uEnd > 0 && (uchar)sText[uEnd - 1] <= ' ')
	{
		uEnd--;
	}
	while(uStart < uEnd && (uchar)sText[uStart] <= ' ')
	{
		uStart++;
	}
	memmove(sText, sText + uStart, uEnd - uStart);
	sText[uEnd - uStart] = '\0';
}

extern "C" int ApplicationMain(void)
{
	WebRequest Request;
	if(!Request.Read())
	{
		printf("\nGUESTBOOK makes a page for WEBSERV, see \"applications\" in AppData\\WebServ\\Settings.yaml.\n");
		return 1;
	}

	char sName[NAME_SIZE] = "";
	char sText[TEXT_SIZE] = "";
	const char *sProblem = NULL;
	if(strcmp(Request.Method(), "POST") == 0)
	{
		Request.GetValue("name", sName, sizeof(sName));
		Request.GetValue("text", sText, sizeof(sText));
		TrimText(sName);
		TrimText(sText);
		sProblem = (sName[0] && sText[0]) ? SaveMessage(sName, sText) : "Please fill in your name and a message.";
		if(!sProblem)
		{
			//To the page with the new message, so that loading it again does not send the form again.
			printf("Status: 303\nLocation: %s\n\n", Request.Path());
			return 0;
		}
	}

	WebText Page;
	Page.Add("Content-Type: text/html; charset=utf-8\n\n<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">"
		"<meta name=\"viewport\" content=\"width=device-width\"><title>Guest book</title>");
	Page.Add(gStyle);
	Page.Add("</head>\n<body><h1>Guest book</h1>\n");
	if(sProblem)
	{
		Page.Add("<p class=\"problem\">");
		Page.AddHtml(sProblem);
		Page.Add("</p>\n");
	}
	Page.Add("<form method=\"post\"><p>Name<br><input name=\"name\" size=\"30\" maxlength=\"40\" value=\"");
	Page.AddHtml(sName);
	Page.Add("\"></p>\n<p>Message<br><textarea name=\"text\" rows=\"4\" cols=\"50\" maxlength=\"500\">");
	Page.AddHtml(sText);
	Page.Add("</textarea></p>\n<p><input type=\"submit\" value=\"Send\"></p></form>\n");
	AddMessages(&Page);
	Page.Add("</body></html>\n");
	if(Page.Failed())
	{
		return 1;
	}
	Console::PutS(Page.Text());
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

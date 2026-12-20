////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSERVER_CPP_
#define _WEBSERV_WEBSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebServer, see WebServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "WebServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ACCEPT_WAIT		500		//Milliseconds: how soon sessions that ended are freed.

static const char gBusy[] = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nRetry-After: 5\r\nConnection: close\r\n\r\n";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebServer::WebServer(const WebSettings *pSettings)
{
	this->pSettings = pSettings;
	this->pSessions = (WebSession **)calloc(pSettings->uMaxClients, sizeof(WebSession *));
	this->uSessions = 0;
	this->bStopping = false;
	this->pLog = new ServiceLog(WEB_NAME, pSettings->bLogFile);
}

WebServer::~WebServer(void)
{
	delete this->pLog;
	free(this->pSessions);
}

bool WebServer::Start(void)
{
	return this->pSessions && this->Listener.Listen(this->pSettings->uPort);
}

uint WebServer::Reap(bool bWait)
{
	uint uLeft = 0;
	for(uint uSlot = 0; uSlot < this->pSettings->uMaxClients; uSlot++)
	{
		WebSession *pSession = this->pSessions[uSlot];
		if(!pSession)
		{
			continue;
		}
		int iExitCode;
		if((!bWait && !pSession->uFinished)
			|| WaitThread(pSession->uThread, bWait ? WAIT_FOREVER : 1000, &iExitCode) == PROGRAM_RUNNING)
		{
			uLeft++;
			continue;
		}
		delete pSession;
		this->pSessions[uSlot] = NULL;
	}
	return uLeft;
}

void WebServer::Run(void)
{
	WebSession *pNext = NULL;
	Keyboard::KillCommand(false);
	while(!Keyboard::KillCommand())
	{
		this->uSessions = this->Reap(false);
		this->pLog->Flush(false);
		if(!pNext)
		{
			pNext = new WebSession();
		}
		if(!this->Listener.Accept(&pNext->Connection, ACCEPT_WAIT))
		{
			continue;
		}

		this->uSessions = this->Reap(false); //Some can have ended while it waited.
		uint uSlot = 0;
		while(uSlot < this->pSettings->uMaxClients && this->pSessions[uSlot])
		{
			uSlot++;
		}
		if(uSlot == this->pSettings->uMaxClients)
		{
			pNext->Connection.SendText(gBusy);
			pNext->Connection.Close();
			continue;
		}

		pNext->pServer = this;
		if(!CreateThread(&WebSession::ThreadProc, pNext, &pNext->uThread))
		{
			pNext->Connection.Close();
			continue; //It is used for the next connection.
		}
		this->pSessions[uSlot] = pNext;
		this->uSessions++;
		pNext = NULL;
	}

	//CTRL+C also ends the waits of the sessions. It is cleared before the waits for their threads, or those end at once too.
	this->bStopping = true;
	this->Listener.Close();
	delete pNext;
	for(uint uSlot = 0; uSlot < this->pSettings->uMaxClients; uSlot++)
	{
		if(this->pSessions[uSlot])
		{
			this->pSessions[uSlot]->Connection.Close();
		}
	}
	Keyboard::KillCommand(false);
	this->Reap(true);
	this->pLog->Flush(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

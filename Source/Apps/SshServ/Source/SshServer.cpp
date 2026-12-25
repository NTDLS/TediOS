////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSHSERV_SSHSERVER_CPP_
#define _SSHSERV_SSHSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SshServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "SshServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ACCEPT_WAIT			500		//Milliseconds: how soon sessions that ended are freed.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshServer::SshServer(const SshSettings *pSettings)
{
	this->pSettings = pSettings;
	this->pSessions = (SshSession **)calloc(pSettings->uMaxClients, sizeof(SshSession *));
	this->bStopping = false;
	this->pLog = new ServiceLog(SSH_NAME, pSettings->bLogFile);
	this->pPassword = new ServicePassword(SSH_NAME);
}

SshServer::~SshServer(void)
{
	delete this->pPassword;
	delete this->pLog;
	free(this->pSessions);
}

bool SshServer::Start(void)
{
	return this->pSessions && this->Listener.Listen(this->pSettings->uPort);
}

void SshServer::Log(const char *sText)
{
	if(this->pSettings->bLog || this->pSettings->bLogFile)
	{
		this->pLog->Write(sText, this->pSettings->bLog);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SshServer::Reap(bool bWait)
{
	for(uint uSlot = 0; uSlot < this->pSettings->uMaxClients; uSlot++)
	{
		SshSession *pSession = this->pSessions[uSlot];
		int iExitCode;
		if(!pSession || (!bWait && !pSession->uFinished)
			|| WaitThread(pSession->uThread, bWait ? WAIT_FOREVER : 1000, &iExitCode) == PROCESS_RUNNING)
		{
			continue;
		}
		delete pSession;
		this->pSessions[uSlot] = NULL;
	}
}

void SshServer::Run(void)
{
	SshSession *pNext = NULL;
	Keyboard::KillCommand(false);
	while(!Keyboard::KillCommand())
	{
		this->Reap(false);
		this->pLog->Flush(false);
		if(!pNext)
		{
			pNext = new SshSession();
			pNext->pServer = this;
		}
		if(!this->Listener.Accept(&pNext->Transport.Connection, ACCEPT_WAIT))
		{
			continue;
		}

		this->Reap(false); //Some can have ended while it waited.
		uint uSlot = 0;
		while(uSlot < this->pSettings->uMaxClients && this->pSessions[uSlot])
		{
			uSlot++;
		}
		if(uSlot == this->pSettings->uMaxClients || !CreateThread(&SshSession::ThreadProc, pNext, &pNext->uThread))
		{
			this->Log("A client was refused, there are too many.");
			pNext->Transport.Connection.Close();
			continue; //It is used for the next one.
		}
		this->pSessions[uSlot] = pNext;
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
			this->pSessions[uSlot]->Transport.Close();
		}
	}
	Keyboard::KillCommand(false);
	this->Reap(true);
	this->pLog->Flush(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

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
#define GUESS_DELAY			500		//Milliseconds for each wrong password before.
#define GUESS_MAX_DELAY		10000
#define GUESS_FORGET		(10 * 60 * 1000)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SshServer::SshServer(const SshSettings *pSettings)
{
	this->pSettings = pSettings;
	this->pSessions = (SshSession **)calloc(pSettings->uMaxClients, sizeof(SshSession *));
	this->bStopping = false;
	this->pLog = new ServiceLog(SSH_NAME, pSettings->bLogFile);
	memset(&this->GuessLock, 0, sizeof(this->GuessLock));
	memset(&this->HashLock, 0, sizeof(this->HashLock));
	memset(this->Guesses, 0, sizeof(this->Guesses));
}

SshServer::~SshServer(void)
{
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
//The wrong passwords of this address. Without bAdd, NULL if there were none. Needs GuessLock.
SshServer::GUESSES *SshServer::FindGuesses(uint uIp, bool bAdd)
{
	const uint uNow = GetTickCount();
	GUESSES *pOldest = &this->Guesses[0];
	for(uint uAt = 0; uAt < GUESS_ADDRESSES; uAt++)
	{
		GUESSES *pGuesses = &this->Guesses[uAt];
		if(pGuesses->uCount && uNow - pGuesses->uLast > GUESS_FORGET)
		{
			pGuesses->uCount = 0;
		}
		if(pGuesses->uCount && pGuesses->uIp == uIp)
		{
			return pGuesses;
		}
		if(!pGuesses->uCount || (pOldest->uCount && uNow - pGuesses->uLast > uNow - pOldest->uLast))
		{
			pOldest = pGuesses;
		}
	}
	if(!bAdd)
	{
		return NULL;
	}
	pOldest->uIp = uIp;
	pOldest->uCount = 0;
	return pOldest;
}

bool SshServer::CheckPassword(uint uIp, const char *sPassword)
{
	uint uDelay = 0;
	{
		MutexGuard Guard(&this->GuessLock);
		const GUESSES *pGuesses = this->FindGuesses(uIp, false);
		uDelay = pGuesses ? pGuesses->uCount * GUESS_DELAY : 0;
	}
	Sleep((uDelay < GUESS_MAX_DELAY) ? uDelay : GUESS_MAX_DELAY);
	bool bGood;
	{
		MutexGuard Guard(&this->HashLock);
		bGood = SshSettings::CheckPassword(sPassword);
	}
	MutexGuard Guard(&this->GuessLock);
	GUESSES *pGuesses = this->FindGuesses(uIp, !bGood);
	if(pGuesses)
	{
		pGuesses->uCount = bGood ? 0 : pGuesses->uCount + 1;
		pGuesses->uLast = GetTickCount();
	}
	return bGood;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

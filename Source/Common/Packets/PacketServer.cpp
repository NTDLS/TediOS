////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKETSERVER_CPP_
#define _PACKETS_PACKETSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PacketServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "PacketServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ACCEPT_WAIT		500		//Milliseconds: how soon Run() sees Stop() and reaps ended sessions.

PacketSession::PacketSession(void)
{
	this->pServer = NULL;
	this->uNumber = 0;
	this->uThread = 0;
	this->uFinished = 0;
}

PacketSession::~PacketSession(void)
{
}

int PacketSession::ThreadProc(void *pArgument)
{
	PacketSession *pSession = (PacketSession *)pArgument;
	if(pSession->OnOpen())
	{
		Packet In;
		while(!pSession->pServer->Stopping())
		{
			if(pSession->Connection.Receive(&In, pSession->IdleTime()))
			{
				if(!pSession->OnPacket(&In))
				{
					break;
				}
			}
			else if(!pSession->Connection.TimedOut() || !pSession->OnIdle())
			{
				break;
			}
		}
	}
	pSession->OnClose();
	pSession->Connection.Close();
	AtomicSwap(&pSession->uFinished, 1); //Now the server may free it.
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PacketServer::PacketServer(void)
{
	this->pSessions = NULL;
	this->uMaxClients = 0;
	this->uPort = 0;
	this->uNextNumber = 1;
	this->bStopping = false;
}

PacketServer::~PacketServer(void)
{
	this->bStopping = true;
	this->Listener.Close();
	this->Reap(true);
	free(this->pSessions);
}

bool PacketServer::Start(uint uPort, uint uMaxClients)
{
	if(this->pSessions || uMaxClients == 0)
	{
		return false;
	}
	this->pSessions = (PacketSession **)calloc(uMaxClients, sizeof(PacketSession *));
	if(!this->pSessions || !this->Listener.Listen(uPort))
	{
		free(this->pSessions);
		this->pSessions = NULL;
		return false;
	}
	this->uMaxClients = uMaxClients;
	this->uPort = uPort;
	this->bStopping = false;
	return true;
}

uint PacketServer::ClientCount(void)
{
	uint uCount = 0;
	for(uint uSlot = 0; uSlot < this->uMaxClients; uSlot++)
	{
		uCount += (this->pSessions[uSlot] && !this->pSessions[uSlot]->uFinished) ? 1 : 0;
	}
	return uCount;
}

void PacketServer::Reap(bool bWait)
{
	for(uint uSlot = 0; uSlot < this->uMaxClients; uSlot++)
	{
		PacketSession *pSession = this->pSessions[uSlot];
		if(!pSession || (!bWait && !pSession->uFinished))
		{
			continue;
		}
		if(bWait && !pSession->uFinished)
		{
			pSession->Connection.Close(); //Its Receive() ends.
		}
		//Waiting frees the stack of the thread. It ended, or ends right after it set uFinished.
		int iExitCode;
		if(WaitThread(pSession->uThread, bWait ? WAIT_FOREVER : 1000, &iExitCode) == PROGRAM_RUNNING)
		{
			continue; //Later.
		}
		delete pSession;
		this->pSessions[uSlot] = NULL;
	}
}

void PacketServer::Run(void)
{
	if(!this->pSessions)
	{
		return;
	}
	PacketSession *pNext = NULL;
	Keyboard::KillCommand(false);
	while(!this->bStopping)
	{
		if(Keyboard::KillCommand())
		{
			break; //CTRL+C. Every wait stops now, also those of the sessions.
		}
		this->Reap(false);
		if(!pNext)
		{
			pNext = this->NewSession();
		}
		if(!this->Listener.Accept(&pNext->Connection.Tcp, ACCEPT_WAIT))
		{
			if(!this->Listener.IsOpen())
			{
				break;
			}
			continue; //The time was up, or CTRL+C.
		}

		uint uSlot = 0;
		while(uSlot < this->uMaxClients && this->pSessions[uSlot])
		{
			uSlot++;
		}
		if(uSlot == this->uMaxClients)
		{
			Packet Busy(PACKET_BUSY);
			pNext->Connection.Send(&Busy);
			this->OnRefused(&pNext->Connection);
			pNext->Connection.Close();
			continue;
		}

		pNext->pServer = this;
		pNext->uNumber = this->uNextNumber++;
		pNext->uFinished = 0;
		this->pSessions[uSlot] = pNext;
		if(!CreateThread(&PacketSession::ThreadProc, pNext, &pNext->uThread))
		{
			this->pSessions[uSlot] = NULL;
			pNext->Connection.Close();
			continue; //It is used for the next client.
		}
		pNext = NULL;
	}
	this->bStopping = true;
	delete pNext;
	this->Listener.Close();
	this->Reap(true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

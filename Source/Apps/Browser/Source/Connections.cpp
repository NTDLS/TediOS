////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_CONNECTIONS_CPP_
#define _BROWSER_CONNECTIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Connections.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "Connections.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		8000
#define SECURE_TIMEOUT		15000	//Also for agreeing on the keys.
#define KEEP_TIME			15000	//Many servers close them after 15 seconds or more.
#define MAX_KEPT			8

static Mutex gLock;					//The list. Never while something is sent or received.
static WEBCONNECTION *gFirst;		//The newest first.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes the connections out of the list that are too old, or too many. The caller closes them.
static WEBCONNECTION *TakeOld(void)
{
	MutexGuard Guard(&gLock);
	uint uCount = 0;
	WEBCONNECTION **ppNext = &gFirst;
	while(*ppNext && uCount < MAX_KEPT && GetTickCount() - (*ppNext)->uKeptAt < KEEP_TIME)
	{
		ppNext = &(*ppNext)->pNext;
		uCount++;
	}
	WEBCONNECTION *pOld = *ppNext; //All after it are older.
	*ppNext = NULL;
	return pOld;
}

void Connections::CloseOld(void)
{
	WEBCONNECTION *pOld = TakeOld();
	while(pOld)
	{
		WEBCONNECTION *pNext = pOld->pNext;
		Close(pOld);
		pOld = pNext;
	}
}

//Takes one to this server out of the list, NULL if there is none.
static WEBCONNECTION *TakeFromList(bool bSecure, const char *sHost, uint uPort)
{
	MutexGuard Guard(&gLock);
	for(WEBCONNECTION **ppNext = &gFirst; *ppNext; ppNext = &(*ppNext)->pNext)
	{
		WEBCONNECTION *pConnection = *ppNext;
		if((pConnection->pSecure != NULL) == bSecure && pConnection->uPort == uPort && strcmp(pConnection->sHost, sHost) == 0)
		{
			*ppNext = pConnection->pNext;
			return pConnection;
		}
	}
	return NULL;
}

WEBCONNECTION *Connections::TakeKept(bool bSecure, const char *sHost, uint uPort)
{
	CloseOld();
	WEBCONNECTION *pConnection;
	while((pConnection = TakeFromList(bSecure, sHost, uPort)) != NULL)
	{
		//Nothing was asked, so nothing should have come. If something did, it is the end, or an answer to nothing.
		char cUnexpected;
		if(pConnection->pStream->Receive(&cUnexpected, 1, 0) == NET_TIMEOUT)
		{
			pConnection->bUsedBefore = true;
			return pConnection;
		}
		Close(pConnection);
	}
	return NULL;
}

WEBCONNECTION *Connections::Open(bool bSecure, const char *sHost, uint uPort, char *sError, uint uErrorSize)
{
	uint uIp;
	if(!Network::Resolve(sHost, &uIp))
	{
		snprintf(sError, uErrorSize, "There is no server named %s, or the network is not connected.", sHost);
		return NULL;
	}
	WEBCONNECTION *pConnection = new WEBCONNECTION;
	TlsConnection *pSecure = bSecure ? new TlsConnection() : NULL;
	TcpConnection *pStream = bSecure ? pSecure : new TcpConnection();
	if(!pConnection || !pStream)
	{
		delete pConnection;
		delete pStream;
		snprintf(sError, uErrorSize, "There is not enough memory for a connection.");
		return NULL;
	}
	pConnection->pStream = pStream;
	pConnection->pSecure = pSecure;
	pConnection->bUsedBefore = false;
	CopyText(pConnection->sHost, sizeof(pConnection->sHost), sHost);
	pConnection->uPort = uPort;
	pConnection->uKeptAt = 0;
	pConnection->pNext = NULL;

	if(bSecure && !pSecure->Connect(sHost, uIp, uPort, SECURE_TIMEOUT))
	{
		CopyText(sError, uErrorSize, pSecure->ErrorText());
		Close(pConnection);
		return NULL;
	}
	if(!bSecure && !pStream->Connect(uIp, uPort, CONNECT_TIMEOUT))
	{
		snprintf(sError, uErrorSize, "%s does not answer.", sHost);
		Close(pConnection);
		return NULL;
	}
	return pConnection;
}

void Connections::Keep(WEBCONNECTION *pConnection)
{
	{
		MutexGuard Guard(&gLock);
		pConnection->uKeptAt = GetTickCount();
		pConnection->pNext = gFirst;
		gFirst = pConnection;
	}
	CloseOld();
}

void Connections::Close(WEBCONNECTION *pConnection)
{
	delete pConnection->pStream;
	delete pConnection;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

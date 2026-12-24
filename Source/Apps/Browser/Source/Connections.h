////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_CONNECTIONS_H_
#define _BROWSER_CONNECTIONS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Connections: the ones to web servers. After an answer they stay open for a while, so that the next picture from the same server
        does not have to connect and agree on keys again. All threads of the loader share them, one at a time uses each.

    A server may close one whenever it likes, also at the moment that it is used again. So if a connection with bUsedBefore ends
        before anything came, ask again with a new one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Tls/TlsConnection.h"
#include "Url.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct WEBCONNECTION {
	TcpConnection *pStream;		//What to send to and receive from. It is pSecure if that is not NULL.
	TlsConnection *pSecure;		//Only of https.
	bool bUsedBefore;
	char sHost[URL_MAX_HOST];
	uint uPort;
	uint uKeptAt;				//When its last answer was complete.
	WEBCONNECTION *pNext;
};

namespace Connections {
	WEBCONNECTION *TakeKept(bool bSecure, const char *sHost, uint uPort);	//One that is open and not in use, or NULL.
	//A new one. NULL if it failed: sError says why.
	WEBCONNECTION *Open(bool bSecure, const char *sHost, uint uPort, char *sError, uint uErrorSize);
	void Keep(WEBCONNECTION *pConnection);		//For the next one. Only when the whole answer was received, and nothing after it.
	void Close(WEBCONNECTION *pConnection);		//In all other cases.
	void CloseOld(void);						//Those that nobody used for a while.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

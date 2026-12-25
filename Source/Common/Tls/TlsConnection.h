////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLS_TLSCONNECTION_H_
#define _TLS_TLSCONNECTION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    An encrypted TCP connection, like for HTTPS: TLS 1.3, or 1.2 if the other side has no 1.3. Once connected it is used like
        a TcpConnection, and a TcpConnection * can point to one:

            TlsConnection Connection;
            if(!Connection.Connect("example.com", uIp, 443, 10000))
            {
                printf("%s\n", Connection.ErrorText());
            }

    Connect() only succeeds if the server is who it says it is: its certificate must be for that name, not be expired, and be signed by one
        of the roots in "System\TrustedRoots.pem". There is no way around that. The clock and its time zone must be right, for the dates.
    A server calls Accept() instead, on a connection that is open already. What was sent before that is not encrypted, for protocols that
        start like that. To send and receive meanwhile, use the functions of TcpConnection by their full names:

            TlsConnection Connection;
            if(Listener.Accept(&Connection, WAIT_FOREVER) && Connection.Accept(&Certificate, 10000))

    Only one thread at a time can use an object, also to send while another one receives.

    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Tls
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "TlsCertificate.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TLS_ERROR_SIZE	256

class TlsConnection : public TcpConnection {
public:
	TlsConnection(void);
	virtual ~TlsConnection(void);

	//uIp is the address of sHost, from Network::Resolve(). uTimeout is for all of it: connecting, and then agreeing on the keys.
	bool Connect(const char *sHost, uint uIp, uint uPort, uint uTimeout);
	//The side of the server. uTimeout is for agreeing on the keys. Afterwards the client is still anybody: it only knows who this is.
	bool Accept(const TlsCertificate *pCertificate, uint uTimeout);
	virtual void Close(void);

	virtual uint Send(const void *pIn, uint uBytes);
	//0 only when the other side said that this was all. If the connection just ends it is NET_ERROR: somebody could have cut it off.
	virtual uint Receive(void *pOut, uint uMaxBytes, uint uTimeout);

	const char *ErrorText(void) const { return this->sError; }	//Why the last function failed, a sentence. "" if none did.
	//The connection just ended, see Receive(). What came is right, but there may have been more. Some servers always do this.
	bool WasCutOff(void) const { return this->bCutOff; }
	const char *Version(void) const;	//Like "TLSv1.3", "" if it is not connected.
	const char *Cipher(void) const;		//Like "TLS1-3-AES-256-GCM-SHA384".

private:
	struct STATE;

	static int SendRaw(void *pContext, const unsigned char *pIn, size_t uBytes);
	static int ReceiveRaw(void *pContext, unsigned char *pOut, size_t uBytes);

	void SetDeadline(uint uTimeout);
	bool IsTimeUp(void) const;
	void Reset(const char *sNewPeer, uint uTimeout);
	bool Prepare(const void *pConfig);
	bool Handshake(const char *sHost);
	bool Fail(const char *sFormat);
	bool FailWith(const char *sWhat, int iError);
	bool FailHandshake(int iError);
	bool FailCertificate(const char *sHost, uint uFlags);

	STATE *pState;		//NULL if it is not connected.
	const char *sPeer;	//What the other side is, for the errors: "server" or "client".
	bool bEnded;		//It said that this was all.
	bool bCutOff;
	bool bBroken;		//After an error nothing that comes can be trusted.
	uint uStarted;		//When the function that now waits began, and how long it may take.
	uint uTimeout;
	char sError[TLS_ERROR_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

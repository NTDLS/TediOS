////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLS_TLSCONNECTION_CPP_
#define _TLS_TLSCONNECTION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TlsConnection.h, with mbedTLS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "TlsConnection.h"
#include "TlsPlatform.h"

#include "mbedtls/ssl.h"
#include "mbedtls/error.h"
#include "mbedtls/net_sockets.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ROOTS_FILE		"System\\TrustedRoots.pem"
#define ROOTS_MAX_FILE	(4 * 1024 * 1024)
#define NO_VERIFY_RESULT	0xFFFFFFFFu	//It did not come as far as the certificate.

struct TlsConnection::STATE {
	mbedtls_ssl_context Ssl;
};

//The same for all connections of a process to servers. The first one makes them, and they stay until the process exits.
static Mutex gLock;
static bool gStarted;
static mbedtls_ssl_config gConfig;
static mbedtls_x509_crt gRoots;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the roots that the user trusts. mbedTLS wants the text with its terminating null.
static bool LoadRoots(char *sError, uint uErrorSize)
{
	char sPath[APPLICATION_MAX_PATH];
	File Input;
	if(!FindSystemFile(ROOTS_FILE, sPath) || !Input.Open(sPath, FILE_READ))
	{
		snprintf(sError, uErrorSize, "%s is missing: it has the certificates that can be trusted.", ROOTS_FILE);
		return false;
	}
	const ui64 uSize = Input.Size();
	byte *pText = (uSize > 0 && uSize <= ROOTS_MAX_FILE) ? (byte *)malloc((uint)uSize + 1) : NULL;
	bool bLoaded = pText && Input.Read(pText, (uint)uSize) == uSize;
	if(bLoaded)
	{
		pText[uSize] = '\0';
		//The number that it can not read, which are then not trusted, or an error if it can not read any.
		mbedtls_x509_crt_init(&gRoots);
		bLoaded = mbedtls_x509_crt_parse(&gRoots, pText, (size_t)uSize + 1) >= 0 && gRoots.version > 0;
		if(!bLoaded)
		{
			mbedtls_x509_crt_free(&gRoots);
		}
	}
	free(pText);
	if(!bLoaded)
	{
		snprintf(sError, uErrorSize, "%s can not be read, or has no certificates.", sPath);
	}
	return bLoaded;
}

//What all connections to servers share. It can fail and work later, like when the file with the roots was put back.
static bool Start(char *sError, uint uErrorSize)
{
	MutexGuard Guard(&gLock);
	if(gStarted)
	{
		return true;
	}
	if(!TlsStart())
	{
		snprintf(sError, uErrorSize, "%s", "The encryption could not be started, maybe there is not enough memory.");
		return false;
	}
	if(!LoadRoots(sError, uErrorSize))
	{
		return false;
	}
	mbedtls_ssl_config_init(&gConfig);
	if(mbedtls_ssl_config_defaults(&gConfig, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0)
	{
		mbedtls_ssl_config_free(&gConfig);
		mbedtls_x509_crt_free(&gRoots);
		snprintf(sError, uErrorSize, "%s", "There is not enough memory for an encrypted connection.");
		return false;
	}
	mbedtls_ssl_conf_authmode(&gConfig, MBEDTLS_SSL_VERIFY_REQUIRED);
	mbedtls_ssl_conf_ca_chain(&gConfig, &gRoots, NULL);
	gStarted = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TlsConnection::TlsConnection(void)
{
	this->pState = NULL;
	this->sPeer = "server";
	this->bEnded = false;
	this->bCutOff = false;
	this->bBroken = false;
	this->uStarted = 0;
	this->uTimeout = 0;
	this->sError[0] = '\0';
}

TlsConnection::~TlsConnection(void)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A sentence, where %s is what the other side is.
bool TlsConnection::Fail(const char *sFormat)
{
	snprintf(this->sError, sizeof(this->sError), sFormat, this->sPeer);
	this->bBroken = true;
	return false;
}

//With the text that mbedTLS has for the error.
bool TlsConnection::FailWith(const char *sWhat, int iError)
{
	char sReason[128];
	mbedtls_strerror(iError, sReason, sizeof(sReason));
	snprintf(this->sError, sizeof(this->sError), "%s: %s (-0x%04X).", sWhat, sReason, (uint)-iError);
	this->bBroken = true;
	return false;
}

//Why both sides did not agree, for the reasons that are common.
bool TlsConnection::FailHandshake(int iError)
{
	if(iError == MBEDTLS_ERR_SSL_FATAL_ALERT_MESSAGE)
	{
		const int iAlert = mbedtls_ssl_get_fatal_alert(&this->pState->Ssl);
		if(iAlert == MBEDTLS_SSL_ALERT_MSG_HANDSHAKE_FAILURE || iAlert == MBEDTLS_SSL_ALERT_MSG_PROTOCOL_VERSION)
		{
			return this->Fail("The %s has no encryption that is safe enough and that TediOS knows.");
		}
		snprintf(this->sError, sizeof(this->sError), "The %s refused an encrypted connection (alert %d).", this->sPeer, iAlert);
		this->bBroken = true;
		return false;
	}
	if(iError == MBEDTLS_ERR_SSL_INVALID_RECORD)
	{
		return this->Fail("The %s does not use encryption on this port.");
	}
	if(iError == MBEDTLS_ERR_SSL_CONN_EOF)
	{
		return this->Fail("The %s closed the connection while the encryption was set up.");
	}
	return this->FailWith("An encrypted connection could not be made", iError);
}

//Why the certificate is not accepted. There can be several reasons, the most telling one comes first.
bool TlsConnection::FailCertificate(const char *sHost, uint uFlags)
{
	if(uFlags & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE))
	{
		SystemDate Date;
		GetDate(&Date);
		snprintf(this->sError, sizeof(this->sError), "The certificate of %s %s, or the clock or its time zone is wrong: today is %04d-%02d-%02d.", sHost,
			(uFlags & MBEDTLS_X509_BADCERT_EXPIRED) ? "has expired" : "is not valid yet", (int)Date.Year, (int)Date.Month, (int)Date.Date);
	}
	else if(uFlags & MBEDTLS_X509_BADCERT_CN_MISMATCH)
	{
		snprintf(this->sError, sizeof(this->sError), "The certificate is not for %s, but for another server.", sHost);
	}
	else if(uFlags & (MBEDTLS_X509_BADCERT_BAD_MD | MBEDTLS_X509_BADCERT_BAD_PK | MBEDTLS_X509_BADCERT_BAD_KEY))
	{
		snprintf(this->sError, sizeof(this->sError), "The certificate of %s is signed in a way that is not safe any more.", sHost);
	}
	else if(uFlags & MBEDTLS_X509_BADCERT_NOT_TRUSTED)
	{
		snprintf(this->sError, sizeof(this->sError), "The certificate of %s is not signed by anybody in %s.", sHost, ROOTS_FILE);
	}
	else if(uFlags & (MBEDTLS_X509_BADCERT_KEY_USAGE | MBEDTLS_X509_BADCERT_EXT_KEY_USAGE))
	{
		snprintf(this->sError, sizeof(this->sError), "The certificate of %s is not one for a server.", sHost);
	}
	else{
		snprintf(this->sError, sizeof(this->sError), "The certificate of %s is not valid (0x%X).", sHost, uFlags);
	}
	this->bBroken = true;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//mbedTLS calls these two for the bytes that go over the network. pContext is the TlsConnection.
int TlsConnection::SendRaw(void *pContext, const unsigned char *pIn, size_t uBytes)
{
	const uint uSent = ((TlsConnection *)pContext)->TcpConnection::Send(pIn, (uint)uBytes);
	return (uSent == NET_ERROR) ? MBEDTLS_ERR_NET_SEND_FAILED : (int)uSent;
}

//When the time is up this is MBEDTLS_ERR_SSL_WANT_READ: mbedTLS keeps what it has, and can go on with it later.
int TlsConnection::ReceiveRaw(void *pContext, unsigned char *pOut, size_t uBytes)
{
	TlsConnection *pThis = (TlsConnection *)pContext;
	uint uWait = WAIT_FOREVER;
	if(pThis->uTimeout != WAIT_FOREVER)
	{
		const uint uPassed = GetTickCount() - pThis->uStarted;
		uWait = (uPassed < pThis->uTimeout) ? pThis->uTimeout - uPassed : 0;
	}
	const uint uGot = pThis->TcpConnection::Receive(pOut, (uint)uBytes, uWait);
	if(uGot == NET_TIMEOUT)
	{
		return MBEDTLS_ERR_SSL_WANT_READ;
	}
	return (uGot == NET_ERROR) ? MBEDTLS_ERR_NET_RECV_FAILED : (int)uGot;
}

//Also after Ctrl+C: every wait ends at once then, so going on would only keep the CPU busy until the time is up.
bool TlsConnection::IsTimeUp(void) const
{
	return Keyboard::KillCommand() || (this->uTimeout != WAIT_FOREVER && GetTickCount() - this->uStarted >= this->uTimeout);
}

void TlsConnection::SetDeadline(uint uTimeout)
{
	this->uStarted = GetTickCount();
	this->uTimeout = uTimeout;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TlsConnection::Reset(const char *sNewPeer, uint uTimeout)
{
	this->sPeer = sNewPeer;
	this->sError[0] = '\0';
	this->bEnded = false;
	this->bCutOff = false;
	this->bBroken = false;
	this->SetDeadline(uTimeout);
}

//The state for a connection that is open. pConfig is an mbedtls_ssl_config.
bool TlsConnection::Prepare(const void *pConfig)
{
	this->pState = (STATE *)malloc(sizeof(STATE));
	if(!this->pState)
	{
		return this->Fail("There is not enough memory for an encrypted connection.");
	}
	mbedtls_ssl_context *pSsl = &this->pState->Ssl;
	mbedtls_ssl_init(pSsl);
	const int iError = mbedtls_ssl_setup(pSsl, (const mbedtls_ssl_config *)pConfig);
	if(iError != 0)
	{
		return this->FailWith("An encrypted connection could not be prepared", iError);
	}
	mbedtls_ssl_set_bio(pSsl, this, SendRaw, ReceiveRaw, NULL);
	return true;
}

//Agrees on the keys, and checks who the server is. sHost is NULL if this is the server: it does not ask who the client is.
bool TlsConnection::Handshake(const char *sHost)
{
	mbedtls_ssl_context *pSsl = &this->pState->Ssl;
	int iError = sHost ? mbedtls_ssl_set_hostname(pSsl, sHost) : 0; //The name that the certificate must have.
	if(iError != 0)
	{
		return this->FailWith("An encrypted connection could not be prepared", iError);
	}
	while((iError = mbedtls_ssl_handshake(pSsl)) != 0)
	{
		if(iError == MBEDTLS_ERR_SSL_WANT_READ || iError == MBEDTLS_ERR_SSL_WANT_WRITE)
		{
			if(this->IsTimeUp())
			{
				return this->Fail("The %s stopped answering while the encryption was set up.");
			}
			continue;
		}
		const uint uFlags = mbedtls_ssl_get_verify_result(pSsl);
		if(sHost && uFlags != 0 && uFlags != NO_VERIFY_RESULT)
		{
			return this->FailCertificate(sHost, uFlags);
		}
		return this->FailHandshake(iError);
	}
	if(!sHost)
	{
		return true;
	}
	//It can not come this far with a certificate that is not right. This is the one mistake that nobody would notice, so look again.
	const uint uFlags = mbedtls_ssl_get_verify_result(pSsl);
	return uFlags ? this->FailCertificate(sHost, uFlags) : true;
}

bool TlsConnection::Connect(const char *sHost, uint uIp, uint uPort, uint uTimeout)
{
	this->Close();
	this->Reset("server", uTimeout);
	if(!Start(this->sError, sizeof(this->sError)))
	{
		return false;
	}
	if(!this->TcpConnection::Connect(uIp, uPort, uTimeout))
	{
		return this->Fail("The %s does not answer.");
	}
	if(!this->Prepare(&gConfig) || !this->Handshake(sHost))
	{
		this->Close();
		return false;
	}
	return true;
}

bool TlsConnection::Accept(const TlsCertificate *pCertificate, uint uTimeout)
{
	this->Reset("client", uTimeout);
	const void *pConfig = pCertificate->Config();
	if(!pConfig || this->pState || !this->TcpConnection::IsOpen())
	{
		return this->Fail("There is no certificate, or the connection is not open or encrypted already.");
	}
	if(!this->Prepare(pConfig) || !this->Handshake(NULL))
	{
		this->Close();
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TlsConnection::Close(void)
{
	if(this->pState)
	{
		if(!this->bBroken)
		{
			(void)mbedtls_ssl_close_notify(&this->pState->Ssl); //So that the other side knows that this was all.
		}
		mbedtls_ssl_free(&this->pState->Ssl);
		free(this->pState);
		this->pState = NULL;
	}
	this->TcpConnection::Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint TlsConnection::Send(const void *pIn, uint uBytes)
{
	if(!this->pState || this->bBroken)
	{
		return NET_ERROR;
	}
	this->SetDeadline(WAIT_FOREVER);
	for(uint uDone = 0; uDone < uBytes; )
	{
		//At most 16 KB in one piece. After "want" it must be called again with the same data.
		const int iSent = mbedtls_ssl_write(&this->pState->Ssl, (const byte *)pIn + uDone, uBytes - uDone);
		if(iSent > 0)
		{
			uDone += iSent;
		}
		else if(iSent != MBEDTLS_ERR_SSL_WANT_READ && iSent != MBEDTLS_ERR_SSL_WANT_WRITE)
		{
			this->FailWith("The data could not be sent", iSent);
			return NET_ERROR;
		}
	}
	return uBytes;
}

uint TlsConnection::Receive(void *pOut, uint uMaxBytes, uint uTimeout)
{
	if(this->bEnded || !uMaxBytes)
	{
		return 0;
	}
	if(!this->pState || this->bBroken)
	{
		return NET_ERROR;
	}
	this->SetDeadline(uTimeout);
	for(;;)
	{
		const int iGot = mbedtls_ssl_read(&this->pState->Ssl, (byte *)pOut, uMaxBytes);
		if(iGot > 0)
		{
			return iGot;
		}
		if(iGot == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)
		{
			this->bEnded = true;
			return 0;
		}
		if(iGot == 0 || iGot == MBEDTLS_ERR_SSL_CONN_EOF)
		{
			this->bCutOff = true;
			this->Fail("The connection ended without the %s saying that this was all.");
			return NET_ERROR;
		}
		//Messages of TLS itself also end here, and data that was not complete yet: go on while there is time.
		if(iGot != MBEDTLS_ERR_SSL_WANT_READ && iGot != MBEDTLS_ERR_SSL_WANT_WRITE && iGot != MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET)
		{
			this->FailWith("The data could not be received", iGot);
			return NET_ERROR;
		}
		if(this->IsTimeUp())
		{
			return NET_TIMEOUT;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *TlsConnection::Version(void) const
{
	return this->pState ? mbedtls_ssl_get_version(&this->pState->Ssl) : "";
}

const char *TlsConnection::Cipher(void) const
{
	const char *sName = this->pState ? mbedtls_ssl_get_ciphersuite(&this->pState->Ssl) : NULL;
	return sName ? sName : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLS_TLSCERTIFICATE_H_
#define _TLS_TLSCERTIFICATE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What a server needs for TlsConnection::Accept(): a certificate and its secret key. They are two files as OpenSSL writes them (PEM), so
        one that somebody else has signed can be used too. Make() makes one that is only signed by itself, which a client can not check:
        it warns the first time, and can remember it.

            TlsCertificate Certificate;
            if(!Certificate.Load(sCertificateFile, sKeyFile))
            {
                printf("%s\n", Certificate.ErrorText());
            }

    It has to stay until the last connection that uses it is closed. Any number of connections can use it, on any thread.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TLS_CERTIFICATE_ERROR	768		//Room for a path.
#define TLS_THUMBPRINT_SIZE		41

class TlsCertificate {
public:
	TlsCertificate(void);
	~TlsCertificate(void);

	bool Load(const char *sCertificateFile, const char *sKeyFile);	//False: see ErrorText().
	bool Make(const char *sName);									//A new one, for a server of this name. Letters, digits, - and .
	bool Save(const char *sCertificateFile, const char *sKeyFile);	//What Make() made. The directory has to exist.

	const char *ErrorText(void) const { return this->sError; }
	//As Windows displays it: the SHA-1 of the certificate, 40 digits. Room for TLS_THUMBPRINT_SIZE. False if there is none.
	bool GetThumbprint(char *sOut) const;

private:
	//Not copied: two objects would free the same key.
	TlsCertificate(const TlsCertificate &);
	TlsCertificate &operator=(const TlsCertificate &);

	friend class TlsConnection;
	struct STATE;

	void Clear(void);
	bool Fail(const char *sFormat, ...);
	bool Use(const char *sCertificate, const char *sKey);
	const void *Config(void) const;		//The mbedtls_ssl_config of it, NULL if there is no certificate.

	STATE *pState;		//NULL if there is none.
	char sError[TLS_CERTIFICATE_ERROR];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

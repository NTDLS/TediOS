////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLS_TLSCERTIFICATE_CPP_
#define _TLS_TLSCERTIFICATE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TlsCertificate.h, with mbedTLS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "TlsCertificate.h"
#include "TlsPlatform.h"

#include "mbedtls/ssl.h"
#include "mbedtls/error.h"
#include "mbedtls/pk.h"
#include "mbedtls/x509_crt.h"
#include "psa/crypto.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PEM			(256 * 1024)	//Of a file that somebody made: a certificate can come with those that signed it.
#define MADE_PEM		4096			//Of one that Make() made.
#define KEY_BITS		256				//On the curve P-256, which every client knows.
#define SERIAL_SIZE		16
//The clock can be wrong when it is made, and nobody comes to renew it. A client that remembers it does not look at the dates anyway.
#define VALID_FROM		"20200101000000"
#define VALID_UNTIL		"20491231235959"

struct TlsCertificate::STATE {
	mbedtls_x509_crt Certificate;
	mbedtls_pk_context Key;
	mbedtls_ssl_config Config;
	char sMadeCertificate[MADE_PEM];	//For Save(), "" if it came from files.
	char sMadeKey[MADE_PEM];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TlsCertificate::TlsCertificate(void)
{
	this->pState = NULL;
	this->sError[0] = '\0';
}

TlsCertificate::~TlsCertificate(void)
{
	this->Clear();
}

void TlsCertificate::Clear(void)
{
	if(this->pState)
	{
		mbedtls_ssl_config_free(&this->pState->Config);
		mbedtls_pk_free(&this->pState->Key);
		mbedtls_x509_crt_free(&this->pState->Certificate);
		mbedtls_platform_zeroize(this->pState, sizeof(STATE));
		free(this->pState);
		this->pState = NULL;
	}
}

bool TlsCertificate::Fail(const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(this->sError, sizeof(this->sError), sFormat, Arguments);
	va_end(Arguments);
	this->Clear();
	return false;
}

const void *TlsCertificate::Config(void) const
{
	return this->pState ? &this->pState->Config : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes both as text, and prepares what the connections share.
bool TlsCertificate::Use(const char *sCertificate, const char *sKey)
{
	this->Clear();
	this->sError[0] = '\0';
	if(!TlsStart())
	{
		return this->Fail("The encryption could not be started, maybe there is not enough memory.");
	}
	this->pState = (STATE *)calloc(1, sizeof(STATE));
	if(!this->pState)
	{
		return this->Fail("There is not enough memory for the certificate.");
	}
	STATE *pNew = this->pState;
	mbedtls_x509_crt_init(&pNew->Certificate);
	mbedtls_pk_init(&pNew->Key);
	mbedtls_ssl_config_init(&pNew->Config);

	//mbedTLS wants the texts with their terminating null.
	if(mbedtls_x509_crt_parse(&pNew->Certificate, (const byte *)sCertificate, strlen(sCertificate) + 1) != 0)
	{
		return this->Fail("The certificate can not be read.");
	}
	if(mbedtls_pk_parse_key(&pNew->Key, (const byte *)sKey, strlen(sKey) + 1, NULL, 0) != 0)
	{
		return this->Fail("The key of the certificate can not be read. One with a password does not work.");
	}
	if(mbedtls_pk_check_pair(&pNew->Certificate.pk, &pNew->Key) != 0)
	{
		return this->Fail("The key is not the one of the certificate.");
	}
	if(mbedtls_ssl_config_defaults(&pNew->Config, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0
		|| mbedtls_ssl_conf_own_cert(&pNew->Config, &pNew->Certificate, &pNew->Key) != 0)
	{
		return this->Fail("There is not enough memory for the certificate.");
	}
	return true;
}

//The whole file as text, NULL if it can not be read. For free().
static char *ReadText(const char *sPath)
{
	File Input;
	if(!Input.Open(sPath, FILE_READ) || Input.Size() == 0 || Input.Size() > MAX_PEM)
	{
		return NULL;
	}
	const uint uSize = (uint)Input.Size();
	char *sText = (char *)malloc(uSize + 1);
	if(sText && Input.Read(sText, uSize) != uSize)
	{
		free(sText);
		return NULL;
	}
	if(sText)
	{
		sText[uSize] = '\0';
	}
	return sText;
}

bool TlsCertificate::Load(const char *sCertificateFile, const char *sKeyFile)
{
	char *sCertificate = ReadText(sCertificateFile);
	char *sKey = ReadText(sKeyFile);
	const bool bLoaded = (sCertificate && sKey) ? this->Use(sCertificate, sKey)
		: this->Fail("%s can not be read.", sCertificate ? sKeyFile : sCertificateFile);
	if(sKey)
	{
		mbedtls_platform_zeroize(sKey, strlen(sKey));
	}
	free(sKey);
	free(sCertificate);
	return bLoaded;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A new key as a context of mbedTLS, which is freed by the caller also after an error.
static bool MakeKey(mbedtls_pk_context *pOut)
{
	psa_key_attributes_t Attributes = PSA_KEY_ATTRIBUTES_INIT;
	mbedtls_svc_key_id_t uKey;
	psa_set_key_type(&Attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
	psa_set_key_bits(&Attributes, KEY_BITS);
	psa_set_key_usage_flags(&Attributes, PSA_KEY_USAGE_SIGN_HASH | PSA_KEY_USAGE_VERIFY_HASH | PSA_KEY_USAGE_EXPORT | PSA_KEY_USAGE_COPY);
	psa_set_key_algorithm(&Attributes, PSA_ALG_ECDSA(PSA_ALG_ANY_HASH));
	if(psa_generate_key(&Attributes, &uKey) != PSA_SUCCESS)
	{
		return false;
	}
	const bool bCopied = mbedtls_pk_copy_from_psa(uKey, pOut) == 0;
	psa_destroy_key(uKey);
	return bCopied;
}

//The certificate for this key, signed with it, as text. 0 or an error of mbedTLS.
static int SignCertificate(const char *sName, mbedtls_pk_context *pKey, char *sOut, uint uSize)
{
	char sSubject[128];
	byte Serial[SERIAL_SIZE];
	snprintf(sSubject, sizeof(sSubject), "CN=%s", sName);
	GetRandomBytes(Serial, sizeof(Serial));
	Serial[0] = (Serial[0] & 0x7F) | 0x40; //Not negative, and no zeros in front.

	mbedtls_x509_san_list Names;
	memset(&Names, 0, sizeof(Names));
	Names.node.type = MBEDTLS_X509_SAN_DNS_NAME;
	Names.node.san.unstructured_name.tag = MBEDTLS_ASN1_IA5_STRING;
	Names.node.san.unstructured_name.p = (unsigned char *)sName;
	Names.node.san.unstructured_name.len = strlen(sName);

	mbedtls_x509write_cert Writer;
	mbedtls_x509write_crt_init(&Writer);
	mbedtls_x509write_crt_set_md_alg(&Writer, MBEDTLS_MD_SHA256);
	mbedtls_x509write_crt_set_subject_key(&Writer, pKey);
	mbedtls_x509write_crt_set_issuer_key(&Writer, pKey);
	int iError = mbedtls_x509write_crt_set_serial_raw(&Writer, Serial, sizeof(Serial));
	iError = iError ? iError : mbedtls_x509write_crt_set_subject_name(&Writer, sSubject);
	iError = iError ? iError : mbedtls_x509write_crt_set_issuer_name(&Writer, sSubject);
	iError = iError ? iError : mbedtls_x509write_crt_set_validity(&Writer, VALID_FROM, VALID_UNTIL);
	iError = iError ? iError : mbedtls_x509write_crt_set_basic_constraints(&Writer, 0, -1);
	iError = iError ? iError : mbedtls_x509write_crt_set_key_usage(&Writer, MBEDTLS_X509_KU_DIGITAL_SIGNATURE);
	iError = iError ? iError : mbedtls_x509write_crt_set_subject_alternative_name(&Writer, &Names);
	iError = iError ? iError : mbedtls_x509write_crt_pem(&Writer, (byte *)sOut, uSize);
	mbedtls_x509write_crt_free(&Writer);
	return iError;
}

bool TlsCertificate::Make(const char *sName)
{
	this->Clear();
	if(!TlsStart())
	{
		return this->Fail("The encryption could not be started, maybe there is not enough memory.");
	}
	char *sCertificate = (char *)calloc(1, MADE_PEM);
	char *sKey = (char *)calloc(1, MADE_PEM);
	mbedtls_pk_context Key;
	mbedtls_pk_init(&Key);
	bool bMade = sCertificate && sKey && MakeKey(&Key) && SignCertificate(sName, &Key, sCertificate, MADE_PEM) == 0
		&& mbedtls_pk_write_key_pem(&Key, (byte *)sKey, MADE_PEM) == 0;
	mbedtls_pk_free(&Key);
	if(!bMade)
	{
		this->Fail("A new certificate could not be made.");
	}
	else if(this->Use(sCertificate, sKey))
	{
		strcpy(this->pState->sMadeCertificate, sCertificate);
		strcpy(this->pState->sMadeKey, sKey);
	}
	if(sKey)
	{
		mbedtls_platform_zeroize(sKey, MADE_PEM);
	}
	free(sKey);
	free(sCertificate);
	return this->pState != NULL;
}

static bool WriteText(const char *sPath, const char *sText)
{
	File Output;
	const uint uLength = strlen(sText);
	return Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Output.Write(sText, uLength) == uLength;
}

//It can still be used when this fails.
bool TlsCertificate::Save(const char *sCertificateFile, const char *sKeyFile)
{
	if(!this->pState || !*this->pState->sMadeKey)
	{
		snprintf(this->sError, sizeof(this->sError), "There is no new certificate to save.");
		return false;
	}
	const bool bKey = WriteText(sKeyFile, this->pState->sMadeKey);
	if(!bKey || !WriteText(sCertificateFile, this->pState->sMadeCertificate))
	{
		snprintf(this->sError, sizeof(this->sError), "%s can not be written: %s", bKey ? sCertificateFile : sKeyFile, FileSystem::LastErrorText());
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TlsCertificate::GetThumbprint(char *sOut) const
{
	byte Hash[PSA_HASH_LENGTH(PSA_ALG_SHA_1)];
	size_t uLength;
	sOut[0] = '\0';
	if(!this->pState || psa_hash_compute(PSA_ALG_SHA_1, this->pState->Certificate.raw.p, this->pState->Certificate.raw.len, Hash, sizeof(Hash),
		&uLength) != PSA_SUCCESS)
	{
		return false;
	}
	for(uint uByte = 0; uByte < sizeof(Hash); uByte++)
	{
		snprintf(sOut + uByte * 2, 3, "%02X", Hash[uByte]);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

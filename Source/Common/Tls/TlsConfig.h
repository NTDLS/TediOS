/*
    What is in mbedTLS: clients and servers for TLS 1.2 and 1.3. Everything that is not here is left out. CryptoConfig.h has the ciphers.
        Original/include/mbedtls/mbedtls_config.h explains the names.
*/
#ifndef _TLS_TLSCONFIG_H_
#define _TLS_TLSCONFIG_H_

#define MBEDTLS_CONFIG_VERSION			0x04000000

#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_SRV_C
#define MBEDTLS_SSL_PROTO_TLS1_2
#define MBEDTLS_SSL_PROTO_TLS1_3

//How both sides agree on a key: always with keys that are only for this connection, so a stolen key of the server opens no old ones.
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_EPHEMERAL_ENABLED

#define MBEDTLS_SSL_ALL_ALERT_MESSAGES
#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET
#define MBEDTLS_SSL_KEEP_PEER_CERTIFICATE
#define MBEDTLS_SSL_SERVER_NAME_INDICATION
#define MBEDTLS_SSL_TLS1_3_COMPATIBILITY_MODE

#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
#define MBEDTLS_X509_RSASSA_PSS_SUPPORT
#define MBEDTLS_X509_CREATE_C			//TlsCertificate::Make().
#define MBEDTLS_X509_CRT_WRITE_C

#define MBEDTLS_ERROR_C		//Texts for errors.

#endif

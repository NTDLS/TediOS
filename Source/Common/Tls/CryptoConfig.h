/*
    The ciphers, hashes and keys of mbedTLS, and what it gets from TediOS: see TlsPlatform.cpp. Everything that is not here is left out.
        Original/tf-psa-crypto/include/psa/crypto_config.h explains the names.
*/
#ifndef _TLS_CRYPTOCONFIG_H_
#define _TLS_CRYPTOCONFIG_H_

#define TF_PSA_CRYPTO_CONFIG_VERSION	0x01000000

//Encryption. Only ciphers that also seal the data.
#define PSA_WANT_ALG_GCM							1
#define PSA_WANT_ALG_CHACHA20_POLY1305				1
#define PSA_WANT_KEY_TYPE_AES						1
#define PSA_WANT_KEY_TYPE_CHACHA20					1

//Hashes. SHA-1 is only there because old roots are signed with it, which nobody checks: signatures with it are not accepted.
#define PSA_WANT_ALG_SHA_1							1
#define PSA_WANT_ALG_SHA_224						1
#define PSA_WANT_ALG_SHA_256						1
#define PSA_WANT_ALG_SHA_384						1
#define PSA_WANT_ALG_SHA_512						1
#define PSA_WANT_ALG_HMAC							1
#define PSA_WANT_ALG_HKDF							1
#define PSA_WANT_ALG_HKDF_EXTRACT					1
#define PSA_WANT_ALG_HKDF_EXPAND					1
#define PSA_WANT_ALG_TLS12_PRF						1
#define PSA_WANT_KEY_TYPE_HMAC						1
#define PSA_WANT_KEY_TYPE_DERIVE					1
#define PSA_WANT_KEY_TYPE_RAW_DATA					1

//Keys and signatures.
#define PSA_WANT_ALG_ECDH							1
#define PSA_WANT_ALG_ECDSA							1
#define PSA_WANT_ALG_RSA_PKCS1V15_SIGN				1
#define PSA_WANT_ALG_RSA_PSS						1
#define PSA_WANT_ECC_MONTGOMERY_255					1
#define PSA_WANT_ECC_SECP_R1_256					1
#define PSA_WANT_ECC_SECP_R1_384					1
#define PSA_WANT_ECC_SECP_R1_521					1
#define PSA_WANT_KEY_TYPE_ECC_PUBLIC_KEY			1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_BASIC		1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_IMPORT		1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_EXPORT		1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_GENERATE		1
#define PSA_WANT_KEY_TYPE_RSA_PUBLIC_KEY			1
#define PSA_WANT_KEY_TYPE_RSA_KEY_PAIR_BASIC		1	//mbedTLS wants it for servers with RSA.

#define MBEDTLS_PSA_CRYPTO_C
#define MBEDTLS_PSA_KEY_STORE_DYNAMIC
#define MBEDTLS_MD_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
#define MBEDTLS_PK_PARSE_EC_COMPRESSED
#define MBEDTLS_PK_WRITE_C
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_PEM_PARSE_C
#define MBEDTLS_PEM_WRITE_C

//The CPU.
#define MBEDTLS_HAVE_ASM
#define MBEDTLS_AESNI_C					//The instructions for AES, if the CPU has them.
#define MBEDTLS_ECP_NIST_OPTIM
#define MBEDTLS_NO_UDBL_DIVISION		//Dividing 128 bits needs a function of GCC that is not there.

//What TediOS does.
#define MBEDTLS_PLATFORM_C
#define MBEDTLS_HAVE_TIME
#define MBEDTLS_HAVE_TIME_DATE
#define MBEDTLS_PLATFORM_MS_TIME_ALT
#define MBEDTLS_PLATFORM_GMTIME_R_ALT
#define MBEDTLS_THREADING_C
#define MBEDTLS_THREADING_ALT
#define MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG	//The random numbers of the kernel.

#endif

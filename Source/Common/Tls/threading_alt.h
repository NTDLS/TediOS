/*
    The locks of mbedTLS, which includes this file by its name. TlsPlatform.cpp has their functions.
*/
#ifndef _TLS_THREADING_ALT_H_
#define _TLS_THREADING_ALT_H_

typedef struct _tag_Tls_Mutex {
	volatile unsigned int uState;	//The one of Mutex in API/Mutex.h.
} mbedtls_platform_mutex_t;

typedef int mbedtls_platform_condition_variable_t;	//mbedTLS has a place for these, but does not use them.

#endif

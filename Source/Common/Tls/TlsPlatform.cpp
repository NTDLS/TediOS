////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TlsPlatform.h, and those that mbedTLS calls by their names.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "TlsPlatform.h"

#include <time.h>
#include "mbedtls/threading.h"
#include "mbedtls/platform_time.h"
#include "mbedtls/platform_util.h"
#include "psa/crypto.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SECONDS_PER_DAY	86400

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//mbedtls_platform_mutex_t is a Mutex that C can have in a struct.
static Mutex *ToMutex(mbedtls_platform_mutex_t *pMutex)
{
	return (Mutex *)pMutex;
}

static int InitMutex(mbedtls_platform_mutex_t *pMutex)
{
	pMutex->uState = 0;
	return 0;
}

static void FreeMutex(mbedtls_platform_mutex_t *pMutex)
{
	(void)pMutex;
}

static int LockMutex(mbedtls_platform_mutex_t *pMutex)
{
	ToMutex(pMutex)->Lock();
	return 0;
}

static int UnlockMutex(mbedtls_platform_mutex_t *pMutex)
{
	ToMutex(pMutex)->Unlock();
	return 0;
}

bool TlsStart(void)
{
	static Mutex Lock;
	static bool bPlatform;

	MutexGuard Guard(&Lock);
	if(!bPlatform)
	{
		mbedtls_threading_set_alt(InitMutex, FreeMutex, LockMutex, UnlockMutex, NULL, NULL, NULL, NULL, NULL);
		bPlatform = true;
	}
	return psa_crypto_init() == PSA_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Milliseconds that only go up. GetTickCount() starts again at 0 after 49 days, so this counts how often it did.
extern "C" mbedtls_ms_time_t mbedtls_ms_time(void)
{
	static Mutex Lock;
	static uint uLast;
	static ui64 uBefore;

	MutexGuard Guard(&Lock);
	const uint uNow = GetTickCount();
	if(uNow < uLast)
	{
		uBefore += 0x100000000ull;
	}
	uLast = uNow;
	return (mbedtls_ms_time_t)(uBefore + uNow);
}

//Seconds since 1970 to a date, both in UTC. For the dates of certificates.
extern "C" struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *pTime, struct tm *pOut)
{
	if(*pTime < 0)
	{
		return NULL;
	}
	const uint uDays = (uint)(*pTime / SECONDS_PER_DAY);
	const uint uSeconds = (uint)(*pTime % SECONDS_PER_DAY);
	SystemDate Date;
	DateOfDay(uDays, &Date);
	pOut->tm_year = Date.Year - 1900;
	pOut->tm_mon = Date.Month - 1;
	pOut->tm_mday = Date.Date;
	pOut->tm_hour = uSeconds / 3600;
	pOut->tm_min = uSeconds / 60 % 60;
	pOut->tm_sec = uSeconds % 60;
	pOut->tm_wday = (uDays + 4) % 7;	//1970-01-01 was a Thursday.
	pOut->tm_yday = uDays - DayNumber(Date.Year, 1, 1);
	pOut->tm_isdst = 0;
	return pOut;
}

//All random numbers of mbedTLS, also its keys. The kernel makes them, see Random.cpp.
extern "C" psa_status_t mbedtls_psa_external_get_random(mbedtls_psa_external_random_context_t *pContext, uint8_t *pOut,
	size_t uSize, size_t *pLength)
{
	(void)pContext;
	GetRandomBytes(pOut, (uint)uSize);
	*pLength = uSize;
	return PSA_SUCCESS;
}

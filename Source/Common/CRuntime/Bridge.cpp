////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The parts of the C runtime that TediOS does: memory, text, the time and the end of the process. The names of the C functions are
        given with asm(), because TediOS has C++ functions with the same names, like malloc().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Application/API/Preferences.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" void *CMalloc(size_t uBytes) asm("malloc");
extern "C" void *CCalloc(size_t uCount, size_t uSize) asm("calloc");
extern "C" void *CRealloc(void *p, size_t uBytes) asm("realloc");
extern "C" void CFree(void *p) asm("free");
extern "C" void CAbort(void) asm("abort") __attribute__((noreturn));
extern "C" void CExit(int iCode) asm("exit") __attribute__((noreturn));
extern "C" void CAssertFail(const char *sCondition, const char *sFile, int iLine) asm("__assert_fail") __attribute__((noreturn));
extern "C" long long CTime(long long *pOut) asm("time");
extern "C" int CSnprintf(char *sOut, size_t uMaxSize, const char *sFormat, ...) asm("snprintf");
extern "C" int CVsnprintf(char *sOut, size_t uMaxSize, const char *sFormat, va_list Arguments) asm("vsnprintf");

void *CMalloc(size_t uBytes)					{ return malloc(uBytes); }
void *CCalloc(size_t uCount, size_t uSize)		{ return calloc(uCount, uSize); }
void *CRealloc(void *p, size_t uBytes)			{ return realloc(p, uBytes); }
void CFree(void *p)								{ free(p); }
void CExit(int iCode)							{ Exit(iCode); for(;;); }

void CAbort(void)
{
	Abort("abort() was called");
	for(;;);
}

void CAssertFail(const char *sCondition, const char *sFile, int iLine)
{
	char sReason[256];
	snprintf(sReason, sizeof(sReason), "assert(%s) failed in %s, line %d", sCondition, sFile, iLine);
	Abort(sReason);
	for(;;);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CVsnprintf(char *sOut, size_t uMaxSize, const char *sFormat, va_list Arguments)
{
	return vsnprintf(sOut, (uint)uMaxSize, sFormat, Arguments);
}

int CSnprintf(char *sOut, size_t uMaxSize, const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	const int iLength = CVsnprintf(sOut, uMaxSize, sFormat, Arguments);
	va_end(Arguments);
	return iLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The clock of the system has the time of the user. The time zone of Preferences.yaml gives UTC, like for SFTP.
long long CTime(long long *pOut)
{
	SystemDate Date;
	SystemTime Time;
	GetDate(&Date);
	GetTime(&Time);
	const uint uLocal = (uint)DayNumber(Date.Year, Date.Month, Date.Date) * 86400 + Time.Hour * 3600 + Time.Minute * 60 + Time.Second;

	const Preferences Prefs;
	const uint uAbout = uLocal - Prefs.UtcOffset(uLocal) * 60;
	const long long iUtc = uLocal - Prefs.UtcOffset(uAbout) * 60;
	if(pOut)
	{
		*pOut = iUtc;
	}
	return iUtc;
}

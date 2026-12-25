////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The time. The clock of TediOS has the time of the user, and C code wants UTC. The difference is in the preferences: timeZone and summerTime.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <stdio.h>
#include <sys/resource.h>
#include <sys/times.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SECONDS_PER_DAY		86400
#define MICROSECONDS		1000000ll

static Mutex gClockLock;
static long long giBaseTime;		//Microseconds since 1970, at the moment of guBaseTicks. 0 before the first time.
static uint guBaseTicks;
static char gsTimeZone[64];			//What SetTimeZone() made, "TZ=..."

//The preferences are read once: they are in a file.
static const Preferences *GetPreferences(void)
{
	static Preferences *pPreferences;
	static Mutex Lock;
	MutexGuard Guard(&Lock);
	if(!pPreferences)
	{
		pPreferences = new Preferences();
	}
	return pPreferences;
}

//From seconds since 1970 in the time of the user.
static time_t LocalToUtc(time_t iLocal)
{
	const Preferences *pPreferences = GetPreferences();
	const time_t iAbout = iLocal - pPreferences->UtcOffset((uint)iLocal) * 60;
	return iLocal - pPreferences->UtcOffset((uint)iAbout) * 60;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

time_t Newlib::ToUtc(const SYSFILETIME *pTime)
{
	if(!pTime->uYear)
	{
		return 0;
	}
	return LocalToUtc((time_t)DayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) * SECONDS_PER_DAY
		+ pTime->uHour * 3600 + pTime->uMinute * 60 + pTime->uSecond);
}

void Newlib::ToFileTime(time_t iTime, SYSFILETIME *pOut)
{
	const time_t iLocal = iTime + GetPreferences()->UtcOffset((uint)iTime) * 60;
	const uint uLocal = (iLocal > 0) ? (uint)iLocal : 0;
	SystemDate Date;
	DateOfDay(uLocal / SECONDS_PER_DAY, &Date);
	memset(pOut, 0, sizeof(*pOut));
	pOut->uYear = Date.Year;
	pOut->uMonth = Date.Month;
	pOut->uDay = Date.Date;
	pOut->uHour = uLocal % SECONDS_PER_DAY / 3600;
	pOut->uMinute = uLocal % 3600 / 60;
	pOut->uSecond = uLocal % 60;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What localtime() uses. The rules for summer time are those of Preferences::UtcOffset().
void Newlib::SetTimeZone(void)
{
	if(getenv("TZ"))
	{
		return;
	}
	const Preferences *pPreferences = GetPreferences();
	const int iWinter = pPreferences->UtcOffset(0);	//January 1970. In TZ it is the other way around: how far UTC is ahead.
	const int iMinutes = (iWinter < 0) ? -iWinter : iWinter;
	const char *sSummer = pPreferences->Get("summerTime", "none");
	char sRules[40] = "";
	if(strcasecmp(sSummer, "us") == 0)
	{
		strcpy(sRules, "SUM,M3.2.0/2,M11.1.0/2");
	}
	else if(strcasecmp(sSummer, "eu") == 0)
	{
		//Everywhere at 1:00 UTC, which is 1 hour later in the time of the user for each hour that they are ahead.
		siprintf(sRules, "SUM,M3.5.0/%d,M10.5.0/%d", 1 + iWinter / 60, 2 + iWinter / 60);
	}
	siprintf(gsTimeZone, "TZ=LOC%s%d:%02d%s", (iWinter > 0) ? "-" : "", iMinutes / 60, iMinutes % 60, sRules);
	putenv(gsTimeZone);
	tzset();
}

bool Newlib::IsOwnTimeZone(const char *sVariable)
{
	return gsTimeZone[0] && strcmp(sVariable, gsTimeZone) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Seconds since 1970 in UTC, from the clock of the system.
static time_t ReadClock(void)
{
	SystemDate Date;
	SystemDate Before;
	SystemTime Time;
	do { //Again if midnight was in between.
		GetDate(&Before);
		GetTime(&Time);
		GetDate(&Date);
	} while(Date.Date != Before.Date);
	return LocalToUtc((time_t)DayNumber(Date.Year, Date.Month, Date.Date) * SECONDS_PER_DAY + Time.Hour * 3600 + Time.Minute * 60 + Time.Second);
}

//The clock only has seconds. The milliseconds since the start of the system give the rest: from the first time on they count, unless the clock says
//	something else, because it was set.
static long long GetMicroseconds(void)
{
	MutexGuard Guard(&gClockLock);
	const long long iClock = ReadClock() * MICROSECONDS;
	const uint uTicks = GetTickCount();
	long long iNow = giBaseTime + (uint)(uTicks - guBaseTicks) * 1000ll;
	if(!giBaseTime || iNow < iClock - MICROSECONDS || iNow > iClock + 2 * MICROSECONDS)
	{
		giBaseTime = iNow = iClock;
		guBaseTicks = uTicks;
	}
	return iNow;
}

extern "C" int gettimeofday(struct timeval *pOut, void *pZone)
{
	const long long iNow = GetMicroseconds();
	if(pOut)
	{
		pOut->tv_sec = iNow / MICROSECONDS;
		pOut->tv_usec = iNow % MICROSECONDS;
	}
	if(pZone)
	{
		memset(pZone, 0, sizeof(struct timezone));
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Milliseconds that all threads of this process have run.
static uint GetCpuTime(void)
{
	const uint uId = GetProcessId();
	uint uResult = 0;
	uint uCount = ListProcesses(NULL, 0) + 8; //Some more can have started before the next call.
	PROCESSINFO *pList = (PROCESSINFO *)malloc(uCount * sizeof(PROCESSINFO));
	if(pList)
	{
		const uint uAll = ListProcesses(pList, uCount);
		for(uint uProcess = 0; uProcess < uAll && uProcess < uCount; uProcess++)
		{
			if(pList[uProcess].uId == uId)
			{
				uResult = pList[uProcess].uCpuTime;
			}
		}
		free(pList);
	}
	return uResult;
}

//clock() is this too. CLOCKS_PER_SEC is 1000.
extern "C" clock_t times(struct tms *pOut)
{
	if(pOut)
	{
		memset(pOut, 0, sizeof(*pOut));
		pOut->tms_utime = GetCpuTime();
	}
	return GetTickCount();
}

int getrusage(int iWho, struct rusage *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	if(iWho == RUSAGE_SELF)
	{
		const uint uMilliseconds = GetCpuTime();
		pOut->ru_utime.tv_sec = uMilliseconds / 1000;
		pOut->ru_utime.tv_usec = uMilliseconds % 1000 * 1000;
		return 0;
	}
	return (iWho == RUSAGE_CHILDREN) ? 0 : Newlib::Fail(EINVAL);
}

int clock_gettime(clockid_t uClock, struct timespec *pOut)
{
	if(uClock == CLOCK_REALTIME)
	{
		const long long iNow = GetMicroseconds();
		pOut->tv_sec = iNow / MICROSECONDS;
		pOut->tv_nsec = iNow % MICROSECONDS * 1000;
		return 0;
	}
	if(uClock != CLOCK_MONOTONIC && uClock != CLOCK_PROCESS_CPUTIME_ID)
	{
		return Newlib::Fail(EINVAL);
	}
	const uint uMilliseconds = (uClock == CLOCK_MONOTONIC) ? GetTickCount() : GetCpuTime();
	pOut->tv_sec = uMilliseconds / 1000;
	pOut->tv_nsec = uMilliseconds % 1000 * 1000000;
	return 0;
}

int clock_getres(clockid_t uClock, struct timespec *pOut)
{
	if(uClock != CLOCK_REALTIME && uClock != CLOCK_MONOTONIC && uClock != CLOCK_PROCESS_CPUTIME_ID)
	{
		return Newlib::Fail(EINVAL);
	}
	if(pOut)
	{
		pOut->tv_sec = 0;
		pOut->tv_nsec = 1000000;
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int nanosleep(const struct timespec *pTime, struct timespec *pLeft)
{
	if(pTime->tv_sec < 0 || pTime->tv_nsec < 0 || pTime->tv_nsec >= 1000000000)
	{
		return Newlib::Fail(EINVAL);
	}
	//At least as long as asked for. In parts: Sleep() has 32 bits.
	unsigned long long uLeft = pTime->tv_sec * 1000ull + (pTime->tv_nsec + 999999) / 1000000;
	while(uLeft)
	{
		const uint uPart = (uLeft > 1000000) ? 1000000 : (uint)uLeft;
		const uint uStart = GetTickCount();
		if(!Sleep(uPart) && Newlib::CheckBreak())
		{
			const uint uSlept = GetTickCount() - uStart;
			uLeft -= (uSlept < uLeft) ? uSlept : uLeft;
			if(pLeft)
			{
				pLeft->tv_sec = uLeft / 1000;
				pLeft->tv_nsec = uLeft % 1000 * 1000000;
			}
			return -1;
		}
		uLeft -= uPart;
	}
	return 0;
}

unsigned sleep(unsigned uSeconds)
{
	struct timespec Time = { (time_t)uSeconds, 0 };
	struct timespec Left = { 0, 0 };
	return nanosleep(&Time, &Left) == 0 ? 0 : (unsigned)(Left.tv_sec + (Left.tv_nsec ? 1 : 0));
}

int usleep(useconds_t uMicroseconds)
{
	struct timespec Time = { (time_t)(uMicroseconds / 1000000), (long)(uMicroseconds % 1000000) * 1000 };
	return nanosleep(&Time, NULL);
}

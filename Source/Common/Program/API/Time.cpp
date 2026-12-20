////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_TIME_CPP_
#define _API_TIME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Time.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Preferences.h"
#include "Time.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char days[8][10] = {
    "Sunday",
    "Monday",
    "Tuesday",
    "Wednesday",
    "Thursday",
    "Friday",
    "Saturday"
};

static const char months[13][10] = {
    "Janurary",
    "February",
    "March",
    "April",
    "May",
    "June",
    "July",
    "August",
    "September",
    "October",
    "November",
    "December"
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetTime(SystemTime *pOut)
{
	SysCall(SYS_TIME_GETTIME, (uintptr_t)pOut);
}

void GetDate(SystemDate *pOut)
{
	SysCall(SYS_TIME_GETDATE, (uintptr_t)pOut);
}

//The way that the user wants to see it, see Preferences.h.
void PrintTime(void)
{
	SystemTime Time;
	GetTime(&Time);
	const Preferences Prefs;
	char sTime[PREFERENCES_TIME_SIZE];
	Prefs.FormatTime(&Time, true, sTime, sizeof(sTime));
	printf("%s", sTime);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PrintDate(void)
{
	SystemDate date;

	SysCall(SYS_TIME_GETDATE, (uintptr_t)&date);

	printf("%s, %s %d, %d",
        days[date.Day],
        months[date.Month - 1],
        date.Date, date.Year);
}


uint GetTickCount(void)
{
	return SysCall(SYS_TIME_GETTICKS);
}

bool Sleep(uint uMilliseconds)
{
	return SysCall(SYS_TIME_SLEEP, uMilliseconds) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

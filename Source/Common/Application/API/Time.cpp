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
	char sTime[PREFERENCES_TEXT_SIZE];
	Prefs.FormatTime(&Time, true, sTime, sizeof(sTime));
	printf("%s", sTime);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PrintDate(void)
{
	SystemDate Date;
	GetDate(&Date);
	const Preferences Prefs;
	char sDate[PREFERENCES_TEXT_SIZE];
	Prefs.FormatDate(&Date, true, sDate, sizeof(sDate));
	printf("%s", sDate);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The year is counted from March, so that the leap day is its last.
int DayNumber(int iYear, int iMonth, int iDay)
{
	iYear -= (iMonth <= 2) ? 1 : 0;
	const int iMonths = (iMonth + 9) % 12;
	return iYear * 365 + iYear / 4 - iYear / 100 + iYear / 400 + (iMonths * 153 + 2) / 5 + iDay - 1 - 719468;
}

void DateOfDay(uint uDays, SystemDate *pOut)
{
	const uint uEra = (uDays + 719468) / 146097;				//400-year periods since 0000-03-01.
	const uint uDayOfEra = uDays + 719468 - uEra * 146097;
	const uint uYearOfEra = (uDayOfEra - uDayOfEra / 1460 + uDayOfEra / 36524 - uDayOfEra / 146096) / 365;
	const uint uDayOfYear = uDayOfEra - (365 * uYearOfEra + uYearOfEra / 4 - uYearOfEra / 100);
	const uint uMonthIndex = (5 * uDayOfYear + 2) / 153;		//March is 0.
	pOut->Date = uDayOfYear - (153 * uMonthIndex + 2) / 5 + 1;
	pOut->Month = (uMonthIndex < 10) ? uMonthIndex + 3 : uMonthIndex - 9;
	pOut->Year = uYearOfEra + uEra * 400 + (pOut->Month <= 2 ? 1 : 0);
	pOut->Day = (uDays + 4) % 7; //1970-01-01 was a Thursday.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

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

void PrintTime(void)
{
    SystemTime ST;

    SysCall(SYS_TIME_GETTIME, (uintptr_t)&ST);

    if(ST.Hour < 10) printf("0");
	if((ST.Hour % 12) == 0)
    {
		printf("%d", 12);
    }
	else{
        printf("%d", ST.Hour % 12);
     }
    printf(":");

    if(ST.Minute < 10)
    {
        printf("0");
    }
    printf("%d", ST.Minute);
    printf(":");

    if(ST.Second < 10)
    {
        printf("0");
    }
    printf("%d", ST.Second);

	if (ST.Hour >= 12)
    {
		printf(" PM ");
    }
	else printf(" AM ");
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

/*
    The time, in UTC, for C code from others. See Bridge.cpp.
*/
#ifndef _CRUNTIME_TIME_H_
#define _CRUNTIME_TIME_H_

#include <stddef.h>

typedef long long time_t;

struct tm {
	int tm_sec;
	int tm_min;
	int tm_hour;
	int tm_mday;
	int tm_mon;
	int tm_year;
	int tm_wday;
	int tm_yday;
	int tm_isdst;
};

#ifdef __cplusplus
extern "C"
#endif
time_t time(time_t *pOut);	//Seconds since 1970, in UTC.

#endif

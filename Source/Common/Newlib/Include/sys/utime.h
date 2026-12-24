/*
    utime(), see Newlib/Directories.cpp. utime.h of newlib includes this file: each system has its own.
*/
#ifndef _SYS_UTIME_H
#define _SYS_UTIME_H

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct utimbuf {
	time_t actime;		/* TediOS does not keep when a file was read. */
	time_t modtime;
};

int utime(const char *__path, const struct utimbuf *__times);

#ifdef __cplusplus
}
#endif

#endif

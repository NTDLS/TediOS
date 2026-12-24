/*
    sys/stat.h of newlib, with lstat(), which it only has for some systems. TediOS has no links, so it is the same as stat().
*/
#ifndef _TEDIOS_SYS_STAT_H_
#define _TEDIOS_SYS_STAT_H_

#include_next <sys/stat.h>

#ifdef __cplusplus
extern "C" {
#endif

int lstat(const char *__restrict __path, struct stat *__restrict __out);

#ifdef __cplusplus
}
#endif

#endif

/*
    stdio.h of newlib, with getline() and getdelim(). It has them, but only as __getline() and __getdelim().
*/
#ifndef _TEDIOS_STDIO_H_
#define _TEDIOS_STDIO_H_

#include_next <stdio.h>

#if __POSIX_VISIBLE >= 200809

#ifdef __cplusplus
extern "C" {
#endif

ssize_t getline(char **__restrict __line, size_t *__restrict __size, FILE *__restrict __stream);
ssize_t getdelim(char **__restrict __line, size_t *__restrict __size, int __end, FILE *__restrict __stream);

#ifdef __cplusplus
}
#endif

#endif

#endif

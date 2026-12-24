/*
    Memory, numbers and sorting, for C code from others. See Numbers.c and Bridge.cpp.
*/
#ifndef _CRUNTIME_STDLIB_H_
#define _CRUNTIME_STDLIB_H_

#include <stddef.h>

#ifdef __cplusplus //A header from others in the C++ code of TediOS, which has functions of its own with these names.
#include "../STDLib.H"
#else

#define EXIT_SUCCESS	0
#define EXIT_FAILURE	1

void *malloc(size_t uBytes);
void *calloc(size_t uCount, size_t uSize);
void *realloc(void *p, size_t uBytes);
void free(void *p);
void abort(void) __attribute__((noreturn));
void exit(int iCode) __attribute__((noreturn));
int abs(int i);
long labs(long i);
long long llabs(long long i);
int atoi(const char *s);
long atol(const char *s);
long strtol(const char *s, char **ppEnd, int iBase);
unsigned long strtoul(const char *s, char **ppEnd, int iBase);
long long strtoll(const char *s, char **ppEnd, int iBase);
unsigned long long strtoull(const char *s, char **ppEnd, int iBase);
void qsort(void *pItems, size_t uCount, size_t uSize, int (*Compare)(const void *, const void *));

#endif

#endif

/*
    Text and memory, for C code from others. memcpy(), memmove() and memset() are in TEDIOS.BXL, the rest in Strings.c.
*/
#ifndef _CRUNTIME_STRING_H_
#define _CRUNTIME_STRING_H_

#include <stddef.h>

#ifdef __cplusplus //A header from others in the C++ code of TediOS, which has functions of its own with these names.
#include "../STDLib.H"
#else

void *memcpy(void *pTo, const void *pFrom, size_t uBytes);
void *memmove(void *pTo, const void *pFrom, size_t uBytes);
void *memset(void *pTo, int iByte, size_t uBytes);
int memcmp(const void *p1, const void *p2, size_t uBytes);
void *memchr(const void *p, int iByte, size_t uBytes);
size_t strlen(const char *s);
size_t strnlen(const char *s, size_t uMax);
int strcmp(const char *s1, const char *s2);
int strncmp(const char *s1, const char *s2, size_t uMax);
char *strcpy(char *sTo, const char *sFrom);
char *strncpy(char *sTo, const char *sFrom, size_t uMax);
char *strcat(char *sTo, const char *sFrom);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *s, const char *sFind);
size_t strspn(const char *s, const char *sAccept);
size_t strcspn(const char *s, const char *sReject);

#endif

#endif

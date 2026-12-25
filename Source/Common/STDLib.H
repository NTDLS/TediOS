////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEDIOS_STDLIB_H_
#define _TEDIOS_STDLIB_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Basic C runtime functions.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Types.H"
#include "SPrintF.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHECK_FLAG(flags,bit) ((flags) & (1 << (bit)))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int HexToDec(const char *sHexString);
int strcmpi(const char *s1, const char *s2);
int strnicmp(const char *s1, const char *s2, uint n);
ushort *memsetw(ushort *dest, ushort val, int count);
int itoa(int iValue, char *sOutValue);
int utoa(unsigned int uValue, char *sOutValue);

#ifdef HAS_C_LIBRARY
	#include <ctype.h>
	#include <stdlib.h>
	#include <string.h>
#else
char *strcat(char *s, const char *append);
char *strncat(char *dst, const char *src, uint n);
char *strncpy(char *dst, const char *src, uint n);
char memcmp(void *_m1, void *_m2, int n);
int strcmp(const char *s1, const char *s2);
int strncmp(const char *s1, const char *s2, uint n);
char *strcpy(char *to, const char *from);
uint strlen(const char *str);
int isalnum(int c);
int isalpha(int c);
int isdigit(int c);
int isxdigit(int c);
int atoi(const char *sInValue);
extern "C" void *memcpy(void *dest, const void *src, size_t count); //Declared in "memcpy.S"
extern "C" void *memmove(void *dest, const void *source, size_t num);
extern "C" void *memset(void *buffer, int ch, size_t num);
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

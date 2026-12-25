////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TYPES_H_
#define _TYPES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Global types.

    An application that has a C library, Newlib, can use these headers together with those of it, like <stdio.h>. Then HAS_C_LIBRARY is defined, and what both
        have, like malloc() and printf(), only comes from the C library. Without one, like in TediOS itself, it is all from here.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#if __STDC_HOSTED__ || defined(_NEWLIB_VERSION)
	#define HAS_C_LIBRARY
#endif

#include "VAList.H"

#ifdef HAS_C_LIBRARY
	#include <stddef.h>
	#include <stdint.h>
	#include <sys/types.h>
	#ifndef __cplusplus
		#include <stdbool.h>
	#endif
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifndef HAS_C_LIBRARY
#define LITTLE_ENDIAN
#define false 0
#define true  1
#ifdef __cplusplus
#define NULL __null //As large as a pointer, also as one of the "..." arguments.
#else
#define NULL ((void *)0)
#endif

typedef __SIZE_TYPE__ size_t;
typedef __UINTPTR_TYPE__ uintptr_t; //A number that can hold an address. A uint can not in 64-bit code.
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef long long si64;
typedef short int sint;
typedef signed char schar;
typedef signed short sshort;
typedef unsigned char byte;
typedef unsigned char uchar;
typedef unsigned int dword;
typedef unsigned int uint32;
typedef unsigned int uint;
typedef unsigned long long ui64;
typedef unsigned short int usint;
typedef unsigned short int word;
typedef unsigned short ushort;
//typedef unsigned char bool;

//Generic error codes, used throughout the kernel.
#define S_OK         0
#define E_FAIL       1
#define E_INVALIDARG 2
#define E_NOMEM      3
#define E_NOSYS      4
#define E_BUSY       5

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

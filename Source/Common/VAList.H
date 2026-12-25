# ifndef _VALIST_H
# define _VALIST_H
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Types.H"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The compiler knows how it passes the arguments: on the stack, or also in registers in 64-bit code. Small types are passed
//	as an int or double, so va_arg() can not be used with char, short or float.
#ifdef HAS_C_LIBRARY
	#include <stdarg.h>
#else
typedef __builtin_va_list va_list;

#define va_start(AP, LASTARG)	__builtin_va_start(AP, LASTARG)
#define va_end(AP)				__builtin_va_end(AP)
#define va_arg(AP, TYPE)		__builtin_va_arg(AP, TYPE)
#define va_copy(TO, AP)			__builtin_va_copy(TO, AP)
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
# endif

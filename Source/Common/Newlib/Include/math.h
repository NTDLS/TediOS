/*
    math.h of newlib, for tcc too. Without the functions that GCC has itself, its macros for the kind of a number only work for float and double.
*/
#ifndef _TEDIOS_MATH_H_
#define _TEDIOS_MATH_H_

#include_next <math.h>

#ifdef __TINYC__

/* These are numbers of tcc itself. */
#undef INFINITY
#undef NAN
#define INFINITY	__inf__
#define NAN			__nan__

/* There is a function, and tgmath.h makes a macro of its own. */
#undef log2

#if __ISO_C_VISIBLE >= 1999

#undef fpclassify
#undef isfinite
#undef isinf
#undef isnan
#undef isnormal
#undef signbit
#undef isgreater
#undef isgreaterequal
#undef isless
#undef islessequal
#undef islessgreater
#undef isunordered

/* The smallest number with all its digits, of the same type. */
#define __TINYC_SMALLEST(x)	(sizeof(x) == sizeof(float) ? 1.17549435e-38F : sizeof(x) == sizeof(double) ? 2.2250738585072014e-308 : 3.3621031431120935063e-4932L)

/* A number that is not finite is not 0 after it is subtracted from itself. */
#define isnan(x)		({ __typeof__(x) __n = (x); __n != __n; })
#define isfinite(x)		({ __typeof__(x) __n = (x); __n - __n == 0; })
#define isinf(x)		({ __typeof__(x) __n = (x); __n == __n && __n - __n != 0; })
#define isnormal(x)		({ __typeof__(x) __n = (x); __n - __n == 0 && (__n < 0 ? -__n : __n) >= __TINYC_SMALLEST(__n); })
#define fpclassify(x)	({ __typeof__(x) __n = (x); __n != __n ? FP_NAN : __n - __n != 0 ? FP_INFINITE : __n == 0 ? FP_ZERO \
	: (__n < 0 ? -__n : __n) >= __TINYC_SMALLEST(__n) ? FP_NORMAL : FP_SUBNORMAL; })
/* A long double is 10 bytes in 16. */
#define signbit(x)		({ __typeof__(x) __n = (x); ((unsigned char *)&__n)[sizeof(__n) == 16 ? 9 : sizeof(__n) - 1] >> 7; })

#define isgreater(x, y)			((x) > (y))
#define isgreaterequal(x, y)	((x) >= (y))
#define isless(x, y)			((x) < (y))
#define islessequal(x, y)		((x) <= (y))
#define islessgreater(x, y)		({ __typeof__(x) __n = (x); __typeof__(y) __m = (y); __n < __m || __n > __m; })
#define isunordered(x, y)		({ __typeof__(x) __n = (x); __typeof__(y) __m = (y); __n != __n || __m != __m; })

#endif

#endif

#endif

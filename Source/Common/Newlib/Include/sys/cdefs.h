/*
    sys/cdefs.h of newlib, for tcc too. It takes every compiler without __GNUC__ for a very old one, and replaces words that tcc knows itself. __ASMNAME is the name of a function for the linker.
*/
#ifndef _TEDIOS_SYS_CDEFS_H_
#define _TEDIOS_SYS_CDEFS_H_

#include_next <sys/cdefs.h>

#ifdef __TINYC__
#undef _Alignas
#undef _Alignof
#undef _Atomic
#undef _Noreturn
#undef _Static_assert
#undef _Thread_local
#undef __func__
#undef __min_size
#define __min_size(x)	(x)
#define __ASMNAME(cname)	cname
#endif

#endif

/*
    machine/_default_types.h of newlib, for tcc too. It only uses what the compiler knows about the types if that is GCC. For others it includes limits.h,
    and then an application gets a warning if it has a macro like PATH_MAX itself.
*/
#ifndef _TEDIOS_MACHINE_DEFAULT_TYPES_H_
#define _TEDIOS_MACHINE_DEFAULT_TYPES_H_

#include <sys/features.h>

#ifdef __TINYC__
#ifndef __SCHAR_MAX__
#define __SCHAR_MAX__	0x7f
#endif
#ifndef __SHRT_MAX__
#define __SHRT_MAX__	0x7fff
#endif
#pragma push_macro("__GNUC_PREREQ")
#undef __GNUC_PREREQ
#define __GNUC_PREREQ(maj, min)	1
#include_next <machine/_default_types.h>
#pragma pop_macro("__GNUC_PREREQ")
#else
#include_next <machine/_default_types.h>
#endif

#endif

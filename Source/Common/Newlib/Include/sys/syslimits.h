/*
    The limits of newlib, with those of TediOS.
*/
#ifndef _TEDIOS_SYS_SYSLIMITS_H_
#define _TEDIOS_SYS_SYSLIMITS_H_

#include_next <sys/syslimits.h>

#undef ARG_MAX
#undef NAME_MAX
#undef OPEN_MAX
#undef PATH_MAX
#define ARG_MAX		1048576	/* PROCESS_MAX_ARGUMENTS */
#define NAME_MAX	95		/* FILE_MAX_NAME, without the zero at the end */
#define OPEN_MAX	256		/* See Newlib/Files.cpp. */
#define PATH_MAX	512		/* APPLICATION_MAX_PATH */

/* What POSIX guarantees at least. */
#ifndef _POSIX_ARG_MAX
#define _POSIX_ARG_MAX 4096
#endif

#endif

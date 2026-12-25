/*
    The settings of newlib, which its own configure would write here. Every header of it includes this file. newlib.hin in the source of newlib
        says what each of them does.
*/
#ifndef __NEWLIB_H__
#define __NEWLIB_H__ 1

#include <_newlib_version.h>

/* printf() and scanf() with everything: long long, long double, %zd and the others of C99, and %2$s. */
#define _WANT_IO_LONG_LONG 1
#define _WANT_IO_LONG_DOUBLE 1
#define _WANT_IO_C99_FORMATS 1
#define _WANT_IO_POS_ARGS 1
#define _WANT_USE_GDTOA 1
#define _HAVE_LONG_DOUBLE 1

/* Characters of more than one byte, like UTF-8, once an application asks for them with setlocale(). */
#define _MB_CAPABLE 1
#define _MB_LEN_MAX 8
#define _WIDE_ORIENT 1

/* Files. */
#define _FSEEK_OPTIMIZATION 1
#define _FVWRITE_IN_STREAMIO 1
#define _UNBUF_STREAM_OPT 1

/* As many atexit() as an application wants. */
#define _ATEXIT_DYNAMIC_ALLOC 1

/* Threads: each has its own errno and the like, see Newlib/Threads.cpp. */
#define _RETARGETABLE_LOCKING 1
#define _REENT_CHECK_VERIFY 1
#ifndef __DYNAMIC_REENT__
#define __DYNAMIC_REENT__ 1
#endif

#define _HAVE_CC_INHIBIT_LOOP_TO_LIBCALL 1
#define _HAVE_INITFINI_ARRAY 1

/* read() and write() return a ssize_t, and not an int. */
#define _READ_WRITE_RETURN_TYPE _ssize_t
#define _READ_WRITE_BUFSIZE_TYPE __size_t

/* What TediOS has: clock_gettime() and nanosleep(). */
#define _POSIX_TIMERS 1
#define _POSIX_MONOTONIC_CLOCK 200112L
#define _POSIX_CPUTIME 200112L

#endif

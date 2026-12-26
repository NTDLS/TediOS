/*
    sys/features.h of newlib, with what TediOS has: threads. See Pthreads.cpp.
*/
#ifndef _TEDIOS_SYS_FEATURES_H_
#define _TEDIOS_SYS_FEATURES_H_

#include_next <sys/features.h>

#define _POSIX_THREADS					200809L
#define _POSIX_THREAD_ATTR_STACKSIZE	200809L
#define _POSIX_THREAD_SAFE_FUNCTIONS	200809L
#define _POSIX_TIMEOUTS					200809L
#define _POSIX_CLOCK_SELECTION			200809L
#define _POSIX_BARRIERS					200809L
#define _POSIX_READER_WRITER_LOCKS		200809L
#define _POSIX_SPIN_LOCKS				200809L
#define _UNIX98_THREAD_MUTEX_ATTRIBUTES	1

#endif

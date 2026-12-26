/*
    The types of pthread.h. This replaces the one of newlib, where everything is a number: here the objects are complete, so a lock needs no memory
    of its own, and one that is all zeros is ready to use. See Pthreads.cpp.
*/
#ifndef _SYS__PTHREADTYPES_H_
#define _SYS__PTHREADTYPES_H_

#include <sys/sched.h>

typedef __uint32_t pthread_t;		/* The id that TediOS gives it. */
typedef __uint32_t pthread_key_t;

#define PTHREAD_CREATE_JOINABLE			0
#define PTHREAD_CREATE_DETACHED			1
#define PTHREAD_SCOPE_PROCESS			0
#define PTHREAD_SCOPE_SYSTEM			1
#define PTHREAD_INHERIT_SCHED			1
#define PTHREAD_EXPLICIT_SCHED			2
#define PTHREAD_PROCESS_PRIVATE			0
#define PTHREAD_PROCESS_SHARED			1
#define PTHREAD_MUTEX_NORMAL			0
#define PTHREAD_MUTEX_RECURSIVE			1
#define PTHREAD_MUTEX_ERRORCHECK		2
#define PTHREAD_MUTEX_DEFAULT			PTHREAD_MUTEX_NORMAL
#ifndef PTHREAD_STACK_MIN
#define PTHREAD_STACK_MIN				16384
#endif
#define PTHREAD_KEYS_MAX				128
#define PTHREAD_DESTRUCTOR_ITERATIONS	4

typedef struct {
	size_t stacksize;
	int detachstate;
	struct sched_param schedparam;
} pthread_attr_t;

typedef struct {
	int type;
} pthread_mutexattr_t;

typedef struct {
	__uint32_t state;		/* 0 free, 1 locked, 2 locked and threads may wait for it. */
	int type;
	pthread_t owner;		/* Only for those that are recursive or check errors. */
	__uint32_t count;
} pthread_mutex_t;

#define _PTHREAD_MUTEX_INITIALIZER				{ 0, PTHREAD_MUTEX_NORMAL, 0, 0 }
#define PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP	{ 0, PTHREAD_MUTEX_RECURSIVE, 0, 0 }

typedef struct {
	clockid_t clock;
} pthread_condattr_t;

typedef struct {
	__uint32_t state;		/* The lowest bit: threads may wait for it. The others count the signals. */
	clockid_t clock;		/* 0 is CLOCK_REALTIME. */
} pthread_cond_t;

#define _PTHREAD_COND_INITIALIZER	{ 0, 0 }

typedef struct {
	__uint32_t state;		/* 0 not run, 1 running, 2 running and threads may wait for it, 3 done. */
} pthread_once_t;

#define _PTHREAD_ONCE_INIT			{ 0 }

typedef struct {
	int unused;
} pthread_rwlockattr_t;

typedef struct {
	pthread_mutex_t lock;	/* For the rest of this. */
	pthread_cond_t changed;
	__uint32_t readers;
	__uint32_t writers;		/* That wait. New readers wait for them. */
	pthread_t writer;		/* That has it. */
} pthread_rwlock_t;

#define _PTHREAD_RWLOCK_INITIALIZER	{ _PTHREAD_MUTEX_INITIALIZER, _PTHREAD_COND_INITIALIZER, 0, 0, 0 }

typedef struct {
	int unused;
} pthread_barrierattr_t;

typedef struct {
	pthread_mutex_t lock;
	pthread_cond_t full;
	__uint32_t count;
	__uint32_t waiting;
	__uint32_t round;
} pthread_barrier_t;

typedef __uint32_t pthread_spinlock_t;

#endif

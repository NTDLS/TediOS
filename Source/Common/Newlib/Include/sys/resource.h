/*
    sys/resource.h of newlib, with the limits of a process. They can be read, but not changed. See Unix.cpp.
*/
#ifndef _TEDIOS_SYS_RESOURCE_H_
#define _TEDIOS_SYS_RESOURCE_H_

#include_next <sys/resource.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RLIMIT_CPU		0
#define RLIMIT_FSIZE	1
#define RLIMIT_DATA		2
#define RLIMIT_STACK	3
#define RLIMIT_CORE		4
#define RLIMIT_NOFILE	5
#define RLIMIT_AS		6
#define RLIM_NLIMITS	7

typedef unsigned long rlim_t;

#define RLIM_INFINITY	(~(rlim_t)0)

struct rlimit {
	rlim_t rlim_cur;
	rlim_t rlim_max;
};

int getrlimit(int __what, struct rlimit *__out);
int setrlimit(int __what, const struct rlimit *__in);

#ifdef __cplusplus
}
#endif

#endif

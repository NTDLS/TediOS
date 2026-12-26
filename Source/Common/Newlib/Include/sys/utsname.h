/*
    What the system is. See Unix.cpp.
*/
#ifndef _TEDIOS_SYS_UTSNAME_H_
#define _TEDIOS_SYS_UTSNAME_H_

#ifdef __cplusplus
extern "C" {
#endif

struct utsname {
	char sysname[32];
	char nodename[32];
	char release[32];
	char version[32];
	char machine[32];
};

int uname(struct utsname *__out);

#ifdef __cplusplus
}
#endif

#endif

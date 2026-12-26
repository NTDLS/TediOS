/*
    How large a disk is, and how much of it is free. See Unix.cpp.
*/
#ifndef _TEDIOS_SYS_STATVFS_H_
#define _TEDIOS_SYS_STATVFS_H_

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ST_RDONLY	1
#define ST_NOSUID	2

struct statvfs {
	unsigned long f_bsize;
	unsigned long f_frsize;
	fsblkcnt_t f_blocks;		/* Of f_frsize bytes, as the next two. */
	fsblkcnt_t f_bfree;
	fsblkcnt_t f_bavail;
	fsfilcnt_t f_files;			/* Not known: 0, as the next two. */
	fsfilcnt_t f_ffree;
	fsfilcnt_t f_favail;
	unsigned long f_fsid;		/* The letter of the disk. */
	unsigned long f_flag;
	unsigned long f_namemax;
};

int statvfs(const char *__restrict __path, struct statvfs *__restrict __out);
int fstatvfs(int __file, struct statvfs *__out);

#ifdef __cplusplus
}
#endif

#endif

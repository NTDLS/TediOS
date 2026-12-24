/*
    The contents of a directory, see Newlib/Directories.cpp. dirent.h of newlib includes this file: each system has its own.
*/
#ifndef _SYS_DIRENT_H_
#define _SYS_DIRENT_H_

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAXNAMLEN	95
#define _DIRENT_HAVE_D_TYPE

/* TediOS only has the first three. Code for other systems also names the others. */
#define DT_UNKNOWN	0
#define DT_DIR		4
#define DT_REG		8
#define DT_FIFO		1
#define DT_CHR		2
#define DT_BLK		6
#define DT_LNK		10
#define DT_SOCK		12
#define DT_WHT		14

struct dirent {
	ino_t d_ino;
	unsigned char d_type;	/* DT_* */
	char d_name[MAXNAMLEN + 1];
};

typedef struct __TediOS_Directory DIR;

DIR *opendir(const char *__path);
struct dirent *readdir(DIR *__directory);
int readdir_r(DIR *__restrict __directory, struct dirent *__restrict __entry, struct dirent **__restrict __result);
void rewinddir(DIR *__directory);
long telldir(DIR *__directory);
void seekdir(DIR *__directory, long __place);
int closedir(DIR *__directory);

int scandir(const char *__path, struct dirent ***__list, int (*__select)(const struct dirent *),
	int (*__compare)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **__a, const struct dirent **__b);

#ifdef __cplusplus
}
#endif

#endif

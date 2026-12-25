////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IOCACHESETTINGS_H_
#define _IOCACHESETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads System\IOCache.yaml, the settings of the cache of the disks. The kernel does when it starts, and "iocache /reload"
        when the file has changed, so both understand it in the same way.

        enabled: true
        size: auto          MB of memory, or auto: a part of what the system has
        flushAfter: 2       seconds, also like 0.5
        exclude: [D:]       drive letters that are never cached

    See Documentation/Kernel/DiskCache.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IOCACHE_SETTINGS_FILE	"C:\\System\\IOCache.yaml"
#define IOCACHE_SETTINGS_SIZE	8192	//The largest file.

typedef struct _tag_IO_Cache_File {
	SYSIOCACHESETTINGS Settings;	//For SYS_SFS_SETCACHE. The defaults where the file says nothing.
	uint uErrorLine;			//Where sError is, from 1. 0 if it is about the whole file.
	const char *sError;			//NULL if there is none.
} IOCACHEFILE;

//The settings without a file: on, automatic size, 2 seconds, nothing excluded.
void DefaultIOCacheSettings(SYSIOCACHESETTINGS *pOut);

//Reads the text of the file, which it changes. False with the error, and the defaults in Settings, if something is wrong.
bool ParseIOCacheSettings(char *sText, IOCACHEFILE *pOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

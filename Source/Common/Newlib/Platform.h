////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NEWLIB_PLATFORM_H_
#define _NEWLIB_PLATFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    For the files here that connect newlib with TediOS: the headers of both. Those of newlib come first, see HAS_C_LIBRARY in Types.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <reent.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>

#include "../Application/API/SystemCall.h"
#include "../Application/API/Applications.h"
#include "../Application/API/AppSettings.h"
#include "../Application/API/FileSystem.h"
#include "../Application/API/Mutex.h"
#include "../Application/API/MutexGuard.h"
#include "../Application/API/Preferences.h"
#include "../Application/API/Threads.h"
#include "../Application/API/Time.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PROCESS_BREAK_EXIT_CODE		130		//Of a process that CTRL+C ended, as on other systems: 128 + SIGINT.

namespace Newlib {
	//What each thread has for itself.
	struct THREADRECORD {
		struct _reent Reent;		//errno and the like. Not used for the first thread.
		uint uId;					//0 until something asks for it.
		void *pValues[PTHREAD_KEYS_MAX];	//pthread_setspecific()
		uint uKeyUses[PTHREAD_KEYS_MAX];	//Which use of the key the value is for: a deleted key can be made again.
		struct _pthread_cleanup_context *pCleanup;

		//The rest is for threads of pthread_create().
		void *(*pStart)(void *);
		void *pArgument;			//And later the result.
		bool bDetached;
		volatile bool bEnding;		//It does not use this record anymore.
		THREADRECORD *pNext;
	};

	//Threads.cpp
	THREADRECORD *ThisThread(void);	//NULL if there is no memory for it.
	THREADRECORD *NewThreadRecord(void);
	void FreeThreadRecord(THREADRECORD *pRecord);

	//Errors.cpp
	int Fail(int iError);			//Sets errno and returns -1.
	int FailFile(void);				//The same, with why the last system call for a file failed.

	//Files.cpp
	void CloseFiles(void);			//At the end of the process.
	bool DeleteWhenClosed(const char *sPath);	//If this process has the file open: it goes when that is closed. False if it is not open.

	//Directories.cpp
	bool GetPath(const char *sPath, char *sOut);	//The complete path for TediOS, room for APPLICATION_MAX_PATH. Sets errno if it fails.
	void FillStat(const char *sFullPath, const SYSFILEINFO *pInfo, struct stat *pOut);

	//Processes.cpp
	bool CheckBreak(void);			//Has CTRL+C been pressed? Ends the process, unless it has a handler for SIGINT. True, with errno, if that returned.

	//Clock.cpp
	time_t ToUtc(const SYSFILETIME *pTime);
	void ToFileTime(time_t iTime, SYSFILETIME *pOut);
	void SetTimeZone(void);			//The environment variable TZ, from the preferences of the user, if it is not there.
	bool IsOwnTimeZone(const char *sVariable);	//It is the "TZ=..." of SetTimeZone().
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

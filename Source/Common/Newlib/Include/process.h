/*
    Starting another process and waiting for it, as on other systems without fork(). See Processes.cpp.
*/
#ifndef _TEDIOS_PROCESS_H_
#define _TEDIOS_PROCESS_H_

#ifdef __cplusplus
extern "C" {
#endif

#define P_WAIT	0		/* The only mode: returns after the process has exited. */

/* The path of an application, or with spawnvp() also a name that is in PATH. psArguments ends with NULL, and its first one is not used. Returns the exit code, 128
   and the number of a signal if the process was terminated, or -1 with errno: E2BIG if the arguments are too long or have a " in them. */
int spawnv(int iMode, const char *sPath, char *const *psArguments);
int spawnvp(int iMode, const char *sName, char *const *psArguments);

#ifdef __cplusplus
}
#endif

#endif

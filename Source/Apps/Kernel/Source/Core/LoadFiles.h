////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADFILES_H_
#define _LOADFILES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The files of applications and libraries, for ElfImage.h. They are read with gStorageLock, but asking a drive of another process (see Drives.h)
        must not have it. So those files are read into memory first, without the lock:

            LOADSET *pSet = LoadFiles::Begin(sPath);
            do {
                MutexGuard Guard(&gStorageLock);
                LoadFiles::Use(pSet);
                ...							//A file that is not in the set yet can not be found, and the set remembers it.
                LoadFiles::Use(NULL);
            } while(LoadFiles::Fetch(pSet));	//Reads what was missing. Then it starts again.
            LoadFiles::End(pSet);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"

typedef struct _tag_Load_Set LOADSET;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace LoadFiles {
	LOADSET *Begin(const char *sApplication);	//NULL if it is on a normal disk. Then nothing else has to be done.
	void Use(LOADSET *pSet);					//With gStorageLock, like the next ones.
	bool IsMissing(const LOADSET *pSet);		//Something was not in it, so what was found meanwhile can be wrong.
	bool Fetch(LOADSET *pSet);					//Without the lock. False if nothing is missing, or it could not be read.
	void End(LOADSET *pSet);

	//For ElfImage and Libraries, with gStorageLock:
	bool GetInfo(const char *sPath, SYSFILEINFO *pOut);
	uint Open(const char *sPath);				//A handle, 0 if it failed.
	bool ReadAt(uint uHandle, ui64 uOffset, void *pOut, uint uBytes);
	void Close(uint uHandle);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

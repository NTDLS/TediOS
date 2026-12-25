////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEMANAGER_H_
#define _FILEMANAGER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Files and directories on all disks. Passes each call on to the file system of that disk: CDFileSystem for the CD drive, and
        SimpleFileSystem for everything else. The disks that a process provides are not here, see Drives.h. These match the SYS_FILE_* and SYS_DIR_* calls in "Common/SysCall.H".

    The disk drivers wait in the middle of their work, so only one thread at a time may use the disks: whoever uses
        Files, SFS, CDFS, ATA or CD must have gStorageLock. The system calls take it for those calls.

    Those system calls do not have the kernel lock (see Locks.h), so gStorageLock is all that keeps others out. Code in these classes and
        drivers must not use anything else of the kernel, except what has a lock itself: malloc() and free(), the scheduler, the clock,
        the serial log and the BIOS calls. The reverse too: the kernel lock is not enough to use the disks.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "../Core/Scheduler.h"

extern MUTEX gStorageLock;
extern WAITQUEUE gUnlocked;

struct _tag_Enum_Disk;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileManager {
public:
	uint LastError(void); //SFSERROR_*, of the last call that this thread made.

	uint OpenFile(const char *sPath, uint uMode);
	bool CloseFile(uint uHandle);
	uint ReadFile(uint uHandle, void *pOut, uint uBytes);
	uint WriteFile(uint uHandle, const void *pIn, uint uBytes);
	bool SeekFile(uint uHandle, ui64 uPosition);
	bool SetFileSize(uint uHandle, ui64 uSize);
	ui64 GetFileSize(uint uHandle);
	bool LockFile(uint uHandle, ui64 uStart, ui64 uLength, uint uMode, uint uTimeout); //Gives gStorageLock back while it waits.
	bool WaitUnlock(uint uTimeout); //The same.
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	bool DeleteFile(const char *sPath);
	bool CreateDirectory(const char *sPath);
	bool DeleteDirectory(const char *sPath);
	uint ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	bool GetFreeSpace(const char *sPath, ui64 *uBytes);
	bool Sync(const char *sPath);			//The write cache, see DiskCache.h.
	bool SyncFile(uint uHandle);
	bool SetCache(const SYSIOCACHESETTINGS *pSettings);
	bool WriteBootCode(const char *sPath, const byte *pCode, uint uBytes, bool bUefi);
	bool Rename(const char *sFrom, const char *sTo);
	bool SetFileTime(const char *sPath, const SYSFILETIME *pModified);
	uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount);
	bool ReadBlocks(struct _tag_Enum_Disk *pDisk, uint uBlock, uint uCount, void *pOut);
	bool Repair(struct _tag_Enum_Disk *pDisk, struct _tag_SFS_Repair *pRepair);
	bool MoveBlocks(struct _tag_Enum_Disk *pDisk, struct _tag_SFS_Move *pMove);
	bool Recover(ushort uChannel, ushort uDisk, bool bWrite);

	//Each process can only use its own files. 0 is the kernel.
	void CloseAllFiles(uint uProcess); //That the process opened.

private:
	bool IsCD(const char *sPath);
	uint Result(uint uResult, bool bIsCD);
	bool ReadOnly(void);
};

extern FileManager *Files;

//Makes a table of open files larger, so that only memory limits how many there can be. The new entries are zero. False if there
//	is no memory, and then the table is as it was. Pointers into it are not valid after this.
bool GrowFileTable(void **pTable, uint *uCount, uint uEntrySize);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

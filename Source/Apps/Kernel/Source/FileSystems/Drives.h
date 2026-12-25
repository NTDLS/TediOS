////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_DRIVES_H_
#define _KERNEL_DRIVES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Disks that a process provides: RdpServ has those of the client, for example. It gets a letter, and then all other processes use its files like those
        of any disk. The kernel puts what they want in a list, and they wait until the process that has the drive answers.

    That takes as long as it takes, and the process can need files itself meanwhile. So nothing here has gStorageLock, and code that has it must not
        call any of the functions that ask: the system calls decide before they take it, and applications are loaded with LoadFiles.h.
        gDrivesLock is for the lists only, nobody waits for an answer with it.
    The process can be wrong or malicious: what it answers is checked here, and those that wait can always be terminated.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/SysCall.H"

struct _tag_Mutex;

extern struct _tag_Mutex gDrivesLock;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DRIVE_HANDLE		0x40000000u	//All handles of files here have it, and those of FileManager do not.
#define DRIVE_HANDLE_MASK	0xC0000000u

namespace Drives {
	bool Has(const char *sPath);			//Is it on one of these? Without a lock, so it can be gone right after that.
	bool HasLetter(char cLetter);
	inline bool IsHandle(uintptr_t uHandle) { return (uHandle & DRIVE_HANDLE_MASK) == DRIVE_HANDLE; }
	uint List(SYSDISKINFO *pOut, uint uMaxCount);

	//For the process that has the drive, see SYS_DRIVE_*.
	uint Create(SYSDISKINFO *pInOut, bool bHidden);	//With gStorageLock, because of the letters.
	bool Remove(uint uId);
	bool SetSpace(uint uId, ui64 uCapacity, ui64 uFree);
	bool Next(uint uId, DRIVEREQUEST *pOut, void *pData, uint uTimeout);
	bool Answer(uint uId, const DRIVEANSWER *pIn, const void *pData);	//pIn is a copy.

	//The same as those of FileManager. They ask, and leave the error where FileManager::LastError() finds it.
	uint OpenFile(const char *sPath, uint uMode);
	bool CloseFile(uint uHandle);
	uint ReadFile(uint uHandle, void *pOut, uint uBytes);
	uint WriteFile(uint uHandle, const void *pIn, uint uBytes);
	bool SeekFile(uint uHandle, ui64 uPosition);
	bool SetFileSize(uint uHandle, ui64 uSize);
	ui64 GetFileSize(uint uHandle);
	bool LockFile(uint uHandle, ui64 uStart, ui64 uLength, uint uMode, uint uTimeout);
	bool SyncFile(uint uHandle);
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	bool DeleteFile(const char *sPath);
	bool CreateDirectory(const char *sPath);
	bool DeleteDirectory(const char *sPath);
	uint ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	bool Rename(const char *sFrom, const char *sTo);
	bool SetFileTime(const char *sPath, const SYSFILETIME *pModified);
	bool GetFreeSpace(const char *sPath, ui64 *uBytes);

	void CloseProcess(uint uProcess);		//Its files, and the drives that it has. Does not wait.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

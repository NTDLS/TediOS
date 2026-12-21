////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILESYSTEM_CPP_
#define _API_FILESYSTEM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FileSystem.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Time.h"
#include "FileSystem.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::GetDisk(const char *sPath, SYSSFSDISKINFO *pOut)
{
	return SysCall(SYS_SFS_GETDISK, (uintptr_t)sPath, (uintptr_t)pOut) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::FormatDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData)
{
	uint uTotalSteps = 1; //The first step returns the real number.

	for(uint uStep = 0; uStep < uTotalSteps; uStep++)
	{
		if(!SysCall(SYS_SFS_FORMATSTEP, uChannel, uDisk, uStep, (uintptr_t)&uTotalSteps))
		{
			return false;
		}
		if(pCallback)
		{
			pCallback(((float)uStep / (float)uTotalSteps) * 100.0f, pUserData);
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileSystem::GetBootDrive(void)
{
	return (uint)SysCall(SYS_SYSTEM_GETBOOTDRIVE);
}

//The letter of the disk that TediOS started from. The BIOS counts its hard disks in the order of the controllers, like the IDE disks.
char FileSystem::GetBootDisk(void)
{
	const uint uDrive = GetBootDrive();
	if(uDrive >= BOOT_DRIVE_FIRST_CD && uDrive != BOOT_DRIVE_UNKNOWN)
	{
		SYSDISKINFO Disks[32];
		const uint uCount = ListDisks(Disks, 32);
		for(uint uIndex = 0; uIndex < uCount && uIndex < 32; uIndex++)
		{
			if(Disks[uIndex].uType == DISKTYPE_CD)
			{
				return Disks[uIndex].cLetter;
			}
		}
		return 0;
	}
	if(uDrive < BOOT_DRIVE_FIRST_DISK)
	{
		return 0;
	}

	//The number of the disk among the IDE disks that are there, and then its letter.
	ATAATTACHEDINFO ADI;
	ATADisks::GetADI(&ADI);
	uint uNumber = 0;
	ushort uBootChannel = 0xFFFF;
	ushort uBootDisk = 0;
	for(ushort uChannel = 0; uChannel < ADI.uChannels && uBootChannel == 0xFFFF; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < ADI.Channel[uChannel].uMaxDisks; uDisk++)
		{
			if(ADI.Channel[uChannel].Disk[uDisk].bPresent && uNumber++ == uDrive - BOOT_DRIVE_FIRST_DISK)
			{
				uBootChannel = uChannel;
				uBootDisk = uDisk;
				break;
			}
		}
	}
	ATADisks::DestroyADI(&ADI);

	char sPath[4] = "C:\\";
	for(char cLetter = 'C'; uBootChannel != 0xFFFF && cLetter <= 'Z'; cLetter++)
	{
		SYSSFSDISKINFO Info;
		sPath[0] = cLetter;
		if(cLetter != BOOT_DISK_LETTER && GetDisk(sPath, &Info) && Info.uChannel == uBootChannel && Info.uDisk == uBootDisk)
		{
			return Info.cIdentifier;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::GetFreeSpace(const char *sPath, ui64 *uBytes)
{
	return SysCall(SYS_SFS_GETFREE, (uintptr_t)sPath, (uintptr_t)uBytes) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::WriteBootCode(const char *sPath, const void *pCode, uint uBytes)
{
	return SysCall(SYS_SFS_WRITEBOOT, (uintptr_t)sPath, (uintptr_t)pCode, uBytes) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileSystem::LastError(void)
{
	return SysCall(SYS_SFS_GETERROR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::Rename(const char *sFrom, const char *sTo)
{
	return SysCall(SYS_FILE_RENAME, (uintptr_t)sFrom, (uintptr_t)sTo) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::SetFileTime(const char *sPath, const SYSFILETIME *pModified)
{
	return SysCall(SYS_FILE_SETTIME, (uintptr_t)sPath, (uintptr_t)pModified) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileSystem::ListDisks(SYSDISKINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_SFS_LISTDISKS, (uintptr_t)pOut, uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::ReadBlocks(const char *sPath, uint uBlock, uint uCount, void *pOut)
{
	return SysCall(SYS_SFS_READBLOCKS, (uintptr_t)sPath, uBlock, uCount, (uintptr_t)pOut) != 0;
}

uint FileSystem::GetChanges(const char *sPath)
{
	return SysCall(SYS_SFS_GETCHANGES, (uintptr_t)sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::Repair(const char *sPath, struct _tag_SFS_Repair *pRepair)
{
	return SysCall(SYS_SFS_REPAIR, (uintptr_t)sPath, (uintptr_t)pRepair) != 0;
}

bool FileSystem::MoveBlocks(const char *sPath, struct _tag_SFS_Move *pMove)
{
	return SysCall(SYS_SFS_MOVE, (uintptr_t)sPath, (uintptr_t)pMove) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::Sync(const char *sPath)
{
	return SysCall(SYS_SFS_SYNC, (uintptr_t)sPath) != 0;
}

void FileSystem::GetCache(SYSIOCACHEINFO *pOut)
{
	SysCall(SYS_SFS_GETCACHE, (uintptr_t)pOut);
}

bool FileSystem::SetCache(const SYSIOCACHESETTINGS *pSettings)
{
	return SysCall(SYS_SFS_SETCACHE, (uintptr_t)pSettings) != 0;
}

bool FileSystem::Recover(ushort uChannel, ushort uDisk, bool bWrite)
{
	return SysCall(SYS_SFS_RECOVER, uChannel, uDisk, bWrite) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *FileSystem::LastErrorText(void)
{
	return ErrorText(LastError());
}

const char *FileSystem::ErrorText(uint uError)
{
	switch(uError)
	{
		case SFSERROR_NONE:				return "No error";
		case SFSERROR_NO_DISK:			return "No formatted disk with that letter, use DiskMan to format one";
		case SFSERROR_NOT_FOUND:		return "File or directory not found";
		case SFSERROR_PATH_NOT_FOUND:	return "Path not found";
		case SFSERROR_INVALID_NAME:		return "Invalid name";
		case SFSERROR_EXISTS:			return "It already exists";
		case SFSERROR_IS_DIRECTORY:		return "That is a directory";
		case SFSERROR_NOT_DIRECTORY:	return "That is not a directory";
		case SFSERROR_NOT_EMPTY:		return "The directory is not empty";
		case SFSERROR_IN_USE:			return "It is in use";
		case SFSERROR_READ_ONLY:		return "It is read-only";
		case SFSERROR_DISK_FULL:		return "The disk is full";
		case SFSERROR_DISK_ERROR:		return "The disk could not be read or written";
		case SFSERROR_DAMAGED:			return "The file system on the disk is damaged";
		case SFSERROR_TOO_MANY_FILES:	return "Too many open files";
		case SFSERROR_INVALID_PARAMETER:return "Invalid parameter";
		case SFSERROR_NO_DISC:			return "There is no CD in the drive";
		case SFSERROR_NOT_SUPPORTED:	return "This kind of CD is not supported";
		case SFSERROR_NOT_SAME_DISK:	return "It can only be moved on the same disk";
		case SFSERROR_INTO_ITSELF:		return "A directory can not be moved or copied into itself";
		case SFSERROR_NO_MEMORY:		return "There is not enough memory";
		case SFSERROR_CANCELED:			return "It was stopped";
		case SFSERROR_CHANGED:			return "Another application has changed the disk";
		case SFSERROR_LOCKED:			return "Another application has locked that part of the file";
		case SFSERROR_TOO_MANY_LOCKS:	return "Too many locks on the file";
	}
	return "Unknown error";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::GetFileInfo(const char *sPath, SYSFILEINFO *pOut)
{
	return SysCall(SYS_FILE_GETINFO, (uintptr_t)sPath, (uintptr_t)pOut) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::DeleteFile(const char *sPath)
{
	return SysCall(SYS_FILE_DELETE, (uintptr_t)sPath) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::CreateDirectory(const char *sPath)
{
	return SysCall(SYS_DIR_CREATE, (uintptr_t)sPath) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::DeleteDirectory(const char *sPath)
{
	return SysCall(SYS_DIR_DELETE, (uintptr_t)sPath) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileSystem::ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_DIR_READ, (uintptr_t)sPath, (uintptr_t)uPosition, (uintptr_t)pOut, uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileSystem::MakeTemporary(const char *sPath, char *sOut)
{
	uint uDirectory = 0;
	for(uint uPos = 0; sPath[uPos]; uPos++)
	{
		if(sPath[uPos] == '\\')
		{
			uDirectory = uPos + 1;
		}
	}

	SYSFILEINFO Info;
	uint uNumber = GetTickCount();
	do {
		char sName[24];
		snprintf(sName, sizeof(sName), "NEW%u.TMP", uNumber++);
		if(uDirectory + strlen(sName) >= APPLICATION_MAX_PATH)
		{
			return false;
		}
		memcpy(sOut, sPath, uDirectory);
		strcpy(sOut + uDirectory, sName);
	} while(FileSystem::GetFileInfo(sOut, &Info));
	return true;
}

bool FileSystem::Replace(const char *sTemporary, const char *sPath)
{
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(sPath, &Info) && !FileSystem::DeleteFile(sPath))
	{
		return false;
	}
	return FileSystem::Rename(sTemporary, sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

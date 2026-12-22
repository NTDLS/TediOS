////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILESYSTEM_H_
#define _API_FILESYSTEM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Disks with a letter, and the files and directories on them by their path. To read or write a file, use File.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"
#include "ATADisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For the functions below that copy, move or delete. Set it to 0 with memset() first, everything is optional.
typedef struct _tag_File_Operation {
	//Called for every piece of a file that is copied, everything that is deleted, and every directory that is counted.
	//	Return false to stop. Can be NULL.
	bool (*OnProgress)(struct _tag_File_Operation *pOperation);
	void *pUserData;				//For OnProgress().
	ui64 uDone;						//The bytes that were copied. They are added, so one operation can count several calls.
	ui64 uTotal;					//Only CountTree() adds to it.

	//When it failed:
	uint uError;					//SFSERROR_*, SFSERROR_CANCELED when OnProgress() stopped it.
	const char *sFailed;			//What failed, like "Could not read". The path follows.
	char sPath[APPLICATION_MAX_PATH];	//Where it failed. For OnProgress(): what is copied or deleted now.
} FILEOPERATION;

struct _tag_SFS_Repair;
struct _tag_SFS_Move;

namespace FileSystem {
	bool GetDisk(const char *sPath, SYSSFSDISKINFO *pOut);
	bool FormatDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData);
	bool GetFreeSpace(const char *sPath, ui64 *uBytes);
	bool WriteBootCode(const char *sPath, const void *pCode, uint uBytes); //Makes the disk of the path start TediOS.
	uint LastError(void);			//SFSERROR_*, of this thread.
	const char *LastErrorText(void);
	const char *ErrorText(uint uError);	//For FILEOPERATION.uError.

	//Paths must be complete, like "C:\Folder\File.txt". See "Common/SysCall.H" for the modes and results.
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	bool DeleteFile(const char *sPath);
	bool CreateDirectory(const char *sPath);
	bool DeleteDirectory(const char *sPath);
	uint ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	bool Rename(const char *sFrom, const char *sTo);	//Also moves, but only on the same disk.
	bool SetFileTime(const char *sPath, const SYSFILETIME *pModified);	//When a file or directory was changed. The file must be closed.

	//These clean up after a failure, which changes LastError(): use a FILEOPERATION to know the reason.
	bool CopyFile(const char *sFrom, const char *sTo, FILEOPERATION *pOperation = NULL);	//Replaces sTo. Never leaves half a file.
	bool CopyTree(const char *sFrom, const char *sTo, FILEOPERATION *pOperation = NULL);	//Also directories, with everything in them. Adds to a directory that exists.
	bool CountTree(const char *sPath, FILEOPERATION *pOperation);	//Adds the bytes of all files to uTotal, for displaying the progress of a copy.
	bool DeleteTree(const char *sPath, FILEOPERATION *pOperation = NULL);					//Also directories, with everything in them.
	bool Move(const char *sFrom, const char *sTo, FILEOPERATION *pOperation = NULL);		//Also to another disk. Never replaces anything.

	//For saving a file without losing the old one when something goes wrong: write to a temporary file in the same directory, close
	//	it, and then give it the name.
	bool MakeTemporary(const char *sPath, char *sOut);	//A name next to sPath that does not exist. Room for APPLICATION_MAX_PATH. False if it is too long.
	bool Replace(const char *sTemporary, const char *sPath);	//Gives sTemporary the name sPath, instead of the file that has it.

	uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount);	//All disks with a letter, by letter.

	//Where TediOS started from. GetBootDrive() is the number that the BIOS gave the drive (BOOT_DRIVE_*), GetBootDisk() the drive letter of it:
	//	that of the CD for a CD, otherwise that of the formatted disk that has the number among the hard disks. 0 if there is none.
	uint GetBootDrive(void);
	char GetBootDisk(void);

	//For applications that check a disk, see "Common/SFSFormat.H". At most SFS_MAX_READ_BLOCKS, and room for blocks of 8 KB unless the
	//	size is known: it is in the superblock, at the start of block 0.
	bool ReadBlocks(const char *sPath, uint uBlock, uint uCount, void *pOut);
	uint GetChanges(const char *sPath);		//Another number than before: something was written to the disk.
	bool Repair(const char *sPath, struct _tag_SFS_Repair *pRepair);	//An SFSREPAIR. See SYS_SFS_REPAIR.
	bool MoveBlocks(const char *sPath, struct _tag_SFS_Move *pMove);	//An SFSMOVE. See SYS_SFS_MOVE.
	bool Recover(ushort uChannel, ushort uDisk, bool bWrite);			//Makes a damaged superblock again. See SYS_SFS_RECOVER.

	//The write cache of the kernel, see Documentation/Kernel/DiskCache.md.
	bool Sync(const char *sPath = NULL);	//Returns when what was written to the disk of sPath is on it. NULL: all disks.
	void GetCache(SYSIOCACHEINFO *pOut);
	bool SetCache(const SYSIOCACHESETTINGS *pSettings);	//Until the system restarts. Writes what the cache has first.
};


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

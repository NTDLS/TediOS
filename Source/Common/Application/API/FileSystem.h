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
	bool WriteBootCode(const char *sPath, const void *pCode, uint uBytes, bool bUefi); //Makes the disk of the path start TediOS, with a BIOS or with UEFI.
	uint LastError(void);			//SFSERROR_*, of this thread.
	const char *LastErrorText(void);
	const char *ErrorText(uint uError);	//For FILEOPERATION.uError.

	//Paths must be complete, like "C:\Folder\File.txt". See "Common/SysCall.H" for the modes and results.
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	void RealCase(char *sPath);		//Gives each name in the path the capitals that it has on the disk. What is not there stays as it is.
	//The next file of the directory of sPath by name (iStep 1), or the one before (-1), of those that pIsWanted accepts. After the last one
	//comes the first one. sPath itself does not have to be there. False if there is none. sOut has APPLICATION_MAX_PATH bytes.
	bool OtherFile(const char *sPath, bool (*pIsWanted)(const char *sName), int iStep, char *sOut);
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

	//Names with * for any characters, and ? for one: "*.txt". Capitals do not matter.
	bool HasPattern(const char *sPath);
	bool MatchesPattern(const char *sName, const char *sPattern);
	//The files and directories that match the last part of a complete path, by name: "C:\Folder\*.txt". Release them with free(). NULL if the
	//	directory can not be read. None is no error, then *pCount is 0.
	SYSFILEINFO *ListMatches(const char *sPath, uint *pCount);

	uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount);	//All disks with a letter, by letter.

	//The drive letter of the disk that TediOS started from, 0 if it is not known: that of the CD, or the disk that has the files that
	//	the boot loader loaded.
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

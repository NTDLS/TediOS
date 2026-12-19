////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILESYSTEM_H_
#define _API_FILESYSTEM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Disks with a letter, and the files and folders on them by their path. To read or write a file, use File.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"
#include "ATADisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace FileSystem {
	bool GetDisk(const char *sPath, SYSSFSDISKINFO *pOut);
	bool FormatDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData);
	bool GetFreeSpace(const char *sPath, uint *uBytes);
	bool WriteBootCode(const char *sPath, const void *pCode, uint uBytes); //Makes the disk of the path start TediOS.
	uint LastError(void);			//SFSERROR_*
	const char *LastErrorText(void);

	//Paths must be complete, like "C:\Folder\File.txt". See "Common/SysCall.H" for the modes and results.
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	bool DeleteFile(const char *sPath);
	bool CreateFolder(const char *sPath);
	bool DeleteFolder(const char *sPath);
	uint ReadFolder(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	bool Rename(const char *sFrom, const char *sTo);	//Also moves, but only on the same disk.
	bool SetFileTime(const char *sPath, const SYSFILETIME *pModified);	//When a file or folder was changed. The file must be closed.

	//For saving a file without losing the old one when something goes wrong: write to a temporary file in the same folder, close
	//	it, and then give it the name.
	bool MakeTemporary(const char *sPath, char *sOut);	//A name next to sPath that does not exist. Room for PROGRAM_MAX_PATH. False if it is too long.
	bool Replace(const char *sTemporary, const char *sPath);	//Gives sTemporary the name sPath, instead of the file that has it.

	uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount);	//All disks with a letter, by letter.
};


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

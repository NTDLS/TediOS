////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CDFILESYSTEM_H_
#define _CDFILESYSTEM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the files of the disc in the CD drive (ISO 9660). The disc can be replaced at any time.

    Only the standard names are supported, so long names from other systems are displayed as 8.3 names.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

#include "../Drivers/CDDrive.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_CD_Entry {	//A file or directory.
	uint uSector;				//The contents are always in one piece.
	SYSFILEINFO Info;
	uint uBytes;				//Also for directories.
} CDENTRY, *LPCDENTRY;

typedef struct _tag_CD_File_Handle {
	bool bUsed;
	uint uProcess;				//The process that opened it, see CurrentProcessId().
	uint uSector;
	uint uSize;				//Files on a CD have at most 4 GB.
	ui64 uPosition;
} CDFILEHANDLE, *LPCDFILEHANDLE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The functions are the same as those of SimpleFileSystem. Use FileManager to not have to care about the kind of disk.

class CDFileSystem {
public:
	uint LastError(void);

	uint OpenFile(const char *sPath, uint uMode);
	bool CloseFile(uint uHandle);
	uint ReadFile(uint uHandle, void *pOut, uint uBytes);
	bool SeekFile(uint uHandle, ui64 uPosition);
	ui64 GetFileSize(uint uHandle);
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	uint ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);

	void CloseAllFiles(uint uProcess); //That the process opened.

private:
	bool Fail(uint uError);
	bool Mount(void);
	bool LoadSector(uint uSector);
	bool ReadSectors(uint uSector, uint uCount, void *pOut);
	bool ParseEntry(const byte *pRecord, uint uMaxBytes, CDENTRY *pOut);
	bool ReadNextEntry(const CDENTRY *pDirectory, uint *uPosition, CDENTRY *pOut);
	bool FindPath(const char *sPath, CDENTRY *pOut);
	CDFILEHANDLE *GetHandle(uint uHandle);

	bool bMounted;
	CDENTRY Root;
	CDFILEHANDLE *Files;			//The open files. It grows, see GrowFileTable().
	uint uFileCount;				//Entries, also those that are not in use.
	uint uLastError;

	byte Sector[CD_SECTOR_SIZE];	//The last sector that was read in part.
	uint uLoadedSector;				//Which one, 0 if there is none.
};

extern CDFileSystem *CDFS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

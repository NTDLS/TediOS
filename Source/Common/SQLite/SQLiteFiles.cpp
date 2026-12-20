////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The VFS of SQLite for TediOS: how it opens, reads and writes files. SQLite calls sqlite3_os_init() once, which registers it.

    What TediOS does differently:
        - A file that is open for writing can not be opened again, also not for reading. So only one connection, of one process, can
            use a database at a time: the others get SQLITE_BUSY when they open it. Because of that, the locks of SQLite need
            to do nothing.
        - Everything that is written is on the disk when the call returns, so xSync() has nothing to do.
        - Files can not be larger than 4 GB, and a position can not be past their end: writing there first fills the gap with zeros.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SQLITE_TEDIOS_VFS	"tedios"
#define FILE_LIMIT			0xFFFFFFFFull
#define ZERO_CHUNK			4096
#define UNIX_EPOCH_JULIAN_MS	210866760000000ll	//1970-01-01 as a Julian day, in milliseconds.

typedef struct _tag_Tedios_File {
	sqlite3_file Base;		//Must be first: SQLite only knows this part.
	uint uHandle;
	uint uSize;
	char *sDeleteOnClose;	//The path, for SQLITE_OPEN_DELETEONCLOSE. From sqlite3_malloc().
} TEDIOSFILE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The error of SQLite for what the file system said, or uDefault.
static int ErrorOf(int iDefault)
{
	switch(FileSystem::LastError())
	{
		case SFSERROR_DISK_FULL:	return SQLITE_FULL;
		case SFSERROR_IN_USE:		return SQLITE_BUSY;
		case SFSERROR_READ_ONLY:	return SQLITE_READONLY;
		default:					return iDefault;
	}
}

static int Close(sqlite3_file *pBase)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	if(pFile->uHandle)
	{
		SysCall(SYS_FILE_CLOSE, pFile->uHandle);
		pFile->uHandle = 0;
	}
	if(pFile->sDeleteOnClose)
	{
		FileSystem::DeleteFile(pFile->sDeleteOnClose);
		sqlite3_free(pFile->sDeleteOnClose);
		pFile->sDeleteOnClose = NULL;
	}
	return SQLITE_OK;
}

//Past the end, SQLite expects zeros and SQLITE_IOERR_SHORT_READ.
static int Read(sqlite3_file *pBase, void *pOut, int iBytes, sqlite3_int64 iOffset)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	uint uRead = 0;
	if(iOffset < pFile->uSize)
	{
		if(!SysCall(SYS_FILE_SEEK, pFile->uHandle, (uint)iOffset))
		{
			return SQLITE_IOERR_READ;
		}
		uRead = (uint)SysCall(SYS_FILE_READ, pFile->uHandle, (uintptr_t)pOut, (uint)iBytes);
		if(uRead == FILE_ERROR)
		{
			return SQLITE_IOERR_READ;
		}
	}
	if(uRead < (uint)iBytes)
	{
		memset((byte *)pOut + uRead, 0, iBytes - uRead);
		return SQLITE_IOERR_SHORT_READ;
	}
	return SQLITE_OK;
}

//Writes at the current position, and makes the file larger when that is needed.
static int WriteHere(TEDIOSFILE *pFile, uint uPosition, const void *pIn, uint uBytes)
{
	if((uint)SysCall(SYS_FILE_WRITE, pFile->uHandle, (uintptr_t)pIn, uBytes) != uBytes)
	{
		return ErrorOf(SQLITE_IOERR_WRITE);
	}
	if(uPosition + uBytes > pFile->uSize)
	{
		pFile->uSize = uPosition + uBytes;
	}
	return SQLITE_OK;
}

//Fills the file with zeros up to uSize. A file system position can not be past the end.
static int Extend(TEDIOSFILE *pFile, uint uSize)
{
	static const byte Zeros[ZERO_CHUNK] = { 0 };
	if(uSize <= pFile->uSize)
	{
		return SQLITE_OK;
	}
	if(!SysCall(SYS_FILE_SEEK, pFile->uHandle, pFile->uSize))
	{
		return SQLITE_IOERR_WRITE;
	}
	while(pFile->uSize < uSize)
	{
		const uint uPart = (uSize - pFile->uSize < ZERO_CHUNK) ? uSize - pFile->uSize : ZERO_CHUNK;
		const int iResult = WriteHere(pFile, pFile->uSize, Zeros, uPart);
		if(iResult != SQLITE_OK)
		{
			return iResult;
		}
	}
	return SQLITE_OK;
}

static int Write(sqlite3_file *pBase, const void *pIn, int iBytes, sqlite3_int64 iOffset)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	if((sqlite3_uint64)iOffset + (sqlite3_uint64)iBytes > FILE_LIMIT)
	{
		return SQLITE_FULL;
	}
	int iResult = Extend(pFile, (uint)iOffset);
	if(iResult == SQLITE_OK)
	{
		iResult = SysCall(SYS_FILE_SEEK, pFile->uHandle, (uint)iOffset) ? WriteHere(pFile, (uint)iOffset, pIn, (uint)iBytes) : SQLITE_IOERR_WRITE;
	}
	return iResult;
}

static int Truncate(sqlite3_file *pBase, sqlite3_int64 iSize)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	if((sqlite3_uint64)iSize > FILE_LIMIT)
	{
		return SQLITE_FULL;
	}
	if((uint)iSize >= pFile->uSize)
	{
		return Extend(pFile, (uint)iSize);
	}
	if(!SysCall(SYS_FILE_SETSIZE, pFile->uHandle, (uint)iSize))
	{
		return SQLITE_IOERR_TRUNCATE;
	}
	pFile->uSize = (uint)iSize;
	return SQLITE_OK;
}

//Everything is on the disk already.
static int Sync(sqlite3_file *, int)
{
	return SQLITE_OK;
}

static int FileSize(sqlite3_file *pBase, sqlite3_int64 *pSize)
{
	*pSize = ((TEDIOSFILE *)pBase)->uSize;
	return SQLITE_OK;
}

//Only one connection can have the file open, see the top of this file.
static int Lock(sqlite3_file *, int)
{
	return SQLITE_OK;
}

static int CheckReservedLock(sqlite3_file *, int *pResult)
{
	*pResult = 0;
	return SQLITE_OK;
}

static int FileControl(sqlite3_file *, int, void *)
{
	return SQLITE_NOTFOUND;
}

static int SectorSize(sqlite3_file *)
{
	return 512;
}

static int DeviceCharacteristics(sqlite3_file *)
{
	return 0;
}

static const sqlite3_io_methods gFileMethods = {
	1, Close, Read, Write, Truncate, Sync, FileSize, Lock, Lock, CheckReservedLock, FileControl, SectorSize, DeviceCharacteristics,
	NULL, NULL, NULL, NULL, NULL, NULL
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//zName is a complete path, from FullPathname(). Without a name, SQLite wants a temporary file: SQLITE_TEMP_STORE keeps those in memory.
static int Open(sqlite3_vfs *, const char *zName, sqlite3_file *pBase, int iFlags, int *pOutFlags)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	memset(pFile, 0, sizeof(TEDIOSFILE));
	if(!zName)
	{
		return SQLITE_CANTOPEN;
	}

	SYSFILEINFO Info;
	const bool bExists = FileSystem::GetFileInfo(zName, &Info);
	if(bExists && (iFlags & SQLITE_OPEN_EXCLUSIVE))
	{
		return SQLITE_CANTOPEN;
	}
	if(bExists && (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return SQLITE_CANTOPEN_ISDIR;
	}

	uint uMode = FILE_READ;
	if(iFlags & SQLITE_OPEN_READWRITE)
	{
		uMode |= FILE_WRITE | ((iFlags & SQLITE_OPEN_CREATE) ? FILE_CREATE : 0);
	}
	pFile->uHandle = (uint)SysCall(SYS_FILE_OPEN, (uintptr_t)zName, uMode);
	if(!pFile->uHandle)
	{
		return ErrorOf(SQLITE_CANTOPEN);
	}

	pFile->uSize = bExists ? Info.uSize : 0;
	pFile->Base.pMethods = &gFileMethods;
	if(iFlags & SQLITE_OPEN_DELETEONCLOSE)
	{
		pFile->sDeleteOnClose = sqlite3_mprintf("%s", zName);
	}
	if(pOutFlags)
	{
		*pOutFlags = iFlags;
	}
	return SQLITE_OK;
}

static int Delete(sqlite3_vfs *, const char *zName, int)
{
	if(FileSystem::DeleteFile(zName))
	{
		return SQLITE_OK;
	}
	return (FileSystem::LastError() == SFSERROR_NOT_FOUND) ? SQLITE_IOERR_DELETE_NOENT : SQLITE_IOERR_DELETE;
}

static int Access(sqlite3_vfs *, const char *zName, int iFlags, int *pResult)
{
	SYSFILEINFO Info;
	*pResult = FileSystem::GetFileInfo(zName, &Info);
	if(*pResult && iFlags == SQLITE_ACCESS_READWRITE)
	{
		*pResult = !(Info.uAttributes & FILEATTRIB_READONLY);
	}
	return SQLITE_OK;
}

//Relative to the current directory, like everywhere in TediOS.
static int FullPathname(sqlite3_vfs *, const char *zName, int iMaxSize, char *zOut)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FullPath(zName, sPath) || (int)strlen(sPath) >= iMaxSize)
	{
		return SQLITE_CANTOPEN;
	}
	strcpy(zOut, sPath);
	return SQLITE_OK;
}

static int Randomness(sqlite3_vfs *, int iBytes, char *zOut)
{
	GetRandomBytes(zOut, (uint)iBytes);
	return iBytes;
}

static int SleepFor(sqlite3_vfs *, int iMicroseconds)
{
	Sleep((uint)((iMicroseconds + 999) / 1000));
	return iMicroseconds;
}

//time() of the C runtime gives UTC with the time zone of Preferences.yaml.
extern "C" long long CRuntimeTime(long long *pOut) asm("time");

static int CurrentTimeInt64(sqlite3_vfs *, sqlite3_int64 *pOut)
{
	*pOut = UNIX_EPOCH_JULIAN_MS + CRuntimeTime(NULL) * 1000;
	return SQLITE_OK;
}

static int CurrentTime(sqlite3_vfs *pVfs, double *pOut)
{
	sqlite3_int64 iTime;
	CurrentTimeInt64(pVfs, &iTime);
	*pOut = iTime / 86400000.0;
	return SQLITE_OK;
}

static int GetLastError(sqlite3_vfs *, int, char *)
{
	return 0;
}

static sqlite3_vfs gVfs = {
	2, sizeof(TEDIOSFILE), APPLICATION_MAX_PATH, NULL, SQLITE_TEDIOS_VFS, NULL,
	Open, Delete, Access, FullPathname, NULL, NULL, NULL, NULL, Randomness, SleepFor, CurrentTime, GetLastError, CurrentTimeInt64,
	NULL, NULL, NULL
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int sqlite3_os_init(void)
{
	return sqlite3_vfs_register(&gVfs, 1);
}

extern "C" int sqlite3_os_end(void)
{
	return SQLITE_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The VFS of SQLite for TediOS: how it opens, reads, writes and locks files. SQLite calls sqlite3_os_init() once, which registers it.

    Every file is opened with FILE_SHARED, so that several connections, also of other processes, can have a database. They agree who
        reads and who writes with the locks of SYS_FILE_LOCK, on the same bytes that SQLite uses on Unix, past the end of a database
        of 1 GB (PENDING_BYTE): see Lock(). A connection that does not get a lock gets SQLITE_BUSY, and sqlite3_busy_timeout()
        makes it wait.

    What else TediOS does differently:
        - Everything that is written is on the disk when the call returns, so xSync() has nothing to do.
        - A file that is open can not be deleted. Another connection opens the journal for a moment to see if it is needed, so
            Delete() tries again for a while.
        - Files can not be larger than 4 GB, and a position can not be past their end: writing there first fills the gap with zeros.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Application/API.h"
#include "sqlite3.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SQLITE_TEDIOS_VFS		"tedios"
#define FILE_LIMIT				0xFFFFFFFFull
#define ZERO_CHUNK				4096
#define UNIX_EPOCH_JULIAN_MS	210866760000000ll	//1970-01-01 as a Julian day, in milliseconds.
#define DELETE_TRIES			10			//With 10 ms more to wait each time: half a second in all.

//The bytes that SQLite locks, as in os_unix.c. Nothing is ever written there: SQLite leaves that page out of a database.
#define PENDING_BYTE			0x40000000u	//A connection waits to write: no new readers.
#define RESERVED_BYTE			(PENDING_BYTE + 1)	//A connection will write: no other one can start to.
#define SHARED_FIRST			(PENDING_BYTE + 2)	//Readers have a shared lock on these, the writer an exclusive one.
#define SHARED_SIZE				510

typedef struct _tag_Tedios_File {
	sqlite3_file Base;		//Must be first: SQLite only knows this part.
	uint uHandle;
	int iLock;				//SQLITE_LOCK_NONE, SHARED, RESERVED, PENDING or EXCLUSIVE.
	char *sDeleteOnClose;	//The path, for SQLITE_OPEN_DELETEONCLOSE. From sqlite3_malloc().
} TEDIOSFILE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The error of SQLite for what the file system said, or iDefault.
static int ErrorOf(int iDefault)
{
	switch(FileSystem::LastError())
	{
		case SFSERROR_DISK_FULL:	return SQLITE_FULL;
		case SFSERROR_IN_USE:		return SQLITE_BUSY;
		case SFSERROR_LOCKED:		return SQLITE_BUSY;
		case SFSERROR_READ_ONLY:	return SQLITE_READONLY;
		default:					return iDefault;
	}
}

static bool LockBytes(TEDIOSFILE *pFile, uint uStart, uint uLength, uint uMode)
{
	return SysCall(SYS_FILE_LOCK, pFile->uHandle, uStart, uLength, uMode) != 0;
}

//Now: another connection can have changed it.
static uint SizeOf(TEDIOSFILE *pFile)
{
	return (uint)SysCall(SYS_FILE_GETSIZE, pFile->uHandle);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


static int Close(sqlite3_file *pBase)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	if(pFile->uHandle)
	{
		SysCall(SYS_FILE_CLOSE, pFile->uHandle); //Also its locks.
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
	if((sqlite3_uint64)iOffset < FILE_LIMIT && SysCall(SYS_FILE_SEEK, pFile->uHandle, (uint)iOffset))
	{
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

//Writes at the current position.
static int WriteHere(TEDIOSFILE *pFile, const void *pIn, uint uBytes)
{
	if((uint)SysCall(SYS_FILE_WRITE, pFile->uHandle, (uintptr_t)pIn, uBytes) != uBytes)
	{
		return ErrorOf(SQLITE_IOERR_WRITE);
	}
	return SQLITE_OK;
}

//Fills the file with zeros up to uSize. A position can not be past the end of a file.
static int Extend(TEDIOSFILE *pFile, uint uSize)
{
	static const byte Zeros[ZERO_CHUNK] = { 0 };
	uint uNow = SizeOf(pFile);
	if(uNow == FILE_ERROR)
	{
		return SQLITE_IOERR_FSTAT;
	}
	if(uSize <= uNow)
	{
		return SQLITE_OK;
	}
	if(!SysCall(SYS_FILE_SEEK, pFile->uHandle, uNow))
	{
		return SQLITE_IOERR_WRITE;
	}
	while(uNow < uSize)
	{
		const uint uPart = (uSize - uNow < ZERO_CHUNK) ? uSize - uNow : ZERO_CHUNK;
		const int iResult = WriteHere(pFile, Zeros, uPart);
		if(iResult != SQLITE_OK)
		{
			return iResult;
		}
		uNow += uPart;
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
		iResult = SysCall(SYS_FILE_SEEK, pFile->uHandle, (uint)iOffset) ? WriteHere(pFile, pIn, (uint)iBytes) : SQLITE_IOERR_WRITE;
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
	const uint uNow = SizeOf(pFile);
	if(uNow == FILE_ERROR)
	{
		return SQLITE_IOERR_FSTAT;
	}
	if((uint)iSize >= uNow)
	{
		return Extend(pFile, (uint)iSize);
	}
	return SysCall(SYS_FILE_SETSIZE, pFile->uHandle, (uint)iSize) ? SQLITE_OK : SQLITE_IOERR_TRUNCATE;
}

//Everything is on the disk already.
static int Sync(sqlite3_file *, int)
{
	return SQLITE_OK;
}

static int FileSize(sqlite3_file *pBase, sqlite3_int64 *pSize)
{
	const uint uSize = SizeOf((TEDIOSFILE *)pBase);
	*pSize = (uSize == FILE_ERROR) ? 0 : uSize;
	return (uSize == FILE_ERROR) ? SQLITE_IOERR_FSTAT : SQLITE_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The steps of os_unix.c, see "File Locking" on sqlite.org:
//	SHARED:		a shared lock on SHARED_FIRST, which only works when nobody has PENDING_BYTE. That is checked with a shared lock on it
//				for a moment, so that two readers do not keep each other out.
//	RESERVED:	an exclusive lock on RESERVED_BYTE. The others can still read.
//	EXCLUSIVE:	first an exclusive lock on PENDING_BYTE, so that no new readers come (that is PENDING), then an exclusive lock on
//				SHARED_FIRST, when the last reader is gone. Until then this is SQLITE_BUSY, and the connection stays PENDING.
static int Lock(sqlite3_file *pBase, int iLock)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	if(pFile->iLock >= iLock)
	{
		return SQLITE_OK;
	}

	if(iLock == SQLITE_LOCK_SHARED)
	{
		if(!LockBytes(pFile, PENDING_BYTE, 1, FILE_LOCK_SHARED))
		{
			return ErrorOf(SQLITE_IOERR_LOCK);
		}
		const bool bShared = LockBytes(pFile, SHARED_FIRST, SHARED_SIZE, FILE_LOCK_SHARED);
		const int iResult = bShared ? SQLITE_OK : ErrorOf(SQLITE_IOERR_LOCK);
		LockBytes(pFile, PENDING_BYTE, 1, FILE_LOCK_NONE);
		if(bShared)
		{
			pFile->iLock = SQLITE_LOCK_SHARED;
		}
		return iResult;
	}

	if(iLock == SQLITE_LOCK_RESERVED)
	{
		if(!LockBytes(pFile, RESERVED_BYTE, 1, FILE_LOCK_EXCLUSIVE))
		{
			return ErrorOf(SQLITE_IOERR_LOCK);
		}
		pFile->iLock = SQLITE_LOCK_RESERVED;
		return SQLITE_OK;
	}

	//EXCLUSIVE, also from SHARED for undoing what a journal says.
	if(pFile->iLock < SQLITE_LOCK_PENDING)
	{
		if(!LockBytes(pFile, PENDING_BYTE, 1, FILE_LOCK_EXCLUSIVE))
		{
			return ErrorOf(SQLITE_IOERR_LOCK);
		}
		pFile->iLock = SQLITE_LOCK_PENDING;
	}
	if(!LockBytes(pFile, SHARED_FIRST, SHARED_SIZE, FILE_LOCK_EXCLUSIVE))
	{
		return ErrorOf(SQLITE_IOERR_LOCK);
	}
	pFile->iLock = SQLITE_LOCK_EXCLUSIVE;
	return SQLITE_OK;
}

//To SHARED or NONE.
static int Unlock(sqlite3_file *pBase, int iLock)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	if(pFile->iLock <= iLock)
	{
		return SQLITE_OK;
	}
	if(iLock == SQLITE_LOCK_SHARED)
	{
		if(pFile->iLock == SQLITE_LOCK_EXCLUSIVE && !LockBytes(pFile, SHARED_FIRST, SHARED_SIZE, FILE_LOCK_SHARED))
		{
			return SQLITE_IOERR_RDLOCK;
		}
		LockBytes(pFile, PENDING_BYTE, 2, FILE_LOCK_NONE); //PENDING_BYTE and RESERVED_BYTE.
	}
	else{
		LockBytes(pFile, PENDING_BYTE, SHARED_FIRST + SHARED_SIZE - PENDING_BYTE, FILE_LOCK_NONE);
	}
	pFile->iLock = iLock;
	return SQLITE_OK;
}

//Does a connection have RESERVED or more? A shared lock on RESERVED_BYTE only works when none does.
static int CheckReservedLock(sqlite3_file *pBase, int *pResult)
{
	TEDIOSFILE *pFile = (TEDIOSFILE *)pBase;
	*pResult = 1;
	if(pFile->iLock < SQLITE_LOCK_RESERVED && LockBytes(pFile, RESERVED_BYTE, 1, FILE_LOCK_SHARED))
	{
		LockBytes(pFile, RESERVED_BYTE, 1, FILE_LOCK_NONE);
		*pResult = 0;
	}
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
	1, Close, Read, Write, Truncate, Sync, FileSize, Lock, Unlock, CheckReservedLock, FileControl, SectorSize, DeviceCharacteristics,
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

	uint uMode = FILE_READ | FILE_SHARED;
	if(iFlags & SQLITE_OPEN_READWRITE)
	{
		uMode |= FILE_WRITE | ((iFlags & SQLITE_OPEN_CREATE) ? FILE_CREATE : 0);
	}
	pFile->uHandle = (uint)SysCall(SYS_FILE_OPEN, (uintptr_t)zName, uMode);
	if(!pFile->uHandle)
	{
		return ErrorOf(SQLITE_CANTOPEN);
	}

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

//Another connection may have the file open for a moment, see the top of this file.
static int Delete(sqlite3_vfs *, const char *zName, int)
{
	for(uint uTry = 1; ; uTry++)
	{
		if(FileSystem::DeleteFile(zName))
		{
			return SQLITE_OK;
		}
		if(FileSystem::LastError() == SFSERROR_NOT_FOUND)
		{
			return SQLITE_IOERR_DELETE_NOENT;
		}
		if(FileSystem::LastError() != SFSERROR_IN_USE || uTry == DELETE_TRIES)
		{
			return SQLITE_IOERR_DELETE;
		}
		Sleep(uTry * 10);
	}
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

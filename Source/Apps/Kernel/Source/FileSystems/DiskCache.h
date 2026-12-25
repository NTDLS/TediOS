////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISKCACHE_H_
#define _DISKCACHE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The cache of the disks, for what is read and what is written. Each write to a disk is a command that takes about as long for 512 bytes as for 64 KB, so
        SimpleFileSystem puts what it writes here, in pieces of IOCACHE_PIECE bytes, and the cache writes them later, many at once:
        - Flush() for SYS_FILE_SYNC and SYS_SFS_SYNC, which SQLite calls when a transaction must be on the disk.
        - When a piece waited SYSIOCACHESETTINGS.uFlushAfter, from the thread of this cache.
        - When the cache is full of pieces that the disk does not have yet.
        - Before TediOS turns off or restarts, and before a disk is changed directly.
    It writes in the order in which the pieces were first changed, so the blocks of a file go before the map and the directory
        entry that point to them, as SimpleFileSystem writes them. Pieces next to each other on the disk go in one command.

    Reads come from the cache when it has all of them, otherwise from the disk, with what the cache has put over it. Then the cache keeps them:
        a compiler reads the same headers for each file. Large reads and writes, of IOCACHE_DIRECT_BYTES or more, go to the disk at once: they are
        fast already, and would push out everything else.
    When it is full, the pieces that were used the longest ago go. Its memory grows as it is needed, up to the size in the settings.

    Like the rest of the file system, only one thread at a time may use it: the one with gStorageLock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IOCACHE_SECTORS			(IOCACHE_PIECE / SECTOR_SIZE)	//8: a byte has a bit for each sector of a piece.
#define IOCACHE_DIRECT_BYTES	(256 * 1024)
#define IOCACHE_RUN_SECTORS		256		//Written at once at most, when pieces are next to each other.
#define IOCACHE_GROW_PIECES		256		//Gets memory for so many at once: 1 MB.
#define IOCACHE_AUTO_PART		16		//1/16 of the memory, when the settings have no size.
#define IOCACHE_AUTO_MIN		16		//MB, at least, and at most IOCACHE_AUTO_MAX.
#define IOCACHE_AUTO_MAX		512
#define IOCACHE_DEFAULT_FLUSH	2000	//Milliseconds.

struct _tag_Enum_Disk;

//Writes sectors to the disk itself, see SimpleFileSystem::DeviceWrite().
typedef bool (*CACHEWRITER)(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount, const void *pIn);

typedef struct _tag_Cache_Piece {
	struct _tag_Enum_Disk *pDisk;	//NULL if it is free.
	uint uPiece;				//Sector / IOCACHE_SECTORS.
	byte uValid;				//A bit for each sector that it has.
	byte uDirty;				//A bit for each sector that the disk does not have yet.
	uint uSequence;				//When it was changed first since it was written, for the order of writing.
	uint uChangedAt;			//GetTickCount() then.
	uint uLastUsed;
	struct _tag_Cache_Piece *pNext;	//In the same bucket, or the next free one.
	byte *pData;				//IOCACHE_PIECE bytes. NULL for the pieces after uReady.
} CACHEPIECE;

class DiskCache {
public:
	void Initialize(CACHEWRITER Writer); //Off, until Start().
	const bool Start(BootStatusMsg bootStatusMsg); //Reads System\IOCache.yaml, see IOCacheSettings.h. The error in it, or "".
	bool Configure(const SYSIOCACHESETTINGS *pSettings); //Writes what it has first. False if there is no memory: then it is off.
	void GetInfo(SYSIOCACHEINFO *pOut);
	bool HasChanges(void);
	bool IsCached(struct _tag_Enum_Disk *pDisk); //Whether writes to that disk go to the cache.

	bool Write(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount, const void *pIn); //False if it had to write and that failed.
	void Written(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount, const void *pIn); //It went to the disk itself. NULL: zeros.
	bool ReadAll(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount, void *pOut); //False if it does not have all of it.
	void Keep(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount, const void *pIn); //What was just read, after ReadOver().
	void ReadOver(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount, void *pOut); //Puts what it has over what the disk had.

	bool Flush(struct _tag_Enum_Disk *pDisk, uint uOlderThan = 0); //NULL for all disks. uOlderThan: only what waited that long.
	void Forget(struct _tag_Enum_Disk *pDisk); //Throws away what it has of the disk, also what was not written.

private:
	CACHEPIECE *Find(struct _tag_Enum_Disk *pDisk, uint uPiece);
	CACHEPIECE *Take(struct _tag_Enum_Disk *pDisk, uint uPiece); //Found, or a free one. NULL if it could not make room.
	void Release(CACHEPIECE *pPiece);
	bool Grow(void);
	uint ReleaseUnused(uint uKeepUses);
	uint Bucket(struct _tag_Enum_Disk *pDisk, uint uPiece);
	bool WriteRun(struct _tag_Enum_Disk *pDisk, uint uSector, uint uCount);
	void Free(void);

	CACHEWRITER Writer;
	SYSIOCACHESETTINGS Settings;
	CACHEPIECE *pPieces;		//uPieces of them.
	CACHEPIECE **pBuckets;		//uBuckets, a power of 2.
	CACHEPIECE *pFree;			//The first free one.
	CACHEPIECE **pOrder;		//For Flush(): the changed pieces, sorted.
	byte *pRun;					//IOCACHE_RUN_SECTORS, for writing pieces that are next to each other at once.
	uint uPieces;				//When it has all its memory.
	uint uReady;				//Those that have memory.
	uint uBuckets;
	uint uUsed;
	uint uChanged;
	uint uSequence;
	uint uUses;
	ui64 uWritten;
	ui64 uFlushed;
	ui64 uReadFromCache;
	uint uFlushes;
	uint uErrors;
};

extern DiskCache *IOCache;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SIMPLEFILESYSTEM_H
#define _SIMPLEFILESYSTEM_H
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Simple File System, the file system of TediOS. See "Documentation/Kernel/SFS-Format.md" for the layout of the disk.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../../../../Common/SFSFormat.H"
#include "../../Source/Core/Startup.h"

#include "../Core/BootInfo.h"

#include "../Drivers/ATADisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFS_MAX_SECTORS			0xFFFFFFFFu	//2 TB: sector numbers have 32 bits.
#define SFS_CHAIN_STEP			32			//FILEHANDLE.pChain knows every 32nd block of a file.
#define SFS_MAX_DISKS			8				//Not including the boot disk.
#define SFS_BOOT_CHANNEL		0xFFFF			//The boot disk is not connected to a controller.

#define SFS_NO_CHANNEL			0xFFFD			//SFSENUMDISK.uChannel of a disk that was taken out. The next one takes its place.

#define SFS_NO_BLOCK			0xFFFFFFFFu	//Nothing is cached.
#define SFS_KNOWN_NAMES			4096		//See SFSKNOWNNAME, a power of 2.
#define SFS_CACHE_BLOCKS		32			//Blocks of directories and of the map that stay in memory, at most 256 KB.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Enum_Disk {
	unsigned char cIdentifier;	//Drive letter, 0 if the disk is not formatted.
	ushort uChannel;
	ushort uDisk;
	uint uSectors;
	byte *pMemory;				//The contents of the boot disk, NULL for real disks.
	bool bReadOnly;
	bool bRemovable;			//It can be pulled out at any time, so the write cache has nothing of it.
	SUPERBLOCK SB;

	uint *pMap;					//One block of the block map.
	uint uMapBlock;				//Which one, or SFS_NO_BLOCK.
	uint uNextFree;				//Where to start searching for a free block.
	uint uFreeBlocks;
	bool bFreeBlocksKnown;		//Counting them is slow on a large disk, so it is only done when needed.
	uint uChanges;				//Goes up with everything that is written, see SYS_SFS_GETCHANGES.
} SFSENUMDISK, *LPSFSENUMDISK;

//A block that was read before, so that looking for a file does not need the disk each time.
typedef struct _tag_Cached_Block {
	SFSENUMDISK *pDisk;			//NULL if there is nothing in it.
	uint uBlock;
	uint uLastUsed;				//The one with the lowest is replaced.
	byte *pData;				//SFS_MAX_BLOCK_SIZE, NULL until it is used.
} SFSCACHEDBLOCK, *LPSFSCACHEDBLOCK;

typedef struct _tag_Entry_Location {
	uint uBlock;	//Block of the directory that contains the entry.
	uint uIndex;	//Index of the entry in that block.
} SFSLOCATION, *LPSFSLOCATION;

//Where a name was found, or that it is not there, so that FindEntry() does not have to go through the directory each time. A compiler looks for each
//	header in several directories, and most of them do not have it.
typedef struct _tag_Known_Name {
	SFSENUMDISK *pDisk;			//NULL if there is nothing in it.
	uint uDirectory;			//Its first block.
	SFSLOCATION Location;		//uBlock is 0 if the directory does not have the name.
	char sName[FILE_MAX_NAME];
} SFSKNOWNNAME;

typedef struct _tag_File_Lock {
	ui64 uStart;
	ui64 uLength;				//0 if this one is not used.
	uint uMode;					//FILE_LOCK_SHARED or FILE_LOCK_EXCLUSIVE.
} FILELOCK, *LPFILELOCK;

typedef struct _tag_File_Handle {
	SFSENUMDISK *pDisk;			//NULL if the handle is not in use.
	uint uProcess;				//The process that opened it, see CurrentProcessId().
	uint uMode;
	SFSLOCATION Location;		//The directory entry of the file.
	uint uFirstBlock;
	ui64 uSize;
	ui64 uPosition;
	uint uCurrentBlock;			//The last used block, so that it does not have to be found from the start every time.
	uint uCurrentIndex;			//Its position in the file, SFS_NO_BLOCK if there is none.
	FILELOCK Locks[FILE_MAX_LOCKS];	//See SYS_FILE_LOCK. They go when the handle is not used anymore.
	uint *pChain;				//Block SFS_CHAIN_STEP * i of the file in pChain[i], so that FindFileBlock() never has to follow
								//	the map for long. Filled as it follows the map. NULL until then, freed with the handle.
	uint uChainCount;			//How many of them are known.
	uint uChainSize;			//How many fit in pChain.
} FILEHANDLE, *LPFILEHANDLE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SimpleFileSystem {

public:
	bool Initialize(BootStatusMsg bootStatusMsg);
	bool CreateBootDisk(BootStatusMsg bootStatusMsg, const BOOTINFO *pBoot);
	char BootDisk(void) { return this->cBootDisk; }	//The drive letter that TediOS started from, 0 if not known, see SYS_SYSTEM_GETBOOTDISK.
	bool WriteBootCode(const char *sPath, const byte *pCode, uint uBytes);
	bool WriteEfiPartition(const char *sPath, const byte *pPartition, uint uBytes);

	//Formats a disk in small steps, so the caller can display progress.
	//	Call with uStep from 0 to (*uTotalSteps - 1).
	bool FormatStep(ushort uChannel, ushort uDisk, uint uStep, uint *uTotalSteps);

	//Call SyncDisk() before changing a disk directly, and DiskChanged() after it: that closes its files and reads its superblock again.
	bool SyncDisk(ushort uChannel, ushort uDisk);
	void DiskChanged(ushort uChannel, ushort uDisk);

	//The write cache, see DiskCache.h: SYS_SFS_SYNC, SYS_FILE_SYNC and SYS_SFS_SETCACHE.
	bool Sync(const char *sPath);
	bool SyncFile(uint uHandle);
	bool SetCache(const SYSIOCACHESETTINGS *pSettings);

	//While TediOS runs, for USB disks and those of Hyper-V. With gStorageLock.
	void AttachDisk(ushort uChannel, ushort uDisk, uint uSectors);
	void DetachDisk(ushort uChannel, ushort uDisk);

	SFSENUMDISK *GetDisk(ushort uChannel, ushort uDisk);
	SFSENUMDISK *GetDisk(const char *sPath); //Returns NULL if the disk is not formatted.
	bool GetFreeSpace(const char *sPath, ui64 *uBytes);
	bool ReadBlocks(SFSENUMDISK *pDisk, uint uBlock, uint uCount, void *pOut); //Also those that are not part of a file.

	//For applications that repair a disk, see SYS_SFS_REPAIR and SYS_SFS_RECOVER. In DiskRepair.cpp.
	bool Repair(SFSENUMDISK *pDisk, SFSREPAIR *pRepair);
	bool Recover(ushort uChannel, ushort uDisk, bool bWrite);
	bool MoveBlocks(SFSENUMDISK *pDisk, SFSMOVE *pMove); //For Defrag, see SYS_SFS_MOVE.

	uint LastError(void);

	//These match the SYS_FILE_* and SYS_DIR_* system calls in "Common/SysCall.H".
	uint OpenFile(const char *sPath, uint uMode);
	bool CloseFile(uint uHandle);
	uint ReadFile(uint uHandle, void *pOut, uint uBytes);
	uint WriteFile(uint uHandle, const void *pIn, uint uBytes);
	bool SeekFile(uint uHandle, ui64 uPosition);
	bool SetFileSize(uint uHandle, ui64 uSize);
	ui64 GetFileSize(uint uHandle);
	bool LockFile(uint uHandle, ui64 uStart, ui64 uLength, uint uMode);
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	bool DeleteFile(const char *sPath);
	bool CreateDirectory(const char *sPath);
	bool DeleteDirectory(const char *sPath);
	uint ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	bool Rename(const char *sFrom, const char *sTo);
	bool SetFileTime(const char *sPath, const SYSFILETIME *pModified);
	uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount);

	//Each process can only use its own files. 0 is the kernel.
	void CloseAllFiles(uint uProcess); //That the process opened.

private:
	bool Fail(uint uError);

	//Disks:
	void AddDisk(ushort uChannel, ushort uDisk, uint uSectors, char *sOutDisk, uint uOutDiskSz);
	void BuildSuperBlock(uint uSectors, SUPERBLOCK *pSB);
	bool MountDisk(SFSENUMDISK *pDisk);
	void UnmountDisk(SFSENUMDISK *pDisk);
	bool IsWritable(SFSENUMDISK *pDisk);
	static bool DeviceWrite(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn);
	bool ReadSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount, void *pOut);
	bool WriteSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn);
	bool ZeroSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount);
	bool ReadBlock(SFSENUMDISK *pDisk, uint uBlock, void *pOut);
	bool ReadCachedBlock(SFSENUMDISK *pDisk, uint uBlock, void *pOut);
	void UpdateCache(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn);
	void ForgetDisk(SFSENUMDISK *pDisk);
	bool ReadNeighbours(SFSENUMDISK *pDisk, uint uBlock, uint uCount, void *pOut);
	bool WriteBlock(SFSENUMDISK *pDisk, uint uBlock, const void *pIn);
	bool WriteNeighbours(SFSENUMDISK *pDisk, uint uBlock, uint uCount, const void *pIn);

	//Block map:
	bool IsFileBlock(SFSENUMDISK *pDisk, uint uBlock);
	bool LoadMap(SFSENUMDISK *pDisk, uint uBlock);
	bool GetMap(SFSENUMDISK *pDisk, uint uBlock, uint *uValue);
	bool SetMap(SFSENUMDISK *pDisk, uint uBlock, uint uValue);
	bool WriteMapSector(SFSENUMDISK *pDisk, uint uBlock);
	bool GetNextBlock(SFSENUMDISK *pDisk, uint uBlock, uint *uNextBlock);
	bool FindFreeBlock(SFSENUMDISK *pDisk, uint *uBlock);
	uint CountFreeNeighbours(SFSENUMDISK *pDisk, uint uBlock, uint uMaxCount);
	bool LinkNewBlocks(SFSENUMDISK *pDisk, uint uPrevious, uint uFirst, uint uCount);
	bool FreeChain(SFSENUMDISK *pDisk, uint uFirstBlock);

	//Repairs:
	bool BeforeRepair(SFSENUMDISK *pDisk, uint uChanges);
	bool RepairLinks(SFSENUMDISK *pDisk, const SFSREPAIR *pRepair);
	bool RepairEntry(SFSENUMDISK *pDisk, const SFSREPAIR *pRepair);
	bool RepairCopy(SFSENUMDISK *pDisk, SFSREPAIR *pRepair);
	bool CheckMove(SFSENUMDISK *pDisk, SFSMOVE *pMove, uint *uNext);
	bool SetChain(SFSENUMDISK *pDisk, uint uFirst, uint uCount, uint uNext);
	bool FindLayout(SFSENUMDISK *pDisk, SUPERBLOCK *pSB);
	bool IsLayout(SFSENUMDISK *pDisk, SUPERBLOCK *pSB);

	//Directories:
	bool LoadDirectory(SFSENUMDISK *pDisk, uint uBlock);
	bool WriteEntry(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, const INDEXENTRY *pEntry);
	bool ReadEntry(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, INDEXENTRY *pOut);
	bool FindEntry(SFSENUMDISK *pDisk, uint uDirectory, const char *sName, SFSLOCATION *pLocation, INDEXENTRY *pOut);
	SFSKNOWNNAME *KnownName(SFSENUMDISK *pDisk, uint uDirectory, const char *sName);
	bool IsKnown(const SFSKNOWNNAME *pKnown, SFSENUMDISK *pDisk, uint uDirectory, const char *sName);
	void ForgetNames(SFSENUMDISK *pDisk);
	bool AddEntry(SFSENUMDISK *pDisk, uint uDirectory, const INDEXENTRY *pEntry, SFSLOCATION *pLocation);
	bool FindParent(const char *sPath, SFSENUMDISK **pDisk, uint *uDirectory, char *sName, uint uAvoidDirectory = SFS_NO_BLOCK);
	bool FindPath(const char *sPath, SFSENUMDISK **pDisk, SFSLOCATION *pLocation, INDEXENTRY *pOut);
	uint ReadDirectoryBlocks(SFSENUMDISK *pDisk, uint uDirectory, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	void BuildEntry(INDEXENTRY *pEntry, const char *sName, ushort uAttributes, uint uFirstBlock);

	//Files:
	FILEHANDLE *GetHandle(uint uHandle);
	void FreeHandle(FILEHANDLE *pFile);
	void ForgetChain(FILEHANDLE *pFile, uint uBlocks);
	void RememberBlock(FILEHANDLE *pFile);
	bool IsOpen(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, uint uMode);
	bool IsSameFile(const FILEHANDLE *pFile, const FILEHANDLE *pOther);
	void ShareChanges(FILEHANDLE *pFile, bool bChainChanged);
	bool FindFileBlock(FILEHANDLE *pFile, uint uIndex);
	uint CountNeighbours(FILEHANDLE *pFile, uint uMaxCount);
	bool UpdateFileEntry(FILEHANDLE *pFile);

	SFSENUMDISK Disks[SFS_MAX_DISKS + 1];
	uint uDiskCount;
	FILEHANDLE *Files;			//The open files. It grows, see GrowFileTable().
	uint uFileCount;			//Entries, also those that are not in use.
	uint uLastError;
	char cBootDisk;				//The letter of the disk that the boot loader loaded its files from, 0 if not known.
	bool FindBootDisk(const BOOTINFO *pBoot);
	bool FindBootCD(const BOOTINFO *pBoot);
	bool SameAsBootFiles(const char *sDisk, const BOOTINFO *pBoot);

	byte *pData;				//One block, for partial reads and writes.
	byte *pMove;				//SFS_MAX_MOVE_BYTES for MoveBlocks(), NULL until it is used.
	byte *pDirectory;			//One block of a directory.
	SFSENUMDISK *pDirectoryDisk;	//Where it came from, or NULL.
	uint uDirectoryBlock;

	SFSKNOWNNAME *pNames;		//SFS_KNOWN_NAMES of them, each name has one place where it can be. NULL if there was no memory.
	SFSCACHEDBLOCK Cache[SFS_CACHE_BLOCKS];
	uint uCacheUses;			//Counts up, for uLastUsed.
};

extern SimpleFileSystem *SFS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

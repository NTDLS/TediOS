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

#include "../Core/BootInfo.h"

#include "../Drivers/ATADisks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFS_MAGICNUMBER			128
#define SFS_CURRENTVERSION		2
#define SFS_SIGNATURE			"TediSFS"		//8 bytes, including the terminating null.
#define SFS_BOOT_SIGNATURE		0xAA55			//At the end of the first sector, the BIOS only starts a disk with it.

#define SFS_RESERVED_SECTORS	64ul			//The superblock and space for a boot loader.
#define SFS_MAX_BLOCK_SIZE		8192ul
#define SFS_MAX_SECTORS			0x007FFFFFul	//Just below 4 GB, sizes in bytes must fit in 32 bits.
#define SFS_MAX_OPEN_FILES		16
#define SFS_MAX_DISKS			8				//Not including the boot disk.
#define SFS_BOOT_CHANNEL		0xFFFF			//The boot disk is not connected to a controller.
#define SFS_BIOS_CHANNEL		0xFFFE			//Disks of BiosDisks, the disk is their index there.

//Values in the block map, anything else is the number of the next block of the file.
#define SFSMAP_FREE				0x00000000ul
#define SFSMAP_BAD				0xFFFFFFFDul
#define SFSMAP_RESERVED			0xFFFFFFFEul
#define SFSMAP_END				0xFFFFFFFFul

#define SFS_NO_BLOCK			0xFFFFFFFFul	//Nothing is cached.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma pack(push, 1)
typedef struct _tag_SuperBlock { //Must be exactly 512 bytes (1 sector).
	byte uBootCode[404];
	uint uMapBlocks;		//Number of blocks in the block map.
	uint uRootBlock;		//First block of the root folder.
	ushort uMagicNumber;
	ushort uVersion;
	uint uTotalBlocks;		//All blocks on the disk, including block 0.
	uint uStartingBlock;	//First block of the block map.
	ushort uBlockSize;		//In bytes.
	ushort uSectorsPerBlock;
	ushort uChecksum;
	uint uUID;
	uint uReserved;
	char sSignature[8];
	byte uPartitionTable[64];
	ushort uBootSignature;	//SFS_BOOT_SIGNATURE if the BIOS can start TediOS from the disk, see WriteBootCode().
} SUPERBLOCK, *LPSUPERBLOCK;

typedef struct _tag_IndexEntry { //One file or folder, must be exactly 128 bytes (4 per sector).
	char sName[FILE_MAX_NAME];
	ushort uAttributes;		//FILEATTRIB_*, 0 if the entry is free.
	ushort uReserved1;
	uint uFirstBlock;		//0 if the file is empty.
	uint uSize;				//In bytes, not used for folders.
	SYSFILETIME Created;
	SYSFILETIME Modified;
	uint uReserved2;
} INDEXENTRY, *LPINDEXENTRY;
#pragma pack(pop)

//Fails to compile if the size is wrong.
typedef char SUPERBLOCK_SIZE_CHECK[sizeof(SUPERBLOCK) == 512 ? 1 : -1];
typedef char INDEXENTRY_SIZE_CHECK[sizeof(INDEXENTRY) == 128 ? 1 : -1];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Enum_Disk {
	unsigned char cIdentifier;	//Drive letter, 0 if the disk is not formatted.
	ushort uChannel;
	ushort uDisk;
	uint uSectors;
	byte *pMemory;				//The contents of the boot disk, NULL for real disks.
	bool bReadOnly;
	SUPERBLOCK SB;

	uint *pMap;					//One block of the block map.
	uint uMapBlock;				//Which one, or SFS_NO_BLOCK.
	uint uNextFree;				//Where to start searching for a free block.
	uint uFreeBlocks;
	bool bFreeBlocksKnown;		//Counting them is slow on a large disk, so it is only done when needed.
} SFSENUMDISK, *LPSFSENUMDISK;

typedef struct _tag_Entry_Location {
	uint uBlock;	//Block of the folder that contains the entry.
	uint uIndex;	//Index of the entry in that block.
} SFSLOCATION, *LPSFSLOCATION;

typedef struct _tag_File_Handle {
	SFSENUMDISK *pDisk;			//NULL if the handle is not in use.
	uint uProgram;				//The process that opened it, see CurrentProcessId().
	uint uMode;
	SFSLOCATION Location;		//The folder entry of the file.
	uint uFirstBlock;
	uint uSize;
	uint uPosition;
	uint uCurrentBlock;			//The last used block, so that it does not have to be found from the start every time.
	uint uCurrentIndex;			//Its position in the file, SFS_NO_BLOCK if there is none.
} FILEHANDLE, *LPFILEHANDLE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SimpleFileSystem {

public:
	bool Initialize(void);
	bool CreateBootDisk(const BOOTINFO *pBoot);
	bool WriteBootCode(const char *sPath, const byte *pCode, uint uBytes);

	//Formats a disk in small steps, so the caller can show progress.
	//	Call with uStep from 0 to (*uTotalSteps - 1).
	bool FormatStep(ushort uChannel, ushort uDisk, uint uStep, uint *uTotalSteps);

	//Call this after changing a disk directly. Closes its files and reads its superblock again.
	void DiskChanged(ushort uChannel, ushort uDisk);

	SFSENUMDISK *GetDisk(ushort uChannel, ushort uDisk);
	SFSENUMDISK *GetDisk(const char *sPath); //Returns NULL if the disk is not formatted.
	bool GetFreeSpace(const char *sPath, uint *uBytes);

	uint LastError(void);

	//These match the SYS_FILE_* and SYS_DIR_* system calls in "Common/SysCall.H".
	uint OpenFile(const char *sPath, uint uMode);
	bool CloseFile(uint uHandle);
	uint ReadFile(uint uHandle, void *pOut, uint uBytes);
	uint WriteFile(uint uHandle, const void *pIn, uint uBytes);
	bool SeekFile(uint uHandle, uint uPosition);
	bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut);
	bool DeleteFile(const char *sPath);
	bool CreateFolder(const char *sPath);
	bool DeleteFolder(const char *sPath);
	uint ReadFolder(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	bool Rename(const char *sFrom, const char *sTo);
	bool SetFileTime(const char *sPath, const SYSFILETIME *pModified);
	uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount);

	//Each program can only use its own files. 0 is the kernel.
	void CloseAllFiles(uint uProcess); //That the process opened.

private:
	bool Fail(uint uError);

	//Disks:
	void AddDisk(ushort uChannel, ushort uDisk, uint uSectors, char *sDisks, uint uMaxDisks);
	void BuildSuperBlock(uint uSectors, SUPERBLOCK *pSB);
	ushort Checksum(const SUPERBLOCK *pSB);
	bool MountDisk(SFSENUMDISK *pDisk);
	void UnmountDisk(SFSENUMDISK *pDisk);
	bool IsWritable(SFSENUMDISK *pDisk);
	bool ReadSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount, void *pOut);
	bool WriteSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount, const void *pIn);
	bool ZeroSectors(SFSENUMDISK *pDisk, uint uSector, uint uCount);
	bool ReadBlock(SFSENUMDISK *pDisk, uint uBlock, void *pOut);
	bool WriteBlock(SFSENUMDISK *pDisk, uint uBlock, const void *pIn);

	//Block map:
	bool IsFileBlock(SFSENUMDISK *pDisk, uint uBlock);
	bool LoadMap(SFSENUMDISK *pDisk, uint uBlock);
	bool GetMap(SFSENUMDISK *pDisk, uint uBlock, uint *uValue);
	bool SetMap(SFSENUMDISK *pDisk, uint uBlock, uint uValue);
	bool WriteMapSector(SFSENUMDISK *pDisk, uint uBlock);
	bool GetNextBlock(SFSENUMDISK *pDisk, uint uBlock, uint *uNextBlock);
	bool FindFreeBlock(SFSENUMDISK *pDisk, uint *uBlock);
	bool FreeChain(SFSENUMDISK *pDisk, uint uFirstBlock);

	//Folders:
	bool LoadFolder(SFSENUMDISK *pDisk, uint uBlock);
	bool WriteEntry(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, const INDEXENTRY *pEntry);
	bool ReadEntry(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, INDEXENTRY *pOut);
	bool FindEntry(SFSENUMDISK *pDisk, uint uFolder, const char *sName, SFSLOCATION *pLocation, INDEXENTRY *pOut);
	bool AddEntry(SFSENUMDISK *pDisk, uint uFolder, const INDEXENTRY *pEntry, SFSLOCATION *pLocation);
	bool FindParent(const char *sPath, SFSENUMDISK **pDisk, uint *uFolder, char *sName, uint uAvoidFolder = SFS_NO_BLOCK);
	bool FindPath(const char *sPath, SFSENUMDISK **pDisk, SFSLOCATION *pLocation, INDEXENTRY *pOut);
	uint ReadFolderBlocks(SFSENUMDISK *pDisk, uint uFolder, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount);
	void BuildEntry(INDEXENTRY *pEntry, const char *sName, ushort uAttributes, uint uFirstBlock);

	//Files:
	FILEHANDLE *GetHandle(uint uHandle);
	bool IsOpen(SFSENUMDISK *pDisk, SFSLOCATION *pLocation, bool bForWriting);
	bool FindFileBlock(FILEHANDLE *pFile, uint uIndex);
	bool UpdateFileEntry(FILEHANDLE *pFile);

	SFSENUMDISK Disks[SFS_MAX_DISKS + 1];
	uint uDiskCount;
	FILEHANDLE Files[SFS_MAX_OPEN_FILES];
	uint uLastError;

	byte *pData;				//One block, for partial reads and writes.
	byte *pFolder;				//One block of a folder.
	SFSENUMDISK *pFolderDisk;	//Where it came from, or NULL.
	uint uFolderBlock;
};

extern SimpleFileSystem *SFS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SFSFORMAT_H_
#define _SFSFORMAT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is on a disk with the Simple File System, for the kernel and for applications that check a disk. See
        "Documentation/Kernel/SFS-Format.md".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "STDLib.H"
#include "SysCall.H"
#include "Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFS_MAGICNUMBER			128
#define SFS_CURRENTVERSION		3			//3: 64-bit sizes of files, disks up to 2 TB.
#define SFS_SIGNATURE			"TediSFS"		//8 bytes, including the terminating null.
#define SFS_BOOT_SIGNATURE		0xAA55			//At the end of the first sector, the BIOS only starts a disk with it.

#define SFS_RESERVED_SECTORS	64u			//The superblock and space for a boot loader.
#define SFS_MAX_BLOCK_SIZE		8192u
#define SFS_EFI_SECTORS			8192u			//The room at the end of a disk for the partition that UEFI starts TediOS from, see WriteEfiPartition().
#define SFS_EFI_MIN_DISK		32768u			//Sectors. A smaller disk does not have that room.
#define SFS_BIOS_CHANNEL		0xFFFE			//Disks that are used through the BIOS, the disk is their index there.

//Values in the block map, anything else is the number of the next block of the file.
#define SFSMAP_FREE				0x00000000u
#define SFSMAP_BAD				0xFFFFFFFDu
#define SFSMAP_RESERVED			0xFFFFFFFEu
#define SFSMAP_END				0xFFFFFFFFu

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma pack(push, 1)
typedef struct _tag_SuperBlock { //Must be exactly 512 bytes (1 sector).
	byte uBootCode[404];
	uint uMapBlocks;		//Number of blocks in the block map.
	uint uRootBlock;		//First block of the root directory.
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

typedef struct _tag_IndexEntry { //One file or directory, must be exactly 128 bytes (4 per sector).
	char sName[FILE_MAX_NAME];
	ushort uAttributes;		//FILEATTRIB_*, 0 if the entry is free.
	ushort uReserved1;
	uint uFirstBlock;		//0 if the file is empty.
	ui64 uSize;				//In bytes, not used for directories. Its first half is where version 2 had all of it.
	SYSFILETIME Created;
	SYSFILETIME Modified;
} INDEXENTRY, *LPINDEXENTRY;
#pragma pack(pop)

//Fails to compile if the size is wrong.
typedef char SUPERBLOCK_SIZE_CHECK[sizeof(SUPERBLOCK) == 512 ? 1 : -1];
typedef char INDEXENTRY_SIZE_CHECK[sizeof(INDEXENTRY) == 128 ? 1 : -1];

//One repair of a disk, for SYS_SFS_REPAIR.
enum {
	SFSREPAIR_LINKS = 0,	//Sets uCount blocks from uBlock on to uValue in the block map. Blocks before the root directory can only be
							//	SFSMAP_RESERVED, and only those after it can be free or bad.
	SFSREPAIR_ENTRY,		//Replaces entry uIndex in uBlock, a block of a directory. All zeros removes it.
	SFSREPAIR_COPY			//Copies uBlock to uValue, which must be free. Sectors that can not be read become zeros.
};

typedef struct _tag_SFS_Repair {
	uint uChanges;		//From SYS_SFS_GETCHANGES. Refused if the disk has changed since then. After a repair, the new value.
	uint uAction;		//SFSREPAIR_*
	uint uBlock;
	uint uCount;
	uint uValue;
	uint uIndex;
	uint uLostSectors;	//Returned by SFSREPAIR_COPY: how many sectors could not be read.
	INDEXENTRY Entry;
} SFSREPAIR;

#define SFS_MAX_MOVE_BYTES	65536u

//Moves neighbouring blocks of one file or directory to free blocks that are next to each other, for SYS_SFS_MOVE.
typedef struct _tag_SFS_Move {
	uint uChanges;		//The same as in SFSREPAIR.
	uint uFrom;
	uint uTo;
	uint uCount;		//At most SFS_MAX_MOVE_BYTES.
	uint uPrevious;		//The block of the file before uFrom. 0 if uFrom is the first one, then the directory entry has the link to it:
	uint uEntryBlock;
	uint uEntryIndex;
} SFSMOVE;

//How much of a disk the file system gets when it is formatted, in sectors. After that is the room for UEFI, if there is any.
inline uint SfsSectors(uint uDiskSectors)
{
	return (uDiskSectors >= SFS_EFI_MIN_DISK) ? uDiskSectors - SFS_EFI_SECTORS : uDiskSectors;
}

//The value that uChecksum must have.
inline ushort SuperBlockChecksum(const SUPERBLOCK *pSB)
{
	SUPERBLOCK SB;
	memcpy(&SB, pSB, sizeof(SB));
	SB.uChecksum = 0;

	ushort uSum = 0;
	for(uint uWord = 0; uWord < sizeof(SB) / sizeof(ushort); uWord++)
	{
		uSum += ((const ushort *)&SB)[uWord];
	}
	return uSum;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

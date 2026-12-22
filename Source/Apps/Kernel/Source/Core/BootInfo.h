////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BOOTINFO_H_
#define _BOOTINFO_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the boot loader passes to the kernel: the memory map of the BIOS, and the files it has loaded for disk X:.
        Start.asm passes it to main(), together with BOOTINFO_MAGIC.

    The loader is "Images/Source/Loader.asm", and the layout must stay the same as there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BOOTINFO_MAGIC			0x544F4F42u	//"BOOT"
#define BOOT_MAX_MEMORY			32
#define BOOT_MAX_FILES			255				//MAX_FILES - 1 in Loader.asm. BOOTINFO then ends at 0x5300, below the stack of the loader.
#define BOOT_NAME_SIZE			56				//Including the terminating null.
#define BOOT_MEMORY_USABLE		1				//The type of memory that can be used, all others are reserved.
#define BOOT_DRIVE_FIRST_DISK	0x80			//The BIOS numbers its hard disks and USB sticks from here, in its own order.
#define BOOT_DRIVE_FIRST_CD		0xE0			//And a CD that the PC started from, from here.
#define BOOT_DRIVE_UNKNOWN		0xFFFFu			//There was no boot loader.

#pragma pack(push, 1)
typedef struct _tag_Boot_Memory { //A range of memory, from the BIOS (INT 15h, E820h).
	uint uBaseLow;
	uint uBaseHigh;
	uint uLengthLow;
	uint uLengthHigh;
	uint uType;				//BOOT_MEMORY_USABLE or reserved.
	uint uAttributes;
} BOOTMEMORY;

typedef struct _tag_Boot_File { //Each file starts at the start of a page, after the memory of the kernel.
	uint uAddress;
	uint uSize;				//In bytes.
	char sName[BOOT_NAME_SIZE];	//Like "apps/shell.bxe".
} BOOTFILE;

typedef struct _tag_Boot_Info {
	uint uMagic;			//BOOTINFO_MAGIC.
	uint uBootDrive;		//The number that the BIOS gives the drive, like 0x80 for the first hard disk.
	uint uLowMemory;		//Bytes below 640 KB.
	uint uMemoryCount;		//Entries in Memory, 0 if the BIOS does not have a memory map.
	uint uFileCount;
	uint uReserved[3];
	BOOTMEMORY Memory[BOOT_MAX_MEMORY];
	BOOTFILE Files[BOOT_MAX_FILES];
} BOOTINFO;
#pragma pack(pop)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BIOSDISKS_H_
#define _BIOSDISKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Disks through the BIOS: the disk functions of int 0x13 with LBA ("EDD", functions 0x41, 0x42, 0x43 and 0x48), called
        in real mode by BIOS.cpp. This reaches every disk that the BIOS can start from, without a
        driver for its controller. It is slow: each call leaves protected mode, and nothing else runs in the meantime.
        Small reads go through a cache in memory. Writes always go to the disk at once, so it can be taken out.

    Disks that ATADisks also has are left to it: two drivers must never write the same disk. A BIOS disk is the same
        as an ATA disk if it has about the same number of sectors and the same first sectors. The BIOS can also say which
        controller a disk is on. Once AHCI.cpp, NVMe.cpp or USB.cpp uses that, the BIOS must not be asked for the disk anymore: that would hang,
        or write to memory. So Initialize() reads all that is needed before they start, and Choose() decides after that. Set
        BIOSDISK_INSTEAD_OF_ATA to 1 to test this driver: it then takes all BIOS disks, and SFS leaves the ATA disks
        alone.

    Only on the first CPU, where all kernel code runs.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BIOSDISK_INSTEAD_OF_ATA	0

#define BIOSDISK_MAX_DISKS		8
#define BIOSDISK_FIRST_DRIVE	0x80	//The number that the BIOS gives the first hard disk.
#define BIOSDISK_SECTOR_SIZE	512
#define BIOSDISK_MAX_INTERFACE	9		//Like "USB" or "ATA", including the terminating null.

typedef struct _tag_Bios_Disk_Info {
	byte uDrive;							//The number of the BIOS, like 0x80.
	uint uSectors;							//At most 0xFFFFFFFF, even if the disk is larger.
	char sInterface[BIOSDISK_MAX_INTERFACE];	//What the BIOS says it is connected to, empty if it does not say.
	bool bHasPath;							//The BIOS says which PCI device its controller is.
	byte uBus;
	byte uDevice;
	byte uFunction;
} BIOSDISKINFO, *LPBIOSDISKINFO;

typedef struct _tag_Bios_Disk_Line { //What one line of the cache has.
	uint uLine;				//The sector divided by the sectors of a line, or NO_LINE.
	uint uIndex;			//The disk.
	uint uUsed;				//uReads when it was last read.
} BIOSDISKLINE, *LPBIOSDISKLINE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class BiosDisks {
public:
	bool Initialize(BootStatusMsg bootStatusMsg);		//After ATADisks, and before AHCI and NVMe. Finds the disks, true even if there are none.
	uint CountUsb(void);								//After AHCI and NVMe: how many of them are on USB, or may be?
	bool Choose(BootStatusMsg bootStatusMsg);			//After AHCI, NVMe, ATADisks::AddSata(), AddNvme() and USB. Only keeps the disks that no other driver has.
	uint Count(void);
	const BIOSDISKINFO *Disk(uint uIndex);	//NULL if there is no such disk.

	bool ReadSectors(uint uIndex, uint uStartSector, uint uCount, void *pOut);
	bool WriteSectors(uint uIndex, uint uStartSector, uint uCount, const void *pIn);
	bool ZeroSectors(uint uIndex, uint uStartSector, uint uCount);

private:
	bool Probe(byte uDrive, BIOSDISKINFO *pOut);
	bool IsAtaDisk(const BIOSDISKINFO *pDisk, const byte *pFirst);
	bool IsReachable(const BIOSDISKINFO *pDisk);
	bool Transfer(byte uDrive, uint uSector, uint uCount, bool bWrite);
	bool ReadCached(uint uIndex, uint uSector, uint uCount, byte *pOut);
	void UpdateCache(uint uIndex, uint uSector, uint uCount, bool bWritten);
	bool Access(uint uIndex, uint uStartSector, uint uCount, byte *pOut, const byte *pIn, bool bZero);

	BIOSDISKINFO Disks[BIOSDISK_MAX_DISKS];
	uint uCount;
	byte *pFirst;				//The first sectors of each disk, from Initialize() to Choose().
	byte *pCache;				//NULL without disks, or without memory for it.
	BIOSDISKLINE *pLines;
	uint uReads;				//Reads from the cache. Starting over at 0 only makes it choose badly for a moment.
	ushort uIrqs;				//The IRQs that the BIOS may have during a call, see CallBIOSWithTimer().
};

extern BiosDisks *BIOSDisks;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

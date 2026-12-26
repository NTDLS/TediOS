#ifndef _ATADISKS_H
#define _ATADISKS_H
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"
#include "../../Source/Core/Startup.h"
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SECTOR_SIZE 			512

#define ATA_MAGIC_NUMBER		0x88
#define ATA_TIMEOUT			2000 //Milliseconds to wait for a disk.
#define ATA_FLUSH_TIMEOUT	30000	//A disk can have a lot in its own cache.
#define ATA_SATA_DISKS		32
#define ATA_IDE_CHANNELS	2	//The first channels. Each SATA disk on AHCI is a channel of its own after them, with disk 0, and so is each NVMe disk after those. The disks of Hyper-V and those on USB are added as they are found.
#define ATA_OTHER_CHANNELS	(ATA_SATA_DISKS + 16 + 16 + 16)	//NVMe, USB and Hyper-V have up to 16.
#define ATA_DMA_FAILURES	3	//In a row, after which a channel only uses programmed I/O.

/* ports */
#define PORT_ATA_PRIBASE		0x1F0
#define PORT_ATA_SECBASE		0x170

/* commands */
#define PORT_ATA_DATA			0x0 //ATAREG_DR
#define PORT_ATA_ERROR			0x1 //ATAREG_ER / ATAREG_FR
#define PORT_ATA_SECCOUNT		0x2 //ATAREG_SC
#define PORT_ATA_SECSTART		0x3 //ATAREG_SN
#define PORT_ATA_CYL_LO 		0x4 //ATAREG_CL
#define PORT_ATA_CYL_HI 		0x5 //ATAREG_CH
#define PORT_ATA_DEVICE			0x6 //ATAREG_DEV
#define PORT_ATA_HEAD			0x6 //ATAREG_DH
#define PORT_ATA_COMMAND		0x7 //ATAREG_CR
#define PORT_ATA_STATUS 		0x7 //ATAREG_SR

#define PORT_ATA_LBALOW 		0x3
#define PORT_ATA_LBAMID 		0x4
#define PORT_ATA_LBAHIGH		0x5
#define PORT_ATA_DRIVE			0x6

/* read */
#define ATA_READ_WITH_RETRY 	0x20
#define ATA_READ_NO_RETRY		0x21
#define ATA_READL_WITH_RETRY	0x22
#define ATA_READL_NO_RETRY		0x23

/* write */
#define ATA_WRITE_WITH_RETRY	0x30
#define ATA_WRITE_NO_RETRY		0x31
#define ATA_WRITEL_WITH_RETRY	0x32
#define ATA_WRITEL_NO_RETRY 	0x33

#define ATA_READ_DMA			0xC8
#define ATA_WRITE_DMA			0xCA

#define ATA_READ_EXT			0x24 //The same as these four, with 48 bits for the sector.

#define ATA_WRITE_EXT			0x34

#define ATA_READ_DMA_EXT		0x25

#define ATA_WRITE_DMA_EXT		0x35

#define ATA_LBA28_SECTORS		0x10000000u //Sectors that 28 bits reach: 128 GB. LBA48 is only used past them.
#define ATA_FLUSH				0xE7 //Write what the disk has in its own cache.

#define ATA_FLUSH_EXT			0xEA

#define ATA_STANDBY				0xE0 //Stop turning.
//other:
#define ATA_FORMAT_TRACK		0x50

//section status:
#define ATA_STATUS_ERROR		0x01 //error -- if set, read the ERROR register to get the actual error
#define ATA_STATUS_IDX 			0x02 //vendor-specific
#define ATA_STATUS_CORR			0x04 //correctable error -- if set, a correctable error has occurred.
#define ATA_STATUS_DRQ 			0x08 //data request -- if set, the drive is ready to send data
#define ATA_STATUS_DSC 			0x10 //device seek complete -- if set, the disk is settled on a track
#define ATA_STATUS_DF			0x20 //device fault -- internal error (vendor-specific)
#define ATA_STATUS_DRDY			0x40 //drive ready -- if set, drive is ready for commands
#define ATA_STATUS_BSY 			0x80 //drive is busy -- if set, NO other bits are valid

//section errors:
#define HDE_NOERROR 			0x00 //no error occurred
#define HDE_TIMEOUT 			0x01 //timeout waiting for response
#define HDE_NOSUCHTRACK 		0x02 //no such track exists on the disk
#define HDE_ABORTED 			0x03 //the IDE controller or disk aborted the command
#define HDE_ECC 				0x04 //ECC detected error
#define HDE_BADBLOCK			0x05 //attempt to access bad block
#define HDE_INVALIDDRIVE		0x06 //no such drive exists on controller
#define HDE_UNKNOWN 			0xFF //other or unknown error occurred

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which driver has the disk of a channel.
enum ATAKIND {
	ATA_KIND_IDE = 0,
	ATA_KIND_SATA,		//AHCI
	ATA_KIND_NVME,		//NVMe
	ATA_KIND_USB,		//UsbDisks
	ATA_KIND_SYNTHETIC	//SyntheticDisks, of Hyper-V.
};

typedef struct _tag_ATA_Channel_Info {
	ATADISKINFO *Disk;
	ushort uDisks;
	ushort uMaxDisks;
	bool bPresent;
} ATACHANNELINFO, LPATACHANNELINFO;

typedef struct _tag_ATA_Attached_Info {
	ATACHANNELINFO *Channel;
	ushort uMaxChannels;
	ushort uChannels;
	ushort uDisks;
} ATAATTACHEDINFO, *LPATAATTACHEDINFO;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////


class ATADisks {
public:
	//Any number of sectors.
	bool ReadSectors(word uChannel, uchar uDisk, uint uStartSector, uint uSectorCount, void *pOutBuffer);
	bool WriteSectors(word uChannel, uchar uDisk, uint uStartSector, uint uSectorCount, const void *pOutBuffer);
	bool ZeroSectors(word uChannel, uchar uDisk, uint uStartSector, uint uSectorCount);
	bool Initialize(BootStatusMsg bootStatusMsg);		//The disks on IDE.
	void AddSata(BootStatusMsg bootStatusMsg);			//And those that AHCI::Initialize() has found.
	void AddNvme(BootStatusMsg bootStatusMsg);			//The same for NVMe::Initialize().
	//The disks of UsbDisks and SyntheticDisks come and go, with the number that their driver has for them. The next one takes the channel of one that has
	//	gone. With gStorageLock.
	ushort AddOther(ATAKIND Kind, uint uNumber, const ATADISKINFO *pInfo);	//Returns the channel, or 0 if there is no room.
	void RemoveOther(ATAKIND Kind, uint uNumber);
	ushort OtherChannel(ATAKIND Kind, uint uNumber);	//0 if it has none.
	ATAKIND Kind(ushort uChannel);
	//Before the PC restarts or is turned off: all disks write what is in their own cache, and with bStop they stop turning.
	void Finish(bool bStop);

	ushort ChannelCount(void);
	bool GetChannelInfo(ushort uChannel, SYSCHANNELINFO *pOut);
	ATADISKINFO *Disk(ushort uChannel, ushort uDisk);

	void Debug(void);

private:
	bool GetDiskInfo(word uChannel, uchar uDisk, ATADISKINFO *pHDDI);
	void SetDiskInfo(const word *pwData, ATADISKINFO *pATADI);
	void FindDisks(word uChannel);
	bool SimpleCommand(word uChannel, uchar uDisk, uchar uCommand);
	bool OtherTransfer(word uChannel, uint uStartSector, uint uSectorCount, byte *pOut, const byte *pIn);
	bool WaitOnChannel(word uChannel);
	bool StatusWait(word uChannel, word Mask);
	void ShortDelay(word uChannel);
	bool Transfer(word uChannel, uchar uDisk, uint uStartSector, uint uSectorCount, uchar uCommand, ushort *pOut, const ushort *pIn);
	bool PioTransfer(word uChannel, uchar uDisk, uint uStartSector, uchar SectorCount, uchar uCommand, ushort *pOut, const ushort *pIn);
	bool DmaTransfer(word uChannel, uchar uDisk, uint uStartSector, uchar SectorCount, ushort *pOut, const ushort *pIn,
		bool bWrite);

	void WaitStatus(unsigned short command, uchar set, uchar clear);
	void SetSector(word uChannel, uchar uDisk, uint uStartSector, uchar SectorCount, ushort uCommand);
	bool SelectSectors(word Base, uchar uDisk, uint uStartSector, uchar SectorCount, bool bLba48);
	bool UseLba48(word uChannel, uchar uDisk, uint uStartSector, uchar SectorCount);

	const char *WordToText(const word *pwData, int iStart, int iEnd);
	ATAATTACHEDINFO ADI; //Information pertaining to attached disks.
	bool bDma[2][2];		//The disk can do DMA, by channel and disk.
	uint uDmaFailures[2];	//In a row, of each channel. DMA is not used there anymore after ATA_DMA_FAILURES.
	bool bLba48[2][2];		//The disk knows the commands with 48 bits for the sector.
	struct {
		ATAKIND Kind;
		byte uNumber;		//That its driver has for it.
	} Others[ATA_OTHER_CHANNELS];	//The channels after ATA_IDE_CHANNELS.
};

extern ATADisks *ATA;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ATA hard disk driver: this has the IDE disks, and passes on what is for SATA disks to AHCI.cpp, for NVMe disks to
        NVMe.cpp, for USB disks to UsbDisks.cpp, and for those of Hyper-V to SyntheticDisks.cpp. Detects the disks on the primary and secondary controller, and reads, writes
        and zeroes their sectors. With bus master DMA if the controller and the disk can, see IDE.h, else with
        programmed I/O (the processor copies the data). A DMA command that fails is done again with programmed I/O. If
        that works, the channel does not use DMA anymore. If it fails too, it is the disk: a bad sector, for example.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"
#include "../../../../Common/Float.H"

#include "AHCI.h"
#include "ATADisks.h"
#include "IDE.h"
#include "NVMe.h"
#include "SerialPort.h"
#include "Timer.H"

#include "../Core/MemoryManager.h"
#include "../Core/Ports.h"
#include "../HyperV/SyntheticDisks.h"
#include "../USB/UsbDisks.h"

#pragma option -a-

//http://www.osdever.net/tutorials/LBA.php
//http://forgecvs1.novell.com/viewcvs/tyros/tyros/drivers/hdd.c
//http://www.vunet.org/~vai/jtm/kernel32/irq/hd/
//http://www.programmersheaven.com/download/16132/0/ZipView.aspx

ATADisks *ATA = NULL;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ATADisks::Debug(void)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::ZeroSectors(word uChannel, uchar uDisk, uint uiLBAAddress, uint uSectorCount)
{
	return this->Transfer(uChannel, uDisk, uiLBAAddress, uSectorCount, ATA_WRITE_WITH_RETRY, NULL, NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::WriteSectors(word uChannel, uchar uDisk, uint uiLBAAddress, uint uSectorCount, const void *pInBuffer)
{
	return this->Transfer(uChannel, uDisk, uiLBAAddress, uSectorCount, ATA_WRITE_WITH_RETRY, NULL, (const ushort *)pInBuffer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::ReadSectors(word uChannel, uchar uDisk, uint uiLBAAddress, uint uSectorCount, void *pOutBuffer)
{
	memset(pOutBuffer, 0, uSectorCount * SECTOR_SIZE);
	return this->Transfer(uChannel, uDisk, uiLBAAddress, uSectorCount, ATA_READ_WITH_RETRY, (ushort *)pOutBuffer, NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Reads to pOut, or writes from pIn. Writes zeros if both are NULL. Returns false if the disk reports an error or
		does not respond, the caller decides how serious that is.
*/
static ushort gZeroSector[SECTOR_SIZE / 2]; //Written by ZeroSectors(). Start.asm clears this memory.

bool ATADisks::Transfer(word uChannel, uchar uDisk, uint uiLBAAddress, uint uSectorCount, uchar uCommand, ushort *pOut, const ushort *pIn)
{
	if(uChannel >= ATA_IDE_CHANNELS)
	{
		return uDisk == 0 && this->OtherTransfer(uChannel, uiLBAAddress, uSectorCount, (byte *)pOut, (const byte *)pIn);
	}
	while(uSectorCount > 0)
	{
		const uchar uCount = (uSectorCount > IDE_DMA_SECTORS) ? IDE_DMA_SECTORS : uSectorCount;
		bool bDone = false;
		bool bDmaFailed = false;
		if(IDE::HasDma(uChannel) && this->bDma[uChannel & 1][uDisk & 1] && this->uDmaFailures[uChannel & 1] < ATA_DMA_FAILURES)
		{
			bDone = this->DmaTransfer(uChannel, uDisk, uiLBAAddress, uCount, pOut, pIn,
				uCommand != ATA_READ_WITH_RETRY);
			bDmaFailed = !bDone;
			if(bDone)
			{
				this->uDmaFailures[uChannel & 1] = 0;
			}
		}
		if(!bDone && !this->PioTransfer(uChannel, uDisk, uiLBAAddress, uCount, uCommand, pOut, pIn))
		{
			return false;
		}
		if(bDmaFailed)
		{
			//Programmed I/O could do it, so the disk works. One slow command is no reason to stay with that, it is much slower.
			if(++this->uDmaFailures[uChannel & 1] == ATA_DMA_FAILURES)
			{
				Serial->Log("ATA: DMA failed %u times in a row on channel %u, using programmed I/O.", ATA_DMA_FAILURES, (uint)uChannel);
			}
		}
		uiLBAAddress += uCount;
		uSectorCount -= uCount;
		pOut = pOut ? pOut + uCount * (SECTOR_SIZE / 2) : NULL;
		pIn = pIn ? pIn + uCount * (SECTOR_SIZE / 2) : NULL;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only past ATA_LBA28_SECTORS: older disks do not know LBA48, and for the others it is the same below that.
bool ATADisks::UseLba48(word uChannel, uchar uDisk, uint uStartSector, uchar SectorCount)
{
	return this->bLba48[uChannel & 1][uDisk & 1] && (ui64)uStartSector + SectorCount > ATA_LBA28_SECTORS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Selects the disk in LBA mode and gives it the first sector and the count, for the command that comes next. With LBA48, each port
//	takes two bytes, the high one first. Sectors have 32 bits here, so the two highest bytes are 0.
bool ATADisks::SelectSectors(word Base, uchar uDisk, uint uStartSector, uchar SectorCount, bool bLba48)
{
	outportb(Base + PORT_ATA_HEAD, bLba48 ? (0x40 | (uDisk << 4)) : (0xE0 | (uDisk << 4) | ((uStartSector >> 24) & 0x0F)));
	this->ShortDelay(Base);
	if(!this->StatusWait(Base, ATA_STATUS_DRDY))
	{
		return false;
	}

	outportb(Base + PORT_ATA_ERROR, 0x00);
	if(bLba48)
	{
		outportb(Base + PORT_ATA_SECCOUNT, 0);
		outportb(Base + PORT_ATA_SECSTART, (uchar)(uStartSector >> 24));
		outportb(Base + PORT_ATA_CYL_LO, 0);
		outportb(Base + PORT_ATA_CYL_HI, 0);
	}
	outportb(Base + PORT_ATA_SECCOUNT, SectorCount);
	outportb(Base + PORT_ATA_SECSTART, (uchar)uStartSector);
	outportb(Base + PORT_ATA_CYL_LO, (uchar)((uStartSector >> 8) & 0xFF));
	outportb(Base + PORT_ATA_CYL_HI, (uchar)((uStartSector >> 16) & 0xFF));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//At most IDE_DMA_SECTORS, through the buffer of IDE.
bool ATADisks::DmaTransfer(word uChannel, uchar uDisk, uint uiLBAAddress, uchar SectorCount, ushort *pOut,
	const ushort *pIn, bool bWrite)
{
	const word Base = uChannel ? PORT_ATA_SECBASE : PORT_ATA_PRIBASE;
	const uint uBytes = SectorCount * SECTOR_SIZE;
	byte *pBuffer = IDE::DmaBuffer();

	if(!this->WaitOnChannel(Base))
	{
		return false;
	}
	const bool bLba48 = this->UseLba48(uChannel, uDisk, uiLBAAddress, SectorCount);
	if(!this->SelectSectors(Base, uDisk, uiLBAAddress, SectorCount, bLba48))
	{
		return false;
	}

	if(bWrite)
	{
		if(pIn)
		{
			memcpy(pBuffer, (const void *)pIn, uBytes);
		}
		else{
			memset(pBuffer, 0, uBytes);
		}
	}
	const uchar uCommand = bLba48 ? (bWrite ? ATA_WRITE_DMA_EXT : ATA_READ_DMA_EXT) : (bWrite ? ATA_WRITE_DMA : ATA_READ_DMA);
	if(!IDE::DmaCommand(uChannel, uCommand, bWrite, uBytes))
	{
		return false;
	}
	if(!bWrite)
	{
		memcpy(pOut, pBuffer, uBytes);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::PioTransfer(word uChannel, uchar uDisk, uint uiLBAAddress, uchar SectorCount, uchar uCommand, ushort *pOut, const ushort *pIn)
{
	word Base = uChannel ? PORT_ATA_SECBASE : PORT_ATA_PRIBASE;

	//Only wait for "not busy" here: the previously selected drive may not exist, so it may never report ready.
	if(SectorCount < 1 || !this->WaitOnChannel(Base))
	{
		return false;
	}

	const bool bLba48 = this->UseLba48(uChannel, uDisk, uiLBAAddress, SectorCount);
	if(!this->SelectSectors(Base, uDisk, uiLBAAddress, SectorCount, bLba48))
	{
		return false;
	}
	if(bLba48)
	{
		uCommand = (uCommand == ATA_READ_WITH_RETRY) ? ATA_READ_EXT : ATA_WRITE_EXT;
	}
	outportb(Base + PORT_ATA_COMMAND, uCommand);

	for(uint uSector = 0; uSector < SectorCount; uSector++)
	{
		//The disk has to be ready again for every sector, not only for the first one.
		this->ShortDelay(Base);
		if(!this->WaitOnChannel(Base)
			|| (inportb(Base + PORT_ATA_STATUS) & (ATA_STATUS_ERROR | ATA_STATUS_DF))
			|| !this->StatusWait(Base, ATA_STATUS_DRQ))
		{
			return false;
		}

		//The data port is 2 bytes wide.
		if(pOut)
		{
			inportsw(Base + PORT_ATA_DATA, pOut, SECTOR_SIZE / 2);
			pOut += SECTOR_SIZE / 2;
		}
		else if(pIn)
		{
			outportsw(Base + PORT_ATA_DATA, pIn, SECTOR_SIZE / 2);
			pIn += SECTOR_SIZE / 2;
		}
		else{
			outportsw(Base + PORT_ATA_DATA, gZeroSector, SECTOR_SIZE / 2);
		}
	}

	//A write is only finished, and its errors are only known, once the disk is no longer busy.
	this->ShortDelay(Base);
	return this->WaitOnChannel(Base)
		&& !(inportb(Base + PORT_ATA_STATUS) & (ATA_STATUS_ERROR | ATA_STATUS_DF));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The status is not valid until 400 nanoseconds after a command. Each read of a port takes about 100.
void ATADisks::ShortDelay(word uChannel)
{
	for(int iRead = 0; iRead < 4; iRead++)
	{
		inportb(uChannel + PORT_ATA_STATUS);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waits until the disk is no longer busy and any of the bits in Mask are set. Returns false if it takes too long.
bool ATADisks::StatusWait(word uChannel, word Mask)
{
	return IDE::Wait(uChannel, (uchar)Mask, ATA_TIMEOUT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waits until the disk is no longer busy. Returns false if it takes too long.
bool ATADisks::WaitOnChannel(word uChannel)
{
	return IDE::Wait(uChannel, 0, ATA_TIMEOUT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::GetDiskInfo(word uChannel, uchar uDisk, ATADISKINFO *pATADI)
{
	word Base = uChannel ? PORT_ATA_SECBASE : PORT_ATA_PRIBASE;

	memset(pATADI, 0, sizeof(ATADISKINFO));

	word *pwData = (word *)calloc(sizeof(word), 256);

	if(!this->WaitOnChannel(Base))
	{
		Mem->Free(pwData);
		return false;
	}

	// Order to get drive information
	outportb(Base + 6, uDisk ? 0xB0:0xA0);
	outportb(Base + 7, 0xEC);

	for(int iTry = 0; inportb(Base + PORT_ATA_STATUS) != 0x58; iTry++)
	{
		//CD drives refuse this command with an error. Anything else than a disk is ignored.
		if(iTry == 10 || (inportb(Base + PORT_ATA_STATUS) & (ATA_STATUS_BSY | ATA_STATUS_ERROR)) == ATA_STATUS_ERROR)
		{
			Mem->Free(pwData);
			return false; //Timed-out waiting on HD to become ready.
		}

		Sleep(50); //The drive is busy.
	}

    //Read the drive information
	for(int iByte = 0; iByte < 256; iByte++)
	{
		pwData[iByte] = inportw(Base);
	}

	this->bDma[uChannel & 1][uDisk & 1] = (pwData[49] & 0x0100) != 0; //It can do DMA.
	this->bLba48[uChannel & 1][uDisk & 1] = (pwData[83] & 0x0400) != 0;
	this->SetDiskInfo(pwData, pATADI);
	Mem->Free(pwData);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Fills in what the disk says about itself, which are 256 words.
void ATADisks::SetDiskInfo(const word *pwData, ATADISKINFO *pATADI)
{
	pATADI->bPresent = true;
	pATADI->uHeads = pwData[3];
	pATADI->uSectorsPerTrack = pwData[6];
	pATADI->uCylinders = pwData[1];
	pATADI->uBytesPerSector = pwData[5];
	//The size: words 60 and 61 with LBA, 100 to 103 with LBA48. The cylinders, heads and sectors only reach 8 GB.
	uint uSectors = pATADI->uCylinders * pATADI->uHeads * pATADI->uSectorsPerTrack;
	if(pwData[49] & 0x0200)
	{
		uSectors = (uint)pwData[60] | ((uint)pwData[61] << 16);
	}
	if(pwData[83] & 0x0400)
	{
		const ui64 uLba48 = (ui64)pwData[100] | ((ui64)pwData[101] << 16) | ((ui64)pwData[102] << 32) | ((ui64)pwData[103] << 48);
		uSectors = (uLba48 > 0xFFFFFFFFull) ? 0xFFFFFFFFu : (uint)uLba48; //Sectors have 32 bits: the first 2 TB.
	}
	pATADI->uSectors = uSectors;
	pATADI->uCapacity = (ui64)uSectors * SECTOR_SIZE;

	strncpy(pATADI->sModel, this->WordToText(pwData, 27, 46), sizeof(pATADI->sModel) - 1); //40 characters, and no room for the null.
	CleanWhiteSpaces(pATADI->sModel);

	strcpy(pATADI->sSerialNumber, this->WordToText(pwData, 10, 19));
	CleanWhiteSpaces(pATADI->sSerialNumber);

	strcpy(pATADI->sFirmwareRev, this->WordToText(pwData,23,26));
	CleanWhiteSpaces(pATADI->sFirmwareRev);

	/*
    printf("  Bytes/Index Gap: ");
    printf("%u\n", wATADI[7]>>8);
    printf("       Cylinders: ");
    printf("%-12u", wATADI[1]);
    printf("        Bytes/PLO: ");
    printf("%u\n", wATADI[8]&0xFF);
    printf("           Heads: ");
    printf("%-12u", wATADI[3] & 0xFF);
    printf("    Buffer Scheme: ");

    switch (wATADI[20]) {
	case 1:	    printf("Single Port Single Sector\n"); break;
	case 2:	    printf("Dual Port Multisector\n"); break;
	case 3:	    printf("Dual Port Multisector Cache\n"); break;
	default:    printf("Not specified\n"); break;
    }

    printf("     Bytes/Track: ");
    printf("%-12u", wATADI[4]);
    printf("    Sector Buffer: ");
    printf("%u", wATADI[21]);
    printf(" (");
    printf("%u", wATADI[21]/2);
    printf("Kb cache)\n");
    printf("    Bytes/Sector: ");
    printf("%-12u", wATADI[5]);
    printf("        Bytes/ECC: ");
    printf("%u\n", wATADI[22]);
    printf("   Sectors/Track: ");
    printf("%-12u", wATADI[6]);
    printf(" Sectors/Transfer: ");
    printf("%u", wATADI[47]);
    printf(" (READ command)\n");
    printf("       Bytes/ISG: ");
    printf("%-12u", wATADI[7]);
    printf("         Capacity: ");
    printf("%lu", ((uint) wATADI[1])*wATADI[3]*wATADI[6]/2048);
    printf("Mb (");
    printf("%lu", ((uint) wATADI[1])*wATADI[3]*wATADI[6]*SECTOR_SIZE);
    printf(" bytes)\n");
    printf("     Double Word: ");
    printf("%-12s", wATADI[48]?"Capable":"Not Capable");
    printf("  Defect Realloc.: ");
    printf("%s\n\n", wATADI[49]?"Yes":"No");
    printf("General Configuration\n\n");
    printf("         Sectoring: ");
    switch (wATADI[0] & 0x0006) {
	case 0x0000:    printf("%-15s", "Unavailable"); break;
	case 0x0002:    printf("%-15s", "Hard"); break;
	case 0x0004:    printf("%-15s", "Soft"); break;
    }

    printf("      Transfer Rate: ");
    switch (wATADI[0] & 0x0700) {
	case 0x0000:    printf("Unavailable\n"); break;
	case 0x0100:    printf("\xF3 5Mhz\n"); break;
	case 0x0200:    printf("> 5Mhz and \xF3 10Mhz\n"); break;
	case 0x0300:    printf("Unavailable\n"); break;
	case 0x0400:    printf("> 10Mhz\n"); break;
	case 0x0500:    printf("Unavailable\n"); break;
	case 0x0600:    printf("> 5Mhz to > 10Mhz (ZBR)\n"); break;
	case 0x0700:    printf("Unavailable\n"); break;
    }

    printf("          Encoding: ");
    switch (wATADI[0] & 0x0008) {
	case 0x0000:    printf("%-15s", "MFM"); break;
	case 0x0008:    printf("%-15s", "RLL"); break;
    }

    printf("   Rotational Speed: ");
    switch (wATADI[0] & 0x0800) {
	case 0x0000:    printf("< 0.5%% Tolerance\n"); break;
	case 0x0800:    printf("> 0.5%% Tolerance\n"); break;
    }

    printf("       Head Switch: ");
    switch (wATADI[0] & 0x0010) {
	case 0x0000:    printf("%-15s", "< 15\xE6s"); break;
	case 0x0010:    printf("%-15s", "> 15\xE6s"); break;
    }

    printf(" Data Strobe Offset: ");
    switch (wATADI[0] & 0x1000) {
	case 0x0000:    printf("Not available\n"); break;
	case 0x1000:    printf("Available\n"); break;
    }

    printf("   Spindle Control: ");
    switch (wATADI[0] & 0x0020) {
	case 0x0000:    printf("%-15s", "No"); break;
	case 0x0020:    printf("%-15s", "Yes"); break;
    }

    printf("       Track Offset: ");
    switch (wATADI[0] & 0x2000) {
	case 0x0000:    printf("Not available\n"); break;
	case 0x2000:    printf("Available\n"); break;
    }

    printf("             Media: ");
    switch (wATADI[0] & 0x00C0) {
	case 0x0000:    printf("%-15s", "Unavailable"); break;
	case 0x0040:    printf("%-15s", "Fixed"); break;
	case 0x0080:    printf("%-15s", "Removable"); break;
	case 0x00C0:    printf("%-15s", "Unavailable"); break;
    }

    printf("  Frmt Spd Tol. Gap: ");
    switch (wATADI[0] & 0x4000) {
	case 0x0000:    printf("Not required\n"); break;
	case 0x4000:    printf("Required\n"); break;
    }

    printf("                                             Recording: ");
    switch (wATADI[0] & 0x8000) {
	case 0x0000:    printf("Magnetic\n"); break;
	case 0x8000:    printf("Non-Magnetic\n"); break;
    }
	*/
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *ATADisks::WordToText(const word *pwData, int iStart, int iEnd)
{
    static char sText[SECTOR_SIZE];
	int iTextIndex = 0;

    for(int iDatIndex = iStart; iDatIndex <= iEnd; iDatIndex++)
	{
		sText[iTextIndex++] = (char) (pwData[iDatIndex] >> 8);
		sText[iTextIndex++] = (char) (pwData[iDatIndex] & 255);
    }

    sText[iTextIndex] = '\0';

    return sText;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the two disks that an IDE channel can have.
void ATADisks::FindDisks(word uChannel)
{
	const word Base = uChannel ? PORT_ATA_SECBASE : PORT_ATA_PRIBASE;
	ATACHANNELINFO *pChannel = &this->ADI.Channel[uChannel];

	outportb(Base + PORT_ATA_SECSTART, ATA_MAGIC_NUMBER);
	if(inportb(Base + PORT_ATA_SECSTART) != ATA_MAGIC_NUMBER)
	{
		return; //There is no controller.
	}
	for(uint uDisk = 0; uDisk < ATA_DISKS_PER_CHANNEL; uDisk++)
	{
		outportb(Base + PORT_ATA_DRIVE, uDisk ? 0xB0 : 0xA0);
		Sleep(10);
		if(!(inportb(Base + PORT_ATA_STATUS) & ATA_STATUS_DRDY))
		{
			continue;
		}
		pChannel->uMaxDisks = uDisk + 1; //Disk() only looks below this, also if the first one is not there.
		if(this->GetDiskInfo(uChannel, uDisk, &pChannel->Disk[uDisk]))
		{
			this->ADI.uDisks++;
			pChannel->uDisks++;
			pChannel->bPresent = true;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::Initialize(BootStatusMsg bootStatusMsg)
{
	IDE::Initialize(bootStatusMsg); //Also for CDDrive, which starts after this.

	//The IDE channels are always counted, with or without a controller, so that the others have the same numbers on every PC.
	memset(&this->ADI, 0, sizeof(ATAATTACHEDINFO));
	this->ADI.uMaxChannels = ATA_IDE_CHANNELS + ATA_OTHER_CHANNELS;
	this->ADI.uChannels = ATA_IDE_CHANNELS;
	this->ADI.Channel = (ATACHANNELINFO *) calloc(sizeof(ATACHANNELINFO), this->ADI.uMaxChannels);
	if(!this->ADI.Channel)
	{
		this->ADI.uChannels = 0;
		return false;
	}
	for(word uChannel = 0; uChannel < ATA_IDE_CHANNELS; uChannel++)
	{
		this->ADI.Channel[uChannel].Disk = (ATADISKINFO *) calloc(sizeof(ATADISKINFO), ATA_DISKS_PER_CHANNEL);
		if(!this->ADI.Channel[uChannel].Disk)
		{
			return false;
		}
		this->FindDisks(uChannel);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A channel for a disk that is not on IDE. The number of a channel that lost its disk is used again. Returns 0 if there is no room.
ushort ATADisks::AddOther(ATAKIND Kind, uint uNumber, const ATADISKINFO *pInfo)
{
	ushort uChannel = ATA_IDE_CHANNELS;
	while(uChannel < this->ADI.uChannels && this->ADI.Channel[uChannel].bPresent)
	{
		uChannel++;
	}
	if(uChannel >= this->ADI.uMaxChannels)
	{
		return 0;
	}
	ATACHANNELINFO *pChannel = &this->ADI.Channel[uChannel];
	if(!pChannel->Disk && !(pChannel->Disk = (ATADISKINFO *) calloc(sizeof(ATADISKINFO), ATA_DISKS_PER_CHANNEL)))
	{
		return 0;
	}
	pChannel->Disk[0] = *pInfo;
	pChannel->uDisks = 1;
	pChannel->uMaxDisks = 1;
	this->Others[uChannel - ATA_IDE_CHANNELS].Kind = Kind;
	this->Others[uChannel - ATA_IDE_CHANNELS].uNumber = uNumber;
	pChannel->bPresent = true;
	this->ADI.uDisks++;
	if(uChannel == this->ADI.uChannels)
	{
		this->ADI.uChannels++;
	}
	return uChannel;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ATADisks::AddSata(BootStatusMsg bootStatusMsg)
{
	uint uDisks = 0;
	for(uint uPort = 0; uPort < AHCI::PortCount() && uDisks < ATA_SATA_DISKS; uPort++)
	{
		if(AHCI::IsCDDrive(uPort))
		{
			continue; //For CDDrive.
		}
		ATADISKINFO Info;
		memset(&Info, 0, sizeof(Info));
		this->SetDiskInfo(AHCI::Identity(uPort), &Info);
		if(!this->AddOther(ATA_KIND_SATA, uPort, &Info))
		{
			bootStatusMsg(BMS_FAIL, "Not enough memory for a SATA disk.");
			return;
		}
		uDisks++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ATADisks::AddNvme(BootStatusMsg bootStatusMsg)
{
	for(uint uDisk = 0; uDisk < NVMe::DiskCount(); uDisk++)
	{
		if(!this->AddOther(ATA_KIND_NVME, uDisk, NVMe::Info(uDisk)))
		{
			bootStatusMsg(BMS_FAIL, "Not enough memory for an NVMe disk.");
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ushort ATADisks::OtherChannel(ATAKIND Kind, uint uNumber)
{
	for(ushort uChannel = ATA_IDE_CHANNELS; uChannel < this->ADI.uChannels; uChannel++)
	{
		if(this->ADI.Channel[uChannel].bPresent && this->Kind(uChannel) == Kind && this->Others[uChannel - ATA_IDE_CHANNELS].uNumber == uNumber)
		{
			return uChannel;
		}
	}
	return 0;
}

void ATADisks::RemoveOther(ATAKIND Kind, uint uNumber)
{
	const ushort uChannel = this->OtherChannel(Kind, uNumber);
	if(uChannel)
	{
		ATACHANNELINFO *pChannel = &this->ADI.Channel[uChannel];
		pChannel->bPresent = false;
		pChannel->uDisks = 0;
		pChannel->uMaxDisks = 0;
		memset(&pChannel->Disk[0], 0, sizeof(ATADISKINFO));
		this->ADI.uDisks--;
	}
}

ATAKIND ATADisks::Kind(ushort uChannel)
{
	return (uChannel >= ATA_IDE_CHANNELS && uChannel < this->ADI.uChannels) ? this->Others[uChannel - ATA_IDE_CHANNELS].Kind : ATA_KIND_IDE;
}

//Transfer() for the disks that are not on IDE.
bool ATADisks::OtherTransfer(word uChannel, uint uStartSector, uint uSectorCount, byte *pOut, const byte *pIn)
{
	if(!this->Disk(uChannel, 0))
	{
		return false;
	}
	const uint uNumber = this->Others[uChannel - ATA_IDE_CHANNELS].uNumber;
	switch(this->Kind(uChannel))
	{
		case ATA_KIND_NVME:
			return NVMe::Transfer(uNumber, uStartSector, uSectorCount, pOut, pIn);
		case ATA_KIND_USB:
			return UsbDisks::Transfer(uNumber, uStartSector, uSectorCount, pOut, pIn);
		case ATA_KIND_SYNTHETIC:
			return SyntheticDisks::Transfer(uNumber, uStartSector, uSectorCount, pOut, pIn);
		default:
			return AHCI::Transfer(uNumber, uStartSector, uSectorCount, pOut, pIn);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Runs a command that moves no data, and waits until it is done.
bool ATADisks::SimpleCommand(word uChannel, uchar uDisk, uchar uCommand)
{
	if(uChannel >= ATA_IDE_CHANNELS)
	{
		return this->Kind(uChannel) == ATA_KIND_SATA && this->Disk(uChannel, 0) && AHCI::Command(this->Others[uChannel - ATA_IDE_CHANNELS].uNumber, uCommand, ATA_FLUSH_TIMEOUT);
	}
	const word Base = uChannel ? PORT_ATA_SECBASE : PORT_ATA_PRIBASE;
	if(!this->WaitOnChannel(Base) || !this->SelectSectors(Base, uDisk, 0, 0, false))
	{
		return false;
	}
	outportb(Base + PORT_ATA_COMMAND, uCommand);
	this->ShortDelay(Base);
	return IDE::Wait(Base, 0, ATA_FLUSH_TIMEOUT) && !(inportb(Base + PORT_ATA_STATUS) & (ATA_STATUS_ERROR | ATA_STATUS_DF));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ATADisks::Finish(bool bStop)
{
	for(ushort uChannel = 0; uChannel < this->ADI.uChannels; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < ATA_DISKS_PER_CHANNEL; uDisk++)
		{
			const ATADISKINFO *pDisk = this->Disk(uChannel, uDisk);
			if(!pDisk)
			{
				continue;
			}
			const ATAKIND Kind = this->Kind(uChannel);
			if(Kind == ATA_KIND_NVME || Kind == ATA_KIND_USB || Kind == ATA_KIND_SYNTHETIC)
			{
				const uint uNumber = this->Others[uChannel - ATA_IDE_CHANNELS].uNumber;
				if(!(Kind == ATA_KIND_NVME ? NVMe::Flush(uNumber) : Kind == ATA_KIND_USB ? UsbDisks::Finish(uNumber, bStop) : SyntheticDisks::Finish(uNumber)))
				{
					Serial->Log("ATA: the disk on channel %u did not confirm that it has written everything.", (uint)uChannel);
				}
				continue;
			}
			if(!this->SimpleCommand(uChannel, uDisk, (pDisk->uSectors > ATA_LBA28_SECTORS) ? ATA_FLUSH_EXT : ATA_FLUSH))
			{
				Serial->Log("ATA: disk %u on channel %u did not confirm that it has written everything.", (uint)uDisk, (uint)uChannel);
			}
			if(bStop)
			{
				(void)this->SimpleCommand(uChannel, uDisk, ATA_STANDBY); //Else it has to stop in an emergency, when it loses its power. VirtualBox answers with a wrong status.
			}
		}
	}
	NVMe::Stop();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ushort ATADisks::ChannelCount(void)
{
	return this->ADI.uChannels;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ATADisks::GetChannelInfo(ushort uChannel, SYSCHANNELINFO *pOut)
{
	if(uChannel >= this->ADI.uChannels)
	{
		return false;
	}
	pOut->uDisks = this->ADI.Channel[uChannel].uDisks;
	pOut->uMaxDisks = this->ADI.Channel[uChannel].uMaxDisks;
	pOut->bPresent = this->ADI.Channel[uChannel].bPresent;
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ATADISKINFO *ATADisks::Disk(ushort uChannel, ushort uDisk)
{
	if(uChannel < this->ADI.uChannels)
	{
		if(this->ADI.Channel[uChannel].bPresent)
		{
			if(uDisk < this->ADI.Channel[uChannel].uMaxDisks)
			{
				if(this->ADI.Channel[uChannel].Disk[uDisk].bPresent)
				{
					return &this->ADI.Channel[uChannel].Disk[uDisk];
				}
			}
		}
	}
	return NULL;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

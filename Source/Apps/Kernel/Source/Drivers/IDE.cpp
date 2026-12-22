////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IDE_CPP_
#define _IDE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Interrupts, waits and bus master DMA of the two IDE channels. See IDE.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "ATADisks.h"
#include "IDE.h"
#include "PCI.h"
#include "SerialPort.h"
#include "Timer.H"

#include "../Core/IRQ.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Ports.h"
#include "../Core/Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONTROL_PRIMARY		0x3F6	//Device control: bit 1 (nIEN) set stops the interrupts of the drives.
#define CONTROL_SECONDARY	0x376

#define DMA_TIMEOUT			10000	//Milliseconds. A busy or sleeping disk can take several seconds.
#define SPIN_READS			256		//Status reads before a thread waits, a few microseconds.
#define WAIT_SLICE			5		//Milliseconds to wait for an interrupt before the status is read again.
#define SILENT_WAITS		20		//Waits that ended without any interrupt, after which the channel is only polled.

//Bus master registers, from the I/O range in BAR 4: 8 bytes for each channel.
#define BM_COMMAND			0
#define BM_STATUS			2
#define BM_TABLE			4
#define BM_START			0x01
#define BM_TO_MEMORY		0x08	//The controller writes memory: reads from the drive.
#define BM_ACTIVE			0x01
#define BM_ERROR			0x02
#define BM_INTERRUPT		0x04	//Write 1 to clear this and BM_ERROR.

#define PRD_LAST			0x8000

#define BARRIER()			__asm__ __volatile__ ("" : : : "memory") //Port writes in Ports.h do not order memory.

struct CHANNEL {
	ushort uBase;
	ushort uBusMaster;				//0 without DMA.
	bool bInterrupts;				//False if the channel never interrupted, then it is polled.
	volatile uint uInterrupts;
	uint uSilentWaits;
	WAITQUEUE Queue;
};

struct PRDENTRY {					//One piece of memory for the controller. It must not cross 64 KB.
	uint uAddress;
	ushort uBytes;					//0 is 64 KB.
	ushort uFlags;
};

static CHANNEL gChannels[IDE_CHANNELS];
static byte *gDmaBuffer;			//64 KB, which do not cross a multiple of 64 KB. The kernel maps memory 1:1.
static volatile PRDENTRY *gDmaTable;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reading the status lets go of the interrupt line, so the next interrupt can come.
//This runs without the kernel lock, at the same time as the thread that uses the channel on another CPU, and needs no lock of its own: only this
//	changes uInterrupts, and the status can be read at any time. If the interrupt is late, and this read takes the interrupt of the next command
//	too, then the wake comes after the read, so WaitFor() looks again.
static void Interrupted(CHANNEL *pChannel)
{
	(void)inportb(pChannel->uBase + PORT_ATA_STATUS);
	pChannel->uInterrupts++;
	Scheduler::WakeAll(&pChannel->Queue);
}

static void PrimaryIrq(struct regs *r)
{
	Interrupted(&gChannels[0]);
}

static void SecondaryIrq(struct regs *r)
{
	Interrupted(&gChannels[1]);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FindBusMaster(void)
{
	PCIDEVICE Controller;
	if(!PCI::FindClass(0x01, 0x01, &Controller))
	{
		return;
	}
	//Bit 7: it can be bus master. Bits 0 and 2: a channel uses ports of its own instead of the usual ones, and its
	//	interrupts work differently. Then only the usual way without DMA is used.
	const byte uInterface = PCI::Interface(&Controller);
	if(!(uInterface & 0x80) || (uInterface & 0x05) || !(Controller.uBars[4] & 1))
	{
		Serial->Log("IDE: no bus master DMA (interface 0x%X).", uInterface);
		return;
	}
	const ushort uBusMaster = Controller.uBars[4] & 0xFFFC;

	//Twice the size, so that it can start at a multiple of 64 KB.
	byte *pBlock = (byte *)malloc(IDE_DMA_BYTES * 2);
	byte *pTable = (byte *)malloc(16);
	if(!pBlock || !pTable)
	{
		if(pBlock) //free(NULL) stops the kernel.
		{
			free(pBlock);
		}
		if(pTable)
		{
			free(pTable);
		}
		return;
	}
	gDmaBuffer = (byte *)(((uintptr_t)pBlock + IDE_DMA_BYTES - 1) & ~(uintptr_t)(IDE_DMA_BYTES - 1));
	gDmaTable = (volatile PRDENTRY *)(((uintptr_t)pTable + 7) & ~(uintptr_t)7);

	PCI::Enable(&Controller, PCI_COMMAND_IO | PCI_COMMAND_BUSMASTER);
	gChannels[0].uBusMaster = uBusMaster;
	gChannels[1].uBusMaster = uBusMaster + 8;
	Serial->Log("IDE: bus master DMA at port 0x%X, %X:%X.", uBusMaster, Controller.uVendor, Controller.uDeviceId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IDE::Initialize(BootStatusMsg bootStatusMsg)
{
	gChannels[0].uBase = PORT_ATA_PRIBASE;
	gChannels[1].uBase = PORT_ATA_SECBASE;
	for(uint uChannel = 0; uChannel < IDE_CHANNELS; uChannel++)
	{
		const int iIrq = 14 + uChannel;
		gChannels[uChannel].bInterrupts = !IRQ_InUse(iIrq);
		if(gChannels[uChannel].bInterrupts)
		{
			IRQ_Install_Handler(iIrq, uChannel ? "IDE channel 1" : "IDE channel 0", uChannel ? SecondaryIrq : PrimaryIrq, false);
		}
	}
	outportb(CONTROL_PRIMARY, 0x00);
	outportb(CONTROL_SECONDARY, 0x00);
	FindBusMaster();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waits until pDone() says so. The queue generation is read before the condition, so that an interrupt in between
//	ends the wait at once.
static bool WaitFor(CHANNEL *pChannel, bool (*pDone)(CHANNEL *pChannel, uint uArgument), uint uArgument, uint uTimeout)
{
	const uint uStart = GetTickCount();
	for(uint uRead = 0; ; uRead++)
	{
		const uint uSeen = pChannel->Queue.uGeneration;
		if(pDone(pChannel, uArgument))
		{
			return true;
		}
		if(GetTickCount() - uStart > uTimeout)
		{
			return pDone(pChannel, uArgument); //A virtual machine can stand still between the two lines above, and the disk was done meanwhile.
		}
		if(uRead < SPIN_READS || !pChannel->bInterrupts || !Scheduler::CanWait())
		{
			continue;
		}

		const uint uInterrupts = pChannel->uInterrupts;
		if(Scheduler::Wait(&pChannel->Queue, uSeen, WAIT_SLICE, false) == WAKE_TIMEOUT
			&& pChannel->uInterrupts == 0 && uInterrupts == 0 && ++pChannel->uSilentWaits >= SILENT_WAITS)
		{
			pChannel->bInterrupts = false;
			Serial->Log("IDE: channel %u never interrupted, polling instead.", (uint)(pChannel - gChannels));
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool StatusDone(CHANNEL *pChannel, uint uMask)
{
	const uchar uStatus = inportb(pChannel->uBase + PORT_ATA_STATUS);
	return !(uStatus & ATA_STATUS_BSY) && (uMask == 0 || (uStatus & uMask));
}

bool IDE::Wait(ushort uBase, uchar uMask, uint uTimeout)
{
	return WaitFor(&gChannels[(uBase == PORT_ATA_SECBASE) ? 1 : 0], StatusDone, uMask, uTimeout);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IDE::HasDma(uint uChannel)
{
	return uChannel < IDE_CHANNELS && gChannels[uChannel].uBusMaster != 0;
}

byte *IDE::DmaBuffer(void)
{
	return gDmaBuffer;
}

static bool DmaDone(CHANNEL *pChannel, uint uArgument)
{
	const uchar uStatus = inportb(pChannel->uBusMaster + BM_STATUS);
	return (uStatus & (BM_INTERRUPT | BM_ERROR)) || !(uStatus & BM_ACTIVE);
}

bool IDE::DmaCommand(uint uChannel, uchar uCommand, bool bToDrive, uint uBytes)
{
	CHANNEL *pChannel = &gChannels[uChannel];
	const ushort uBusMaster = pChannel->uBusMaster;
	const uchar uDirection = bToDrive ? 0 : BM_TO_MEMORY;

	gDmaTable->uAddress = DeviceAddress(gDmaBuffer);
	gDmaTable->uBytes = (uBytes >= IDE_DMA_BYTES) ? 0 : uBytes;
	gDmaTable->uFlags = PRD_LAST;
	BARRIER(); //The table and the data must be in memory before the controller starts.

	outportb(uBusMaster + BM_COMMAND, 0);
	outportb(uBusMaster + BM_STATUS, inportb(uBusMaster + BM_STATUS) | BM_INTERRUPT | BM_ERROR);
	outportl(uBusMaster + BM_TABLE, DeviceAddress(gDmaTable));
	outportb(uBusMaster + BM_COMMAND, uDirection);
	outportb(pChannel->uBase + PORT_ATA_COMMAND, uCommand);
	outportb(uBusMaster + BM_COMMAND, uDirection | BM_START);

	const ui64 uStart = GetMicroseconds();
	const uint uInterrupts = pChannel->uInterrupts;
	const bool bDone = WaitFor(pChannel, DmaDone, 0, DMA_TIMEOUT);

	outportb(uBusMaster + BM_COMMAND, uDirection); //Stop.
	const uchar uStatus = inportb(uBusMaster + BM_STATUS);
	outportb(uBusMaster + BM_STATUS, uStatus | BM_INTERRUPT | BM_ERROR);
	BARRIER(); //Read the data only after this.

	const bool bReady = bDone && !(uStatus & BM_ERROR) && IDE::Wait(pChannel->uBase, 0, ATA_TIMEOUT);
	const uchar uDriveStatus = inportb(pChannel->uBase + PORT_ATA_STATUS);
	if(!bReady || (uDriveStatus & (ATA_STATUS_ERROR | ATA_STATUS_DF)))
	{
		Serial->Log("IDE: DMA command 0x%x, %u bytes, failed after %u ms: %s, bus master 0x%x, drive 0x%x, %u interrupts.", (uint)uCommand, uBytes,
			(uint)((GetMicroseconds() - uStart) / 1000), bDone ? "ended" : "no end", (uint)uStatus, (uint)uDriveStatus,
			pChannel->uInterrupts - uInterrupts);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

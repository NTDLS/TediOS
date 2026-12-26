////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PCI_CPP_
#define _PCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds devices on the PCI bus. See PCI.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Core/Locks.h"
#include "../Core/Paging.H"
#include "../Core/Ports.h"

#include "PCI.h"
#include "Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PCI_ADDRESS		0xCF8
#define PCI_DATA		0xCFC
#define PCI_CLASS_BRIDGE	0x0604	//To another PCI bus.
#define PCI_COMMAND_NO_IRQ	0x0400u	//Not the interrupt line, a BIOS can leave it like that.
#define PCI_STATUS_CAPABILITIES	0x00100000u
#define PCI_MSI_ENABLE		0x00010000u
#define PCI_MSI_COUNT		0x00700000u	//How many messages it can use: one, if these are 0.
#define PCI_MSI_64_BITS		0x00800000u	//The address has 64 bits, so the data is one register later.
#define PCI_MSI_MASKS		0x01000000u
#define PCI_MSI_ADDRESS		0xFEE00000u	//Of the local APICs.
#define PCI_MSIX_ENABLE		0x80000000u
#define PCI_MSIX_ALL_OFF	0x40000000u
#define PCI_MSIX_BAR		7u			//The memory range with the messages, the rest of that register is where they are in it.
#define PCI_MSIX_MASKED		1u
#define PCI_BUSES		8	//These are always searched, and more if a bridge leads there. Scanning all 256 is slow on old systems.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static KLOCK gPciLock;	//Between the two ports, no other CPU may use them.

void PCI::Initialize(void)
{
	KLock_Init(&gPciLock, "PCI", LOCK_RANK_PCI);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadAt(byte uBus, byte uDevice, byte uFunction, byte uOffset)
{
	const uint uFlags = KLock_Acquire(&gPciLock);
	outportl(PCI_ADDRESS, 0x80000000u | ((uint)uBus << 16) | ((uint)uDevice << 11) | ((uint)uFunction << 8) | (uOffset & 0xFC));
	const uint uValue = inportl(PCI_DATA);
	KLock_Release(&gPciLock, uFlags);
	return uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint PCI::Read(const PCIDEVICE *pDevice, byte uOffset)
{
	return ReadAt(pDevice->uBus, pDevice->uDevice, pDevice->uFunction, uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PCI::Write(const PCIDEVICE *pDevice, byte uOffset, uint uValue)
{
	const uint uFlags = KLock_Acquire(&gPciLock);
	outportl(PCI_ADDRESS, 0x80000000u | ((uint)pDevice->uBus << 16) | ((uint)pDevice->uDevice << 11)
		| ((uint)pDevice->uFunction << 8) | (uOffset & 0xFC));
	outportl(PCI_DATA, uValue);
	KLock_Release(&gPciLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Fills pOut with what PCI.h displays of the device.
static void Describe(uint uBus, uint uDevice, uint uFunction, PCIDEVICE *pOut)
{
	const uint uId = ReadAt(uBus, uDevice, uFunction, 0x00);
	pOut->uBus = uBus;
	pOut->uDevice = uDevice;
	pOut->uFunction = uFunction;
	pOut->uVendor = uId & 0xFFFF;
	pOut->uDeviceId = uId >> 16;
	const uint uClass = ReadAt(uBus, uDevice, uFunction, 0x08);
	pOut->uClass = uClass >> 24;
	pOut->uSubClass = (uClass >> 16) & 0xFF;
	for(uint uBar = 0; uBar < 6; uBar++)
	{
		pOut->uBars[uBar] = ReadAt(uBus, uDevice, uFunction, 0x10 + uBar * 4);
	}
	pOut->uInterrupt = ReadAt(uBus, uDevice, uFunction, 0x3C) & 0xFF;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Calls pMatch for each device until it has returned true for uMaxCount devices after the first uSkip, and writes those. Returns how many.
static uint FindDevices(bool (*pMatch)(uint uId, uint uClass, const void *pContext), const void *pContext, PCIDEVICE *pOut, uint uMaxCount, uint uSkip)
{
	uint uCount = 0;
	uint uBuses = PCI_BUSES;
	for(uint uBus = 0; uBus < uBuses; uBus++)
	{
		for(uint uDevice = 0; uDevice < 32; uDevice++)
		{
			for(uint uFunction = 0; uFunction < 8; uFunction++)
			{
				const uint uId = ReadAt(uBus, uDevice, uFunction, 0x00);
				if((uId & 0xFFFF) == 0xFFFF)
				{
					if(uFunction == 0)
					{
						break; //No device here at all.
					}
					continue;
				}
				const uint uClass = ReadAt(uBus, uDevice, uFunction, 0x08);
				if((uClass >> 16) == PCI_CLASS_BRIDGE)
				{
					const uint uBehind = (ReadAt(uBus, uDevice, uFunction, 0x18) >> 8) & 0xFF; //Always a higher number than its own bus.
					uBuses = (uBehind >= uBuses) ? uBehind + 1 : uBuses;
				}
				if(pMatch(uId, uClass, pContext))
				{
					if(uSkip > 0)
					{
						uSkip--;
					}
					else{
						Describe(uBus, uDevice, uFunction, &pOut[uCount++]);
						if(uCount == uMaxCount)
						{
							return uCount;
						}
					}
				}

				//Only look at the other functions if the device has them.
				if(uFunction == 0 && !(ReadAt(uBus, uDevice, 0, 0x0C) & 0x00800000u))
				{
					break;
				}
			}
		}
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct IDMATCH {
	ushort uVendor;
	const ushort *pDeviceIds;
};

static bool MatchId(uint uId, uint uClass, const void *pContext)
{
	const IDMATCH *pFind = (const IDMATCH *)pContext;
	if((uId & 0xFFFF) != pFind->uVendor)
	{
		return false;
	}
	for(const ushort *pId = pFind->pDeviceIds; *pId; pId++)
	{
		if((uId >> 16) == *pId)
		{
			return true;
		}
	}
	return false;
}

bool PCI::Find(ushort uVendor, const ushort *pDeviceIds, PCIDEVICE *pOut)
{
	IDMATCH Find = {uVendor, pDeviceIds};
	return FindDevices(MatchId, &Find, pOut, 1, 0) == 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MatchClass(uint uId, uint uClass, const void *pContext)
{
	return (uClass >> 16) == *(const uint *)pContext;
}

bool PCI::FindClass(byte uClass, byte uSubClass, PCIDEVICE *pOut, uint uSkip)
{
	const uint uWanted = ((uint)uClass << 8) | uSubClass;
	return FindDevices(MatchClass, &uWanted, pOut, 1, uSkip) == 1;
}

static bool MatchAll(uint uId, uint uClass, const void *pContext)
{
	return true;
}

uint PCI::List(PCIDEVICE *pOut, uint uMaxCount)
{
	return FindDevices(MatchAll, NULL, pOut, uMaxCount, 0);
}

byte PCI::Interface(const PCIDEVICE *pDevice)
{
	return (PCI::Read(pDevice, 0x08) >> 8) & 0xFF;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint PCI::IOBase(const PCIDEVICE *pDevice)
{
	for(uint uBar = 0; uBar < 6; uBar++)
	{
		if(pDevice->uBars[uBar] & 1)
		{
			return pDevice->uBars[uBar] & 0xFFFC;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The physical address of a memory range, or 0 if it is for I/O ports, or not there.
static uintptr_t MemoryAt(const PCIDEVICE *pDevice, uint uBar)
{
	const uint uLow = (uBar < 6) ? pDevice->uBars[uBar] : 0;
	if((uLow & 1) || !uLow)
	{
		return 0;
	}
	const bool b64Bits = ((uLow & 6) == 4 && uBar < 5); //The next one has the upper half.
	return (uLow & ~0xFu) | (b64Bits ? (uintptr_t)pDevice->uBars[uBar + 1] << 32 : 0);
}

uintptr_t PCI::MemoryBase(const PCIDEVICE *pDevice)
{
	for(uint uBar = 0; uBar < 6; uBar++)
	{
		if(MemoryAt(pDevice, uBar))
		{
			return MemoryAt(pDevice, uBar);
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

byte PCI::Irq(const PCIDEVICE *pDevice)
{
	return (pDevice->uInterrupt >= 1 && pDevice->uInterrupt <= 15 && pDevice->uInterrupt != 2) ? pDevice->uInterrupt : 0xFF;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PCI::Enable(const PCIDEVICE *pDevice, ushort uCommandBits)
{
	const uint uValue = PCI::Read(pDevice, 0x04);
	PCI::Write(pDevice, 0x04, (uValue & 0xFFFF & ~PCI_COMMAND_NO_IRQ) | uCommandBits); //The upper half is the status, writing 0 there keeps it.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

byte PCI::Capability(const PCIDEVICE *pDevice, byte uId)
{
	if(!(PCI::Read(pDevice, 0x04) & PCI_STATUS_CAPABILITIES))
	{
		return 0;
	}
	byte uOffset = PCI::Read(pDevice, 0x34) & 0xFC;
	for(uint uTry = 0; uOffset >= 0x40 && uTry < 48; uTry++) //They are a list, and there is no room for more.
	{
		const uint uValue = PCI::Read(pDevice, uOffset);
		if((uValue & 0xFF) == uId)
		{
			return uOffset;
		}
		uOffset = (uValue >> 8) & 0xFC;
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PCI::PowerOn(const PCIDEVICE *pDevice)
{
	const byte uPower = PCI::Capability(pDevice, PCI_CAP_POWER);
	if(uPower)
	{
		const uint uValue = PCI::Read(pDevice, uPower + 4);
		if(uValue & 3) //Not D0. It can forget its addresses when it wakes.
		{
			PCI::Write(pDevice, uPower + 4, uValue & ~3u);
			Sleep(20);
			for(uint uBar = 0; uBar < 6; uBar++)
			{
				PCI::Write(pDevice, 0x10 + uBar * 4, pDevice->uBars[uBar]);
			}
			PCI::Write(pDevice, 0x3C, (PCI::Read(pDevice, 0x3C) & ~0xFFu) | pDevice->uInterrupt);
		}
	}
	const byte uExpress = PCI::Capability(pDevice, PCI_CAP_EXPRESS);
	if(uExpress)
	{
		PCI::Write(pDevice, uExpress + 0x10, PCI::Read(pDevice, uExpress + 0x10) & 0xFFFF & ~3u); //Link control: no L0s and L1.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PCI::EnableMsi(const PCIDEVICE *pDevice, uint uApicId, uint uVector)
{
	const byte uMsi = PCI::Capability(pDevice, PCI_CAP_MSI);
	if(!uMsi || uApicId > 0xFF)
	{
		return false;
	}
	uint uControl = PCI::Read(pDevice, uMsi) & ~(PCI_MSI_ENABLE | PCI_MSI_COUNT);
	PCI::Write(pDevice, uMsi, uControl); //Off while it is changed.
	const bool b64Bits = (uControl & PCI_MSI_64_BITS) != 0;
	const byte uData = uMsi + (b64Bits ? 12 : 8);
	PCI::Write(pDevice, uMsi + 4, PCI_MSI_ADDRESS | (uApicId << 12));
	if(b64Bits)
	{
		PCI::Write(pDevice, uMsi + 8, 0);
	}
	PCI::Write(pDevice, uData, (PCI::Read(pDevice, uData) & 0xFFFF0000u) | uVector); //Fixed, on the edge.
	if(uControl & PCI_MSI_MASKS)
	{
		PCI::Write(pDevice, uData + 4, PCI::Read(pDevice, uData + 4) & ~1u);
	}
	PCI::Write(pDevice, uMsi, uControl | PCI_MSI_ENABLE);
	return (PCI::Read(pDevice, uMsi) & PCI_MSI_ENABLE) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool PCI::EnableMsiX(const PCIDEVICE *pDevice, uint uApicId, uint uVector)
{
	const byte uMsiX = PCI::Capability(pDevice, PCI_CAP_MSIX);
	if(!uMsiX || uApicId > 0xFF)
	{
		return false;
	}
	const uint uPlace = PCI::Read(pDevice, uMsiX + 4);
	const uintptr_t uRange = MemoryAt(pDevice, uPlace & PCI_MSIX_BAR);
	volatile uint *pMessage = uRange ? (volatile uint *)Paging_MapRegisters(uRange + (uPlace & ~PCI_MSIX_BAR)) : NULL;
	if(!pMessage)
	{
		return false;
	}
	const uint uControl = PCI::Read(pDevice, uMsiX) & ~(PCI_MSIX_ENABLE | PCI_MSIX_ALL_OFF);
	PCI::Write(pDevice, uMsiX, uControl | PCI_MSIX_ENABLE | PCI_MSIX_ALL_OFF); //Some devices only let go of the messages when it is on.
	const uint uCount = ((uControl >> 16) & 0x7FF) + 1;
	const uint uOnPage = (MEMORY_PAGE_SIZE - (uRange + (uPlace & ~PCI_MSIX_BAR)) % MEMORY_PAGE_SIZE) / 16;
	for(uint uIndex = 1; uIndex < uCount && uIndex < uOnPage; uIndex++)
	{
		pMessage[uIndex * 4 + 3] |= PCI_MSIX_MASKED; //Nobody has set the others. The BIOS can have used them.
	}
	pMessage[0] = PCI_MSI_ADDRESS | (uApicId << 12);
	pMessage[1] = 0;
	pMessage[2] = uVector; //Fixed, on the edge.
	pMessage[3] &= ~PCI_MSIX_MASKED;
	(void)pMessage[3];
	PCI::Write(pDevice, uMsiX, uControl | PCI_MSIX_ENABLE);
	return (PCI::Read(pDevice, uMsiX) & PCI_MSIX_ENABLE) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

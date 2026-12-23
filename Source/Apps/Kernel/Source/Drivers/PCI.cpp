////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PCI_CPP_
#define _PCI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds devices on the PCI bus. See PCI.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Core/Ports.h"

#include "PCI.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PCI_ADDRESS		0xCF8
#define PCI_DATA		0xCFC
#define PCI_CLASS_BRIDGE	0x0604	//To another PCI bus.
#define PCI_BUSES		8	//These are always searched, and more if a bridge leads there. Scanning all 256 is slow on old systems.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadAt(byte uBus, byte uDevice, byte uFunction, byte uOffset)
{
	outportl(PCI_ADDRESS, 0x80000000u | ((uint)uBus << 16) | ((uint)uDevice << 11) | ((uint)uFunction << 8) | (uOffset & 0xFC));
	return inportl(PCI_DATA);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint PCI::Read(const PCIDEVICE *pDevice, byte uOffset)
{
	return ReadAt(pDevice->uBus, pDevice->uDevice, pDevice->uFunction, uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PCI::Write(const PCIDEVICE *pDevice, byte uOffset, uint uValue)
{
	outportl(PCI_ADDRESS, 0x80000000u | ((uint)pDevice->uBus << 16) | ((uint)pDevice->uDevice << 11)
		| ((uint)pDevice->uFunction << 8) | (uOffset & 0xFC));
	outportl(PCI_DATA, uValue);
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
//Calls bMatch for each device until it returns true. Returns false if none matched.
static bool FindDevice(bool (*pMatch)(uint uId, uint uClass, const void *pContext), const void *pContext, PCIDEVICE *pOut)
{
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
					Describe(uBus, uDevice, uFunction, pOut);
					return true;
				}

				//Only look at the other functions if the device has them.
				if(uFunction == 0 && !(ReadAt(uBus, uDevice, 0, 0x0C) & 0x00800000u))
				{
					break;
				}
			}
		}
	}
	return false;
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
	return FindDevice(MatchId, &Find, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MatchClass(uint uId, uint uClass, const void *pContext)
{
	return (uClass >> 16) == *(const uint *)pContext;
}

bool PCI::FindClass(byte uClass, byte uSubClass, PCIDEVICE *pOut)
{
	const uint uWanted = ((uint)uClass << 8) | uSubClass;
	return FindDevice(MatchClass, &uWanted, pOut);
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

byte PCI::Irq(const PCIDEVICE *pDevice)
{
	return (pDevice->uInterrupt >= 1 && pDevice->uInterrupt <= 15 && pDevice->uInterrupt != 2) ? pDevice->uInterrupt : 0xFF;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PCI::Enable(const PCIDEVICE *pDevice, ushort uCommandBits)
{
	const uint uValue = PCI::Read(pDevice, 0x04);
	PCI::Write(pDevice, 0x04, (uValue & 0xFFFF) | uCommandBits); //The upper half is the status, writing 0 there keeps it.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

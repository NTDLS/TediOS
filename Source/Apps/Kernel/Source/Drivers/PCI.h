////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PCI_H_
#define _PCI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds devices on the PCI bus, with configuration mechanism 1 (ports 0xCF8 and 0xCFC).
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PCI_COMMAND_IO			0x0001
#define PCI_COMMAND_MEMORY		0x0002
#define PCI_COMMAND_BUSMASTER	0x0004

#define PCI_CAP_POWER			0x01
#define PCI_CAP_MSI				0x05
#define PCI_CAP_EXPRESS			0x10
#define PCI_CAP_MSIX			0x11

typedef struct _tag_PCI_Device {
	byte uBus;
	byte uDevice;
	byte uFunction;
	byte uInterrupt;		//The IRQ that the BIOS assigned, 0xFF if none.
	ushort uVendor;
	ushort uDeviceId;
	byte uClass;
	byte uSubClass;
	ushort uReserved;
	uint uBars[6];
} PCIDEVICE;

namespace PCI {
	void Initialize(void);	//Before all others.
	uint Read(const PCIDEVICE *pDevice, byte uOffset);	//32 bits, uOffset must be a multiple of 4.
	void Write(const PCIDEVICE *pDevice, byte uOffset, uint uValue);

	//Finds the first device with this vendor and one of the device ids, which ends with 0. Returns false if there is none.
	bool Find(ushort uVendor, const ushort *pDeviceIds, PCIDEVICE *pOut);
	//Finds a device of a kind, like 0x01 0x01 for an IDE controller: the first, or the one after uSkip others. Returns false if there is none.
	bool FindClass(byte uClass, byte uSubClass, PCIDEVICE *pOut, uint uSkip = 0);
	uint List(PCIDEVICE *pOut, uint uMaxCount);	//All devices, up to uMaxCount. Returns how many it wrote.
	byte Interface(const PCIDEVICE *pDevice); //The "programming interface", which says more about the kind.

	uint IOBase(const PCIDEVICE *pDevice);	//The first I/O port range, or 0.
	uintptr_t MemoryBase(const PCIDEVICE *pDevice);	//The physical address of the first memory range, or 0.
	byte Irq(const PCIDEVICE *pDevice);		//The interrupt line that the BIOS assigned, or 0xFF.
	void Enable(const PCIDEVICE *pDevice, ushort uCommandBits);
	byte Capability(const PCIDEVICE *pDevice, byte uId);	//Where the registers of a capability are, like PCI_CAP_POWER. 0 if the device does not have it.
	//For PCI Express, before Enable(): wakes the device, and forbids it to turn off its connection when it is idle, which some devices do not survive.
	void PowerOn(const PCIDEVICE *pDevice);
	//Message signaled interrupts: the device does not use its interrupt line anymore, but writes to an address that belongs to the local APIC of a CPU.
	//	uVector is from IRQ_AllocateVector(). Returns false if the device can not do that.
	bool EnableMsi(const PCIDEVICE *pDevice, uint uApicId, uint uVector);
	//The newer kind of them, MSI-X, which can have a message for each queue of the device. This only sets the first. Before the first process, because the
	//	messages are in registers of the device: see Paging_MapRegisters().
	bool EnableMsiX(const PCIDEVICE *pDevice, uint uApicId, uint uVector);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

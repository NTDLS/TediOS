////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IOAPIC_CPP_
#define _IOAPIC_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the I/O APICs from the ACPI tables, see IoApic.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Acpi.h"
#include "IRQ.H"
#include "Paging.H"
#include "Scheduler.h"
#include "Smp.h"
#include "System.h"

#include "../Drivers/Timer.H"

#include "IoApic.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MADT_HEADER_SIZE		44
#define MADT_TYPE_IOAPIC		1
#define MADT_TYPE_OVERRIDE		2

#define IOAPIC_SELECT			0x00	//From the address of the chip.
#define IOAPIC_WINDOW			0x10
#define IOAPIC_ID_REGISTER		0x00	//Bits 24 to 27.
#define IOAPIC_VERSION_REGISTER	0x01	//Bits 16 to 23: the last input.

static IOAPICCHIP gChips[IOAPIC_CHIPS_MAX];
static uint gChipCount;
static IOAPICOVERRIDE gOverrides[IOAPIC_OVERRIDES_MAX];
static uint gOverrideCount;
static volatile uint *gRegisters[IOAPIC_CHIPS_MAX];	//The chips as the kernel maps them, NULL until they are used.
static SPINLOCK gRegisterLock;						//A register is two steps: select it, then use it. Another CPU must not come in between.
static uint gRouted;								//Bit for each IRQ that the I/O APIC delivers.
static uint gPciIrqs;								//Bit for each of them that is a PCI interrupt.
static uint gTargets[16];							//The CPU of each IRQ.
static uint gNextTarget;							//For Spread().
static bool gSpread;								//It has run.
static volatile bool gHeld;							//HoldDevices(true) has run.

#define IOAPIC_ENTRIES			0x10	//Register, two for each input: the low half has the vector and how it arrives.
#define ENTRY_LEVEL				(1u << 15)
#define ENTRY_ACTIVE_LOW		(1u << 13)
#define ENTRY_MASKED			(1u << 16)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads a register of a chip.
static uint ReadRegister(uint uAddress, uint uRegister)
{
	volatile uint *pSelect = (volatile uint *)PhysicalToPointer(uAddress + IOAPIC_SELECT);
	volatile uint *pWindow = (volatile uint *)PhysicalToPointer(uAddress + IOAPIC_WINDOW);
	*pSelect = uRegister;
	return *pWindow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads a register of a chip that Map() has done.
static uint ReadMapped(uint uChip, uint uRegister)
{
	gRegisters[uChip][IOAPIC_SELECT / 4] = uRegister;
	return gRegisters[uChip][IOAPIC_WINDOW / 4];
}

static void WriteMapped(uint uChip, uint uRegister, uint uValue)
{
	gRegisters[uChip][IOAPIC_SELECT / 4] = uRegister;
	gRegisters[uChip][IOAPIC_WINDOW / 4] = uValue;
}

//The kernel maps the registers of a chip when it first uses it, after paging.
static bool Map(uint uChip)
{
	if(!gRegisters[uChip])
	{
		gRegisters[uChip] = (volatile uint *)Paging_MapRegisters(gChips[uChip].uAddress);
	}
	return gRegisters[uChip] != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which GSI an ISA IRQ is wired to, and how, from the overrides. Without one it is the GSI with its own number, which for ISA is edge
//	triggered and active high.
static uint ToGsi(uint uIrq, uint *pFlags)
{
	for(uint uOverride = 0; uOverride < gOverrideCount; uOverride++)
	{
		if(gOverrides[uOverride].uSource == uIrq)
		{
			*pFlags = gOverrides[uOverride].uFlags;
			return gOverrides[uOverride].uGsi;
		}
	}
	*pFlags = 0;
	return uIrq;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds the entry of an IRQ: the chip and the register of its lower half. False if no chip has it.
static bool FindEntry(uint uIrq, uint *pChip, uint *pRegister)
{
	uint uFlags;
	const uint uGsi = ToGsi(uIrq, &uFlags);
	for(uint uChip = 0; uChip < gChipCount; uChip++)
	{
		const IOAPICCHIP *pCheck = &gChips[uChip];
		if(pCheck->uInputs && uGsi >= pCheck->uGsiBase && uGsi < pCheck->uGsiBase + pCheck->uInputs)
		{
			*pChip = uChip;
			*pRegister = IOAPIC_ENTRIES + (uGsi - pCheck->uGsiBase) * 2;
			return true;
		}
	}
	return false;
}

//Writes the CPU to the entry of an IRQ. With gRegisterLock.
static void WriteTarget(uint uIrq, uint uCpu)
{
	uint uChip, uRegister;
	if(FindEntry(uIrq, &uChip, &uRegister) && gRegisters[uChip])
	{
		WriteMapped(uChip, uRegister + 1, Scheduler::GetCpu(uCpu)->uApicId << 24);
	}
}

//The CPU for the next IRQ: one after the other. It starts with the second, because the first one has the timer.
static uint NextTarget(void)
{
	gNextTarget = (gNextTarget + 1) % Scheduler::CpuCount();
	return gNextTarget;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Describes the wiring that an override says, like "edge, active high".
static const char *Describe(uint uFlags, char *sOut, uint uMaxSize)
{
	const uint uTrigger = uFlags & IOAPIC_TRIGGER_MASK;
	const uint uPolarity = uFlags & IOAPIC_POLARITY_MASK;
	snprintf(sOut, uMaxSize, "%s, %s",
		(uTrigger == 4) ? "edge" : (uTrigger == 12) ? "level" : "bus default trigger",
		(uPolarity == 1) ? "active high" : (uPolarity == 3) ? "active low" : "bus default polarity");
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IoApic::Initialize(BootStatusMsg bootStatusMsg)
{
	gChipCount = 0;
	gOverrideCount = 0;

	const byte *pMadt = Acpi::FindTable("APIC");
	if(!pMadt)
	{
		bootStatusMsg(BMS_VERBOSE, "No MADT table: no I/O APICs, the PIC is used.");
		return false;
	}

	const uint uLength = *(const uint *)(pMadt + 4);
	for(const byte *pEntry = pMadt + MADT_HEADER_SIZE; pEntry + 2 <= pMadt + uLength && pEntry[1] >= 2; pEntry += pEntry[1])
	{
		if(pEntry[0] == MADT_TYPE_IOAPIC && pEntry[1] >= 12 && gChipCount < IOAPIC_CHIPS_MAX)
		{
			IOAPICCHIP *pChip = &gChips[gChipCount++];
			pChip->uId = pEntry[2];
			pChip->uAddress = *(const uint *)(pEntry + 4);
			pChip->uGsiBase = *(const uint *)(pEntry + 8);

			//The version register tells how many inputs there are. All ones, or zero, is no chip.
			const uint uVersion = ReadRegister(pChip->uAddress, IOAPIC_VERSION_REGISTER);
			pChip->uInputs = ((uVersion & 0xFF) == 0 || (uVersion & 0xFF) == 0xFF) ? 0 : ((uVersion >> 16) & 0xFF) + 1;
		}
		else if(pEntry[0] == MADT_TYPE_OVERRIDE && pEntry[1] >= 10 && gOverrideCount < IOAPIC_OVERRIDES_MAX)
		{
			IOAPICOVERRIDE *pOverride = &gOverrides[gOverrideCount++];
			pOverride->uSource = pEntry[3];
			pOverride->uGsi = *(const uint *)(pEntry + 4);
			pOverride->uFlags = *(const ushort *)(pEntry + 8);
		}
	}

	char sText[96];
	char sHow[48];
	for(uint uChip = 0; uChip < gChipCount; uChip++)
	{
		const IOAPICCHIP *pChip = &gChips[uChip];
		if(pChip->uInputs)
		{
			snprintf(sText, sizeof(sText), "I/O APIC %u at 0x%08X: GSI %u to %u (%u inputs).", pChip->uId, pChip->uAddress,
				pChip->uGsiBase, pChip->uGsiBase + pChip->uInputs - 1, pChip->uInputs);
		}
		else{
			snprintf(sText, sizeof(sText), "I/O APIC %u at 0x%08X: does not answer.", pChip->uId, pChip->uAddress);
		}
		bootStatusMsg(BMS_VERBOSE, sText);
	}
	for(uint uOverride = 0; uOverride < gOverrideCount; uOverride++)
	{
		const IOAPICOVERRIDE *pOverride = &gOverrides[uOverride];
		snprintf(sText, sizeof(sText), "IRQ %u is GSI %u: %s.", pOverride->uSource, pOverride->uGsi,
			Describe(pOverride->uFlags, sHow, sizeof(sHow)));
		bootStatusMsg(BMS_VERBOSE, sText);
	}
	if(gChipCount == 0)
	{
		bootStatusMsg(BMS_VERBOSE, "The MADT has no I/O APIC, the PIC is used.");
	}
	return gChipCount > 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IoApic::Route(BootStatusMsg bootStatusMsg, uint uIrq, bool bVerify, bool bPci)
{
	char sText[96];
	uint uFlags = 0;
	const uint uGsi = (uIrq < 16) ? ToGsi(uIrq, &uFlags) : 0;
	uint uChip = 0, uRegister = 0;
	const bool bFound = uIrq < 16 && FindEntry(uIrq, &uChip, &uRegister);

	if(!bFound || (gRouted & (1u << uIrq)) || !Smp::IsApicEnabled() || !Map(uChip))
	{
		snprintf(sText, sizeof(sText), "IRQ %u stays with the PIC.", uIrq);
		if(bootStatusMsg) bootStatusMsg(BMS_VERBOSE, sText);
		return false;
	}

	//The IRQ gets the vector of IRQ_IOAPIC_VECTOR + IRQ: the handlers are the same as with the PIC.
	const uint uVector = IRQ_IOAPIC_VECTOR + uIrq;
	uint uLow = uVector;
	const bool bLevel = ((uFlags & IOAPIC_TRIGGER_MASK) == 12) || (bPci && !(uFlags & IOAPIC_TRIGGER_MASK));
	const bool bLow = ((uFlags & IOAPIC_POLARITY_MASK) == 3) || (bPci && !(uFlags & IOAPIC_POLARITY_MASK));
	uLow |= bLevel ? ENTRY_LEVEL : 0;
	uLow |= bLow ? ENTRY_ACTIVE_LOW : 0;

	//No interrupt may arrive from both controllers at the same time: the entry is made while it is masked, the PIC is masked and
	//	only then is the entry opened.
	Smp::AllowDeviceInterrupts();
	const uint uSaved = Irq_Save();
	Spin_Acquire(&gRegisterLock);
	gTargets[uIrq] = (gSpread && uIrq != 0) ? NextTarget() : 0;
	gPciIrqs = bPci ? (gPciIrqs | (1u << uIrq)) : (gPciIrqs & ~(1u << uIrq));
	WriteMapped(uChip, uRegister, uLow | ENTRY_MASKED);
	WriteTarget(uIrq, gHeld ? 0 : gTargets[uIrq]);
	gRouted |= (1u << uIrq);
	IRQ_SetRouted(uIrq, true);
	WriteMapped(uChip, uRegister, uLow);
	Spin_Release(&gRegisterLock);
	Irq_Restore(uSaved);

	if(bVerify)
	{
		const uint uBefore = IRQ_IoApicCount(uIrq);
		Delay(100);
		if(IRQ_IoApicCount(uIrq) == uBefore)
		{
			Unroute(uIrq);
			snprintf(sText, sizeof(sText), "IRQ %u did not arrive from the I/O APIC, the PIC has it again.", uIrq);
			if(bootStatusMsg) bootStatusMsg(BMS_FAIL, sText);
			return false;
		}
	}

	snprintf(sText, sizeof(sText), "IRQ %u (GSI %u) arrives from the I/O APIC, as vector 0x%02X on CPU %u.",
		uIrq, uGsi, uVector, gTargets[uIrq]);
	if(bootStatusMsg) bootStatusMsg(BMS_VERBOSE, sText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IoApic::Unroute(uint uIrq)
{
	uint uChip, uRegister;
	if(!IoApic::IsRouted(uIrq) || !FindEntry(uIrq, &uChip, &uRegister))
	{
		return;
	}
	const uint uSaved = Irq_Save();
	Spin_Acquire(&gRegisterLock);
	WriteMapped(uChip, uRegister, ReadMapped(uChip, uRegister) | ENTRY_MASKED);
	gRouted &= ~(1u << uIrq);
	gTargets[uIrq] = 0;
	IRQ_SetRouted(uIrq, false);
	Spin_Release(&gRegisterLock);
	Irq_Restore(uSaved);
}

//Masks or opens the input of a routed IRQ. A masked request is lost by an edge triggered input, and kept by a level triggered one,
//	which is how the PIC does it too.
void IoApic::Mask(uint uIrq, bool bMasked)
{
	uint uChip, uRegister;
	if(!IoApic::IsRouted(uIrq) || !FindEntry(uIrq, &uChip, &uRegister))
	{
		return;
	}
	const uint uSaved = Irq_Save();
	Spin_Acquire(&gRegisterLock);
	const uint uLow = ReadMapped(uChip, uRegister);
	WriteMapped(uChip, uRegister, bMasked ? (uLow | ENTRY_MASKED) : (uLow & ~ENTRY_MASKED));
	Spin_Release(&gRegisterLock);
	Irq_Restore(uSaved);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IoApic::SetTarget(uint uIrq, uint uCpu)
{
	if(uIrq == 0 || !IoApic::IsRouted(uIrq) || uCpu >= Scheduler::CpuCount())
	{
		return false;
	}
	const uint uSaved = Irq_Save();
	Spin_Acquire(&gRegisterLock);
	gTargets[uIrq] = uCpu;
	if(!gHeld || (gPciIrqs & (1u << uIrq)))
	{
		WriteTarget(uIrq, uCpu); //Else HoldDevices(false) does it.
	}
	Spin_Release(&gRegisterLock);
	Irq_Restore(uSaved);
	return true;
}

uint IoApic::Target(uint uIrq)
{
	return (uIrq < 16) ? gTargets[uIrq] : 0;
}

void IoApic::Spread(void)
{
	gSpread = true;
	//Those with the most interrupts first, so that they do not get the CPU of the timer: the PCI devices like the network card, then the disks.
	const uint uDisks = (1u << 14) | (1u << 15);
	const uint uOrder[] = { gPciIrqs, uDisks & ~gPciIrqs, ~(uDisks | gPciIrqs) };
	for(uint uGroup = 0; uGroup < sizeof(uOrder) / sizeof(uOrder[0]); uGroup++)
	{
		for(uint uIrq = 1; uIrq < 16; uIrq++)
		{
			if((uOrder[uGroup] & (1u << uIrq)) && IoApic::IsRouted(uIrq))
			{
				(void)IoApic::SetTarget(uIrq, NextTarget());
			}
		}
	}
}

bool IoApic::IsHeld(uint uIrq)
{
	return gHeld && uIrq != 0 && !(gPciIrqs & (1u << uIrq));
}

void IoApic::HoldDevices(bool bHold)
{
	uint uMoved = 0;
	const uint uSaved = Irq_Save();
	Spin_Acquire(&gRegisterLock);
	gHeld = bHold;
	__asm__ __volatile__ ("mfence" : : : "memory"); //Before the counts of the handlers are read, see EnterHandler() in IRQ.cpp.
	for(uint uIrq = 1; uIrq < 16; uIrq++)
	{
		if((gRouted & ~gPciIrqs & (1u << uIrq)) && gTargets[uIrq] != 0)
		{
			WriteTarget(uIrq, bHold ? 0 : gTargets[uIrq]);
			uMoved |= (1u << uIrq);
		}
	}
	Spin_Release(&gRegisterLock);
	Irq_Restore(uSaved);

	for(uint uIrq = 1; bHold && uIrq < 16; uIrq++)
	{
		if(uMoved & (1u << uIrq))
		{
			IRQ_WaitForHandler(uIrq);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IoApic::IsRouted(uint uIrq)
{
	return uIrq < 16 && (gRouted & (1u << uIrq)) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint IoApic::ChipCount(void)
{
	return gChipCount;
}

const IOAPICCHIP *IoApic::GetChip(uint uIndex)
{
	return (uIndex < gChipCount) ? &gChips[uIndex] : NULL;
}

uint IoApic::OverrideCount(void)
{
	return gOverrideCount;
}

const IOAPICOVERRIDE *IoApic::GetOverride(uint uIndex)
{
	return (uIndex < gOverrideCount) ? &gOverrides[uIndex] : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

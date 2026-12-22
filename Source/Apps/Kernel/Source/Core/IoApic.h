////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IOAPIC_H_
#define _IOAPIC_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The I/O APICs of the system: the interrupt controllers that take the interrupts of devices and send them to a CPU, in
        place of the 8259 PIC, which can only interrupt the first CPU.

    Initialize() reads what the ACPI MADT table says about them and displays it. Route() then makes the I/O APIC deliver an
        ISA IRQ, in place of the PIC: the timer and the keyboard for now, all other IRQs still come from the PIC. See Smp.h.

        - An IRQ arrives as the vector IRQ_IOAPIC_VECTOR + IRQ (see IRQ.H), so the handlers that IRQ_Install_Handler() has are the
          same ones. IRQ_Handler() ends the interrupt in the local APIC, not in the PIC.
        - The PIC keeps the IRQ masked (IRQ_SetRouted()), also after the BIOS has been called.
        - It goes to the first CPU, the one that calls Route().

        - Each I/O APIC has inputs, which ACPI numbers as "global system interrupts" (GSI) over all chips. A chip starts at its
          GSI base, and has as many as its version register says.
        - An interrupt source override says that an ISA IRQ is wired to another GSI than its own number, or with another trigger or
          polarity: the timer, IRQ 0, is often GSI 2.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IOAPIC_CHIPS_MAX		8
#define IOAPIC_OVERRIDES_MAX	16

//How an input is wired, in the flags of an override (the MADT "MPS INTI flags").
#define IOAPIC_POLARITY_MASK	0x3		//0: as the bus does (ISA: active high), 1: active high, 3: active low.
#define IOAPIC_TRIGGER_MASK		0xC		//0: as the bus does (ISA: edge), 4: edge, 12: level.

typedef struct _tag_IoApic_Chip {
	uint uId;
	uint uAddress;		//Physical.
	uint uGsiBase;		//The GSI of its first input.
	uint uInputs;		//0 if its version register did not answer.
} IOAPICCHIP, *LPIOAPICCHIP;

typedef struct _tag_IoApic_Override {
	uint uSource;		//The ISA IRQ.
	uint uGsi;			//Where it is wired.
	uint uFlags;		//IOAPIC_POLARITY_MASK and IOAPIC_TRIGGER_MASK.
} IOAPICOVERRIDE, *LPIOAPICOVERRIDE;

namespace IoApic {
	//Reads the I/O APICs and the overrides from the MADT, and displays them. After Acpi::Initialize(), before paging. False if the
	//	system has none: the PIC is all there is.
	bool Initialize(BootStatusMsg bootStatusMsg);

	//Makes the I/O APIC deliver the ISA IRQ, after Smp::Start() has turned the local APIC on and the interrupts are on. With bVerify
	//	it waits a moment and checks that the IRQ arrives, and if not it goes back to the PIC: use it for the IRQ of the timer, which
	//	always comes. False if it is not routed.
	//With bPci the line is a PCI interrupt: level triggered and active low, unless an override says otherwise.
	bool Route(BootStatusMsg bootStatusMsg, uint uIrq, bool bVerify, bool bPci = false); //bootStatusMsg may be NULL.
	void Mask(uint uIrq, bool bMasked);	//The input of a routed IRQ, like IRQ_Mask() does in the PIC.
	void Unroute(uint uIrq);			//Back to the PIC.
	bool IsRouted(uint uIrq);

	uint ChipCount(void);
	const IOAPICCHIP *GetChip(uint uIndex);			//NULL if there is none.
	uint OverrideCount(void);
	const IOAPICOVERRIDE *GetOverride(uint uIndex);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

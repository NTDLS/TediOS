////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IRQ_H_
#define _IRQ_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Interrupt Request management
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "System.h"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IRQ_MASTER_VECTOR	0x20	//IRQ 0 to 7.
#define IRQ_SLAVE_VECTOR	0x28	//IRQ 8 to 15.
#define IRQ_IOAPIC_VECTOR	0x30	//IRQ 0 to 15 when the I/O APIC delivers them, see IoApic.h. Up to 0xEF stubs ignore what comes.

//bKernelLock: the handler uses what the kernel lock protects. False for one that only uses its device and Scheduler::WakeAll(), it does not
//	have to wait for the other CPUs then.
void IRQ_Install_Handler(int irq, void (*handler)(struct regs *r), bool bKernelLock = true);
bool IRQ_InUse(int irq);
uint IRQ_IoApicCount(int irq);					//How many interrupts of an IRQ came from the I/O APIC.
bool IRQ_RetirePic(void);							//When every IRQ that has a handler comes from the I/O APIC: the PIC is masked, and stays so.
void IRQ_SetRouted(int irq, bool bRouted);		//The I/O APIC delivers it: the PIC keeps it masked, also after IRQ_SetVectors().
void IRQ_Mask(int irq, bool bMasked);
ushort IRQ_Pending(void);
void IRQ_Remap(void);
void IRQ_SetVectors(byte uMaster, byte uSlave); //Where the controllers put IRQ 0 and 8. All IRQs are unmasked after it.
bool IRQ_Install(BootStatusMsg bootStatusMsg);

extern "C" void IRQ_Handler(struct regs *r);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

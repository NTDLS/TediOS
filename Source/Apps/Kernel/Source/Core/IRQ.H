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
#define IRQ_IOAPIC_VECTOR	0x30	//IRQ 0 to 15 when the I/O APIC delivers them, see IoApic.h.
#define IRQ_FIRST_VECTOR	0x40	//From here to IRQ_LAST_VECTOR, IRQ_AllocateVector() gives them out. What comes with another one is ended and ignored.
#define IRQ_LAST_VECTOR		0xEF

typedef void (*IRQHANDLER)(struct regs *r);

//bKernelLock: the handler uses what the kernel lock protects. False for one that only uses its device and Scheduler::WakeAll(), it does not
//	have to wait for the other CPUs then. It can run on any CPU, and for a moment on two, see IoApic.h. sName is for IRQ_GetInfo(), it is not copied.
void IRQ_Install_Handler(int irq, const char *sName, IRQHANDLER handler, bool bKernelLock = true);

//For PCI devices, which can have the same line: up to 4 of them. Each handler runs for the interrupts of all, on any CPU and without the kernel lock,
//	and has to make its own device let go of the line. It returns whether that was why it was called. Also routes the IRQ to the I/O APIC, if there is one.
//	False if a driver has it that does not share.
typedef bool (*PCIHANDLER)(void);
bool IRQ_InstallPci(BootStatusMsg bootStatusMsg, int irq, const char *sName, PCIHANDLER handler);

//A device without a driver can hold the line of others, and would interrupt forever. After many interrupts that no handler wanted, the line is off, and this is true:
//	the drivers have to look at their devices from time to time then.
bool IRQ_HasGivenUp(int irq);

//A vector for a device that sends its interrupts to a CPU itself, without an IRQ. The handler does not end the interrupt, that is done after it. 0 if none is left.
uint IRQ_AllocateVector(const char *sName, IRQHANDLER handler, bool bKernelLock = true);
void IRQ_FreeVector(uint uVector);		//The device must be silent.

void IRQ_WaitForHandler(int irq);		//Until no other CPU runs the handler of an IRQ. Not in one.
bool IRQ_GetInfo(uint uIndex, struct _tag_Interrupt_Info *pOut); //SYS_INTERRUPT_GETINFO.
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

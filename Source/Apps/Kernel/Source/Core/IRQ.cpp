////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IRQ_C
#define _IRQ_C
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Interrupt Request management. Passes interrupts from hardware, such as the timer and keyboard, to the driver
    that installed a handler for them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "GDT.H"
#include "IRQ.H"
#include "IDT.H"
#include "ISR.H"
#include "Loader.H"
#include "Ports.h"
#include "Random.h"
#include "Scheduler.h"
#include "Smp.h"
#include "IoApic.h"
#include "Locks.h"
#include "System.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* This array is actually an array of function pointers. We use
*  this to handle custom IRQ handlers for a given IRQ */
void (*IRQ_Routines[16])(struct regs *r) =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ushort gRoutedMask;	//The IRQs that the I/O APIC delivers: the PIC must not.
static bool gPicRetired;	//IRQ_RetirePic() has run.
static bool gNoLock[16];	//The handlers that do not need the kernel lock.
static void MaskPic(int irq, bool bMasked);

/* This installs a custom IRQ handler for the given IRQ */
void IRQ_Install_Handler(int irq, void (*handler)(struct regs *r), bool bKernelLock)
{
    gNoLock[irq & 15] = !bKernelLock;
    IRQ_Routines[irq] = handler;

    //A driver that comes after IRQ_RetirePic(), like the serial port when a process opens it: the I/O APIC delivers it too, if it can,
    //	and else the PIC gets this one line back.
    if(gPicRetired && irq < 16 && irq != 2 && !IoApic::IsRouted(irq) && !IoApic::Route(NULL, irq, false))
    {
        const uint uFlags = Irq_Save();
        gRoutedMask &= ~(1 << irq);
        MaskPic(irq, false);
        Irq_Restore(uFlags);
    }
}
bool IRQ_InUse(int irq)
{
    return IRQ_Routines[irq] != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint gIoApicCounts[16];	//Interrupts that came from the I/O APIC, to see that it works.

uint IRQ_IoApicCount(int irq)
{
    return gIoApicCounts[irq & 15];
}

static SPINLOCK gPicLock;	//Two CPUs could change the same mask.

//Masks or unmasks one line in the PIC, whatever delivers it.
static void MaskPic(int irq, bool bMasked)
{
    const uint uFlags = Irq_Save();
    Spin_Acquire(&gPicLock);
    const ushort uPort = (irq < 8) ? 0x21 : 0xA1;
    const byte uBit = 1 << (irq & 7);
    const byte uMask = inportb(uPort);
    outportb(uPort, bMasked ? (uMask | uBit) : (uMask & ~uBit));
    Spin_Release(&gPicLock);
    Irq_Restore(uFlags);
}

//Every IRQ that has a handler is routed, and nothing else is: the PIC has nothing to do. All of its lines are masked, and
//	IRQ_SetVectors() keeps them so (IRQ 2 is the cascade of the slave). False if one IRQ is still on the PIC.
bool IRQ_RetirePic(void)
{
    for(int irq = 0; irq < 16; irq++)
    {
        if(irq != 2 && IRQ_InUse(irq) && !IoApic::IsRouted(irq))
        {
            return false;
        }
    }
    const uint uFlags = Irq_Save();
    gRoutedMask = 0xFFFF;
    gPicRetired = true;
    outportb(0x21, 0xFF);
    outportb(0xA1, 0xFF);
    Irq_Restore(uFlags);
    return true;
}

//The PIC masks an IRQ that the I/O APIC delivers, and IRQ_SetVectors() keeps it so.
void IRQ_SetRouted(int irq, bool bRouted)
{
    const uint uFlags = Irq_Save();
    gRoutedMask = bRouted ? (gRoutedMask | (1 << irq)) : (gRoutedMask & ~(1 << irq));
    MaskPic(irq, bRouted);
    Irq_Restore(uFlags);
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Masks or unmasks one interrupt line in the interrupt controllers. A masked request is remembered, and arrives when it
//	is unmasked.
void IRQ_Mask(int irq, bool bMasked)
{
    if(IoApic::IsRouted(irq))
    {
        IoApic::Mask(irq, bMasked); //The input of the I/O APIC, the PIC keeps it masked.
        return;
    }
    MaskPic(irq, bMasked);
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The lines that have a request waiting, IRQ 0 to 15 as bits.
ushort IRQ_Pending(void)
{
    const uint uFlags = Irq_Save();
    outportb(0x20, 0x0A); //Read the interrupt request register next.
    outportb(0xA0, 0x0A);
    const ushort uPending = inportb(0x20) | (inportb(0xA0) << 8);
    Irq_Restore(uFlags);
    return uPending;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* Normally, IRQs 0 to 7 are mapped to entries 8 to 15. This
*  is a problem in protected mode, because IDT entry 8 is a
*  Double Fault! Without remapping, every time IRQ0 fires,
*  you get a Double Fault Exception, which is NOT actually
*  what's happening. We send commands to the Programmable
*  Interrupt Controller (PICs - also called the 8259's) in
*  order to make IRQ0 to 15 be remapped to IDT entries 32 to
*  47 */
void IRQ_SetVectors(byte uMaster, byte uSlave)
{
    outportb(0x20, 0x11);		//Start the setup, with 4 steps.
    outportb(0xA0, 0x11);
    outportb(0x21, uMaster);
    outportb(0xA1, uSlave);
    outportb(0x21, 0x04);		//The slave is on IRQ 2.
    outportb(0xA1, 0x02);
    outportb(0x21, 0x01);		//8086 mode.
    outportb(0xA1, 0x01);
    outportb(0x21, 0x0);
    outportb(0xA1, 0x0);

    //With the vectors of the BIOS, the PIC delivers everything, also what the I/O APIC does: the BIOS needs its timer. The vectors
    //	of the kernel come with the I/O APIC, which would give each of those twice.
    if(uMaster == IRQ_MASTER_VECTOR)
    {
        outportb(0x21, gRoutedMask & 0xFF);
        outportb(0xA1, gRoutedMask >> 8);
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IRQ_Remap(void)
{
    IRQ_SetVectors(IRQ_MASTER_VECTOR, IRQ_SLAVE_VECTOR);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* We first remap the interrupt controllers, and then we install
*  the appropriate ISRs to the correct entries in the IDT. This
*  is just like installing the exception handlers */
bool IRQ_Install(BootStatusMsg bootStatusMsg)
{
    IRQ_Remap();

    for(uint uNumber = EXCEPTIONS; uNumber < INTERRUPT_STUBS; uNumber++)
    {
        IDT_Set_Gate(uNumber, InterruptStubs[uNumber], KERNEL_CODE_SELECTOR, 0x8E);
    }

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/* Each of the IRQ ISRs point to this function, rather than
*  the 'ISR_FaultHandler' in 'ISR.cpp'. The IRQ Controllers need
*  to be told when you are done servicing them, so you need
*  to send them an "End of Interrupt" command (0x20). There
*  are two 8259 chips: The first exists at 0x20, the second
*  exists at 0xA0. If the second controller (an IRQ from 8 to
*  15) gets an interrupt, you need to acknowledge the
*  interrupt at BOTH controllers, otherwise, you only send
*  an EOI command to the first controller. If you don't send
*  an EOI, you won't raise any more IRQs */
//Which interrupts need the kernel lock (see Locks.h). Not those that other CPUs wait for, not the timers and the
//	alarm, which only use the scheduler, and not the handlers that say so when they are installed.
static bool NeedsKernelLock(uint uVector)
{
    switch(uVector)
    {
        case APIC_TIMER_VECTOR:
        case APIC_ALARM_VECTOR:
        case APIC_WAKE_VECTOR:
        case APIC_STOP_VECTOR:
        case APIC_FLUSH_VECTOR:
        case APIC_SPURIOUS_VECTOR:
            return false;
        default:
            if(uVector >= IRQ_IOAPIC_VECTOR && uVector < IRQ_IOAPIC_VECTOR + 16)
            {
                return !gNoLock[uVector - IRQ_IOAPIC_VECTOR];
            }
            return uVector < IRQ_MASTER_VECTOR || uVector >= IRQ_MASTER_VECTOR + 16 || !gNoLock[uVector - IRQ_MASTER_VECTOR];
    }
}

static void HandleIrq(struct regs *r);

extern "C" void IRQ_Handler(struct regs *r)
{
    const bool bLock = NeedsKernelLock(r->int_no);
    if(bLock)
    {
        Bkl::Enter();
    }
    HandleIrq(r);
    if(bLock)
    {
        Bkl::Leave();
    }
    if((r->cs & 3) == 3)
    {
        Bkl::AssertFree("an interrupt");
    }
}

static void HandleIrq(struct regs *r)
{
    void (*handler)(struct regs *r); //This is a blank function pointer.
    Scheduler::EnterInterrupt();
    Random::AddInterrupt(r->int_no);
    PERCPU *pCpu = Scheduler::Cpu();
    pCpu->uInterruptTotal++;
    pCpu->uVectors[r->int_no & 0xFF]++;

    //From the local APIC, on any CPU. The PIC only interrupts the first CPU.
    if(r->int_no >= APIC_TIMER_VECTOR)
    {
        Smp::HandleInterrupt(r->int_no);
        Scheduler::LeaveInterrupt();
        if((r->cs & 3) == 3)
        {
            Scheduler::ReturnToProcess();
            EndIfKilled();
        }
        return;
    }

    //From an I/O APIC: IRQ 0 to 15, or something that nobody wants, like what the BIOS left waiting in the local APIC. All of it
    //	gets its end of interrupt, from the local APIC.
    if(r->int_no >= IRQ_IOAPIC_VECTOR)
    {
        const uint uIrq = r->int_no - IRQ_IOAPIC_VECTOR;
        if(uIrq < 16)
        {
            gIoApicCounts[uIrq]++;
            handler = IRQ_Routines[uIrq];
            if(handler)
            {
                handler(r);
            }
        }
        Smp::EndOfInterrupt();
        Scheduler::LeaveInterrupt();
        if((r->cs & 3) == 3)
        {
            Scheduler::ReturnToProcess();
            EndIfKilled();
        }
        return;
    }

    //Find out if we have a custom handler to run for this IRQ, and then finally, run it.
    handler = IRQ_Routines[r->int_no - 32];
    if (handler)
    {
        handler(r);
    }

    /* If the IDT entry that was invoked was greater than 40
    *  (meaning IRQ8 - 15), then we need to send an EOI to
    *  the slave controller */
    if (r->int_no >= 40)
    {
        outportb(0xA0, 0x20);
    }

    //In either case, we need to send an EOI to the master interrupt controller too.
    outportb(0x20, 0x20);
    Scheduler::LeaveInterrupt();

    //A thread that the interrupt woke can run now, if the interrupt came from a process. In the kernel, it waits until the
    //	kernel waits or returns to the process.
    if((r->cs & 3) == 3)
    {
        Scheduler::ReturnToProcess();
        EndIfKilled(); //SYS_PROCESS_KILL, also for a process that never makes a system call.
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

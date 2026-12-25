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
#include "../../../../Common/String.H"
#include "../../../../Common/SysCall.H"

#include "GDT.H"
#include "Debugging.h"
#include "IRQ.H"
#include "IDT.H"
#include "ISR.H"
#include "Loader.H"
#include "Ports.h"
#include "Random.h"
#include "Scheduler.h"
#include "Smp.h"
#include "IoApic.h"
#include "../Drivers/Timer.H"
#include "Locks.h"
#include "System.h"
#include "../Drivers/SerialPort.h"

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
static const char *gNames[16];
static volatile uint gRunning[16];	//How many CPUs are in the handler of an IRQ now.
static void MaskPic(int irq, bool bMasked);

typedef struct _tag_Vector {
    IRQHANDLER Handler;		//NULL if it is free.
    const char *sName;
    bool bKernelLock;
} VECTOR;

static VECTOR gVectors[IRQ_LAST_VECTOR - IRQ_FIRST_VECTOR + 1];
static SPINLOCK gVectorLock;

/* This installs a custom IRQ handler for the given IRQ */
void IRQ_Install_Handler(int irq, const char *sName, IRQHANDLER handler, bool bKernelLock)
{
    gNames[irq & 15] = sName;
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define IRQ_SHARERS	4
#define IRQ_UNWANTED	20000	//Interrupts in a row that no handler wanted, after which the line is given up.

static PCIHANDLER gSharers[16][IRQ_SHARERS];	//The first ones are used.
static char gSharerNames[16][48];
static volatile uint gUnwanted[16];			//In a row.
static volatile uint gGivenUp;				//As bits.

//The handler of an IRQ that IRQ_InstallPci() was called for.
static void SharedHandler(struct regs *r)
{
    bool bWanted = false;
    const uint uIrq = (r->int_no - IRQ_MASTER_VECTOR) & 15; //From the PIC or the I/O APIC, their vectors are 16 apart.
    for(uint uIndex = 0; uIndex < IRQ_SHARERS && gSharers[uIrq][uIndex]; uIndex++)
    {
        bWanted = gSharers[uIrq][uIndex]() || bWanted;
    }
    if(bWanted)
    {
        gUnwanted[uIrq] = 0;
    }
    else if(AtomicAdd(&gUnwanted[uIrq], 1) == IRQ_UNWANTED)
    {
        gRoutedMask |= 1 << uIrq; //Also after IRQ_SetVectors(), if the PIC delivers it.
        IRQ_Mask(uIrq, true);
        (void)AtomicAdd(&gGivenUp, 1u << uIrq);
        Serial->Log("IRQ %u: a device without a driver does not let go of it. It is off now, and polled: %s.", uIrq, gSharerNames[uIrq]);
    }
}

bool IRQ_HasGivenUp(int irq)
{
    return irq >= 0 && irq < 16 && (gGivenUp & (1u << irq));
}

bool IRQ_InstallPci(BootStatusMsg bootStatusMsg, int irq, const char *sName, PCIHANDLER handler)
{
    if(irq < 0 || irq > 15 || (IRQ_Routines[irq] && IRQ_Routines[irq] != SharedHandler))
    {
        return false;
    }
    uint uIndex = 0;
    while(uIndex < IRQ_SHARERS && gSharers[irq][uIndex])
    {
        uIndex++;
    }
    if(uIndex == IRQ_SHARERS)
    {
        return false;
    }
    const uint uLength = strlen(gSharerNames[irq]);
    snprintf(gSharerNames[irq] + uLength, sizeof(gSharerNames[irq]) - uLength, "%s%s", uIndex ? ", " : "", sName);
    gSharers[irq][uIndex] = handler;
    if(!uIndex)
    {
        IRQ_Install_Handler(irq, gSharerNames[irq], SharedHandler, false);
        (void)IoApic::Route(bootStatusMsg, irq, false, true); //PCI: level, active low. The PIC if that fails.
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint IRQ_AllocateVector(const char *sName, IRQHANDLER handler, bool bKernelLock)
{
    uint uVector = 0;
    const uint uFlags = Irq_Save();
    Spin_Acquire(&gVectorLock);
    for(uint uIndex = 0; uIndex <= IRQ_LAST_VECTOR - IRQ_FIRST_VECTOR && !uVector; uIndex++)
    {
        VECTOR *pVector = &gVectors[uIndex];
        if(!pVector->Handler)
        {
            pVector->sName = sName;
            pVector->bKernelLock = bKernelLock;
            pVector->Handler = handler;
            uVector = IRQ_FIRST_VECTOR + uIndex;
        }
    }
    Spin_Release(&gVectorLock);
    Irq_Restore(uFlags);
    if(uVector)
    {
        Smp::AllowDeviceInterrupts(); //Also without an I/O APIC.
    }
    return uVector;
}

void IRQ_FreeVector(uint uVector)
{
    if(uVector >= IRQ_FIRST_VECTOR && uVector <= IRQ_LAST_VECTOR)
    {
        gVectors[uVector - IRQ_FIRST_VECTOR].Handler = NULL;
    }
}

void IRQ_WaitForHandler(int irq)
{
    while(AtomicLoad(&gRunning[irq & 15]))
    {
        __asm__ __volatile__ ("pause");
    }
}

//The interrupts that the CPUs send themselves or each other.
static const char *ApicName(uint uVector)
{
    switch(uVector)
    {
        case APIC_TIMER_VECTOR: return "Time slices, alarm";
        case APIC_WAKE_VECTOR: return "Wake";
        case APIC_FLUSH_VECTOR: return "Flush page tables";
        case APIC_ALARM_VECTOR: return "Set the alarm";
        case APIC_SPURIOUS_VECTOR: return "Spurious";
        default: return NULL;
    }
}

//Describes one vector. False if nothing uses it.
static bool Describe(uint uVector, SYSINTERRUPTINFO *pOut)
{
    const char *sName = ApicName(uVector);
    memset(pOut, 0, sizeof(SYSINTERRUPTINFO));
    pOut->iIrq = -1;
    pOut->iCpu = -1;
    if(uVector >= IRQ_IOAPIC_VECTOR && uVector < IRQ_IOAPIC_VECTOR + 16)
    {
        const uint uIrq = uVector - IRQ_IOAPIC_VECTOR;
        sName = IRQ_InUse(uIrq) ? gNames[uIrq] : NULL;
        pOut->iIrq = uIrq;
        pOut->iCpu = IoApic::Target(uIrq);
        pOut->bPic = !IoApic::IsRouted(uIrq);
        pOut->bCanMove = !pOut->bPic && uIrq != 0;
    }
    else if(uVector >= IRQ_FIRST_VECTOR && uVector <= IRQ_LAST_VECTOR && gVectors[uVector - IRQ_FIRST_VECTOR].Handler)
    {
        sName = gVectors[uVector - IRQ_FIRST_VECTOR].sName;
    }
    if(!sName)
    {
        return false;
    }
    pOut->uVector = uVector;
    strncpy(pOut->sName, sName, sizeof(pOut->sName) - 1);
    for(uint uCpu = 0; uCpu < Scheduler::CpuCount() && uCpu < SYSINTERRUPT_CPUS; uCpu++)
    {
        const PERCPU *pCpu = Scheduler::GetCpu(uCpu);
        //What came from the PIC, before the I/O APIC had it or without one, is the same interrupt.
        pOut->uCounts[uCpu] = pCpu->uVectors[uVector] + ((pOut->iIrq >= 0) ? pCpu->uVectors[IRQ_MASTER_VECTOR + pOut->iIrq] : 0);
    }
    return true;
}

bool IRQ_GetInfo(uint uIndex, SYSINTERRUPTINFO *pOut)
{
    for(uint uVector = IRQ_IOAPIC_VECTOR; uVector < 256; uVector++)
    {
        SYSINTERRUPTINFO Info;
        if(Describe(uVector, &Info) && uIndex-- == 0)
        {
            memcpy(pOut, &Info, sizeof(Info));
            return true;
        }
    }
    return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IRQ_InUse(int irq)
{
    return IRQ_Routines[irq] != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile uint gIoApicCounts[16];	//Interrupts that came from the I/O APIC, to see that it works.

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
        if(irq != 2 && IRQ_InUse(irq) && !IoApic::IsRouted(irq) && !(irq == 0 && Timer_IsApic()))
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
            if(uVector >= IRQ_FIRST_VECTOR && uVector <= IRQ_LAST_VECTOR)
            {
                return gVectors[uVector - IRQ_FIRST_VECTOR].Handler && gVectors[uVector - IRQ_FIRST_VECTOR].bKernelLock;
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

//Counts this CPU as one that runs the handler of an IRQ. It was sent here before IoApic::HoldDevices() moved it, if a BIOS call runs on the first
//  CPU now: then it waits for the end of that. Either HoldDevices() sees the count, or this sees that it has run.
static void EnterHandler(uint uIrq)
{
    for(;;)
    {
        (void)AtomicAdd(&gRunning[uIrq], 1);
        if(!IoApic::IsHeld(uIrq) || GDT_CpuIndex() == 0 || Locks_InPanic())
        {
            return;
        }
        (void)AtomicAdd(&gRunning[uIrq], (uint)-1);
        while(IoApic::IsHeld(uIrq) && !Locks_InPanic())
        {
            __asm__ __volatile__ ("pause");
        }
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
            Debugging::BeforeReturn();
        }
        return;
    }

    //From an I/O APIC: IRQ 0 to 15, from a device with a vector of its own, or something that nobody wants, like what the BIOS left waiting in the local APIC. All of it
    //	gets its end of interrupt, from the local APIC.
    if(r->int_no >= IRQ_IOAPIC_VECTOR)
    {
        const uint uIrq = r->int_no - IRQ_IOAPIC_VECTOR;
        if(uIrq < 16)
        {
            EnterHandler(uIrq);
            (void)AtomicAdd(&gIoApicCounts[uIrq], 1);
            handler = IRQ_Routines[uIrq];
            if(handler)
            {
                handler(r);
            }
            (void)AtomicAdd(&gRunning[uIrq], (uint)-1);
        }
        else if(gVectors[r->int_no - IRQ_FIRST_VECTOR].Handler)
        {
            gVectors[r->int_no - IRQ_FIRST_VECTOR].Handler(r);
        }
        Smp::EndOfInterrupt();
        Scheduler::LeaveInterrupt();
        if((r->cs & 3) == 3)
        {
            Scheduler::ReturnToProcess();
            EndIfKilled();
            Debugging::BeforeReturn();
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
        Debugging::BeforeReturn();
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

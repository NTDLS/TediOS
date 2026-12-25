////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ISR_C
#define _ISR_C
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Handles processor exceptions, such as a division by zero or a page fault. Terminates the process if it was the cause,
    otherwise displays the Blue Screen of Death.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "ISR.H"
#include "Debugging.h"
#include "BSOD.h"
#include "DriverLoader.h"
#include "GDT.H"
#include "IDT.H"
#include "Loader.H"
#include "Paging.H"
#include "Scheduler.h"
#include "Smp.h"
#include "System.h"

#include "../Drivers/GraphicsScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#define MAX_KERNEL_STACK		32768	//The largest stack of a kernel thread, see Loader.cpp and Network.cpp.

/*
    This is a simple string array. It contains the message that
        corresponds to each and every exception. We get the correct
        message by accessing like:
        exception_message[interrupt_number]
*/
unsigned char *gsISR_Msssages[] =
{
    (unsigned char *)    "Division By Zero",
    (unsigned char *)    "Debug",
    (unsigned char *)    "Non Maskable Interrupt",
    (unsigned char *)    "Breakpoint",
    (unsigned char *)    "Into Detected Overflow",
    (unsigned char *)    "Out of Bounds",
    (unsigned char *)    "Invalid Opcode",
    (unsigned char *)    "No Coprocessor",

    (unsigned char *)    "Double Fault",
    (unsigned char *)    "Coprocessor Segment Overrun",
    (unsigned char *)    "Bad TSS",
    (unsigned char *)    "Segment Not Present",
    (unsigned char *)    "Stack Fault",
    (unsigned char *)    "General Protection Fault",
    (unsigned char *)    "Page Fault",
    (unsigned char *)    "Unknown Interrupt",

    (unsigned char *)    "Coprocessor Fault",
    (unsigned char *)    "Alignment Check",
    (unsigned char *)    "Machine Check",
    (unsigned char *)    "Reserved 1",
    (unsigned char *)    "Reserved 2",
    (unsigned char *)    "Reserved 3",
    (unsigned char *)    "Reserved 4",
    (unsigned char *)    "Reserved 5",

    (unsigned char *)    "Reserved 6",
    (unsigned char *)    "Reserved 7",
    (unsigned char *)    "Reserved 8",
    (unsigned char *)    "Reserved 9",
    (unsigned char *)    "Reserved 10",
    (unsigned char *)    "Reserved 11",
    (unsigned char *)    "Reserved 12",
    (unsigned char *)    "Reserved 13"
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Interrupt Service Routine
    We set the first 32 entries in the IDT to the stubs of the exceptions. We set the access
        flags to 0x8E. This means that the entry is present, is
        running in ring 0 (kernel level), and has the lower 5 bits
        set to the required '14', which is represented by 'E' in
        hex.
*/
void ISR_Install(BootStatusMsg bootStatusMsg)
{
    for(uint uNumber = 0; uNumber < EXCEPTIONS; uNumber++)
    {
        IDT_Set_Gate(uNumber, InterruptStubs[uNumber], KERNEL_CODE_SELECTOR, 0x8E);
    }
    IDT_Set_Gate(INT_BREAKPOINT, InterruptStubs[INT_BREAKPOINT], KERNEL_CODE_SELECTOR, 0xEE); //A process can use this one: ring 3.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    All of our Exception Handling Interrupt Service Routines will
        point to this function. This will tell us what exception has
        happened! If a process caused it we terminate the process, otherwise
        we simply halt the system by hitting an endless loop. All ISRs disable interrupts while they are being
        serviced as a 'locking' mechanism to prevent an IRQ from
        happening and messing up kernel data structures
*/

#define FLAG_INTERRUPTS	0x200u

static void HandleFault(struct regs *r);

//Prints an address of kernel code. With where it is in the file of a driver, if it is in one: "objdump -d" displays that place.
static void PrintCodeAddress(uintptr_t uAddress)
{
	uint uOffset;
	const char *sDriver = DriverLoader::FindAddress(uAddress, &uOffset);
	printf(" %p", (void *)uAddress);
	if(sDriver)
	{
		printf(" (%s at 0x%x)", sDriver, uOffset);
	}
}

extern "C" void ISR_FaultHandler(struct regs *r)
{
    if(r->int_no == INT_DEVICE_NOT_AVAILABLE)
    {
        Scheduler::HandleFpuTrap(); //The first FPU instruction since a switch, see Scheduler.h.
        return;
    }

    HandleFault(r);
    if((r->cs & 3) == 3)
    {
        StopInterrupts(); //HandleFault() turned them on. The way back starts them again.
        Bkl::AssertFree("a fault");
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A system call used memory of its process that was there when it was checked: another thread of the process has freed the pixels of a form, or
//	took the end off a text. That is a mistake of the process and not of the kernel, if the kernel can stop there: with a KLOCK, it can not.
static bool IsFaultOfProcess(const struct regs *r, uintptr_t uFaultAddress)
{
	const THREAD *pThread = Scheduler::Current();
	const PERCPU *pCpu = Scheduler::Cpu();
	return r->int_no == INT_PAGE_FAULT && Scheduler::IsRunning() && !Locks_InPanic() && pThread->pProcess && pThread->uSysCall != NO_SYSCALL
		&& uFaultAddress >= PROCESS_IMAGE_ADDRESS && uFaultAddress < PROCESS_FORMS_LIMIT
		&& pCpu->uLocksHeld == 0 && pCpu->uInterruptDepth == 0 && (r->rflags & FLAG_INTERRUPTS);
}

static void HandleFault(struct regs *r)
{
    if(r->int_no < 32)
    {
		//The lower two bits of CS are the privilege level of the code that failed.
		if((r->cs & 3) == 3)
		{
			const uintptr_t uFaultAddress = Paging_FaultAddress(); //CR2 belongs to this CPU.
			StartInterrupts(); //What follows takes locks that threads sleep for, and it can go on on another CPU.
			if(Debugging::HandleTrap(r))
			{
				return;
			}
			//A page that is not there, below the stack: the stack grows, and the instruction runs again.
			const bool bStack = (r->int_no == INT_PAGE_FAULT) && !(r->err_code & 1) && Paging_IsStackRoom(uFaultAddress);
			if(bStack && GrowProcessStack(uFaultAddress))
			{
				return;
			}
			CrashProcess(bStack ? "Stack Overflow" : (const char *)gsISR_Msssages[r->int_no], r, uFaultAddress); //Does not return.
		}

		const uintptr_t uFaultAddress = Paging_FaultAddress();
		if(IsFaultOfProcess(r, uFaultAddress))
		{
			StartInterrupts();
			CrashProcess("A system call used memory that the process has freed", r, uFaultAddress); //Does not return.
		}
		Smp::StopOthers();
		Graphics->Stop();

		if(r->int_no == INT_PAGE_FAULT)
		{
			printf("\nThe kernel used invalid memory address 0x%p at 0x%p.", (void *)uFaultAddress, (void *)r->rip);
		}
		printf("\nCode at:");
		PrintCodeAddress(r->rip);
		//For finding the code with a map of the kernel: the registers, and the return addresses of the callers. The
		//kernel is built without optimization, so every function has a frame.
		printf("\nRAX %p RBX %p RCX %p RDX %p RSI %p RDI %p RBP %p RSP %p",
			(void *)r->rax, (void *)r->rbx, (void *)r->rcx, (void *)r->rdx, (void *)r->rsi, (void *)r->rdi, (void *)r->rbp, (void *)r->rsp);
		printf("\nR8 %p R9 %p R10 %p R11 %p R12 %p R13 %p R14 %p R15 %p",
			(void *)r->r8, (void *)r->r9, (void *)r->r10, (void *)r->r11, (void *)r->r12, (void *)r->r13, (void *)r->r14, (void *)r->r15);
		printf("\nCalled from:");
		//The frame of a caller is higher on the same stack. The first one that is not belongs to the process that called the
		//	kernel, whose stack can not be trusted.
		uintptr_t uFrame = r->rbp;
		uintptr_t uLowest = r->rsp;
		for(int iFrame = 0; iFrame < 8 && !(uFrame % sizeof(uintptr_t)) && uFrame >= uLowest && uFrame - r->rsp < MAX_KERNEL_STACK; iFrame++)
		{
			const uintptr_t *pFrame = (const uintptr_t *)uFrame;
			PrintCodeAddress(pFrame[1]);
			uLowest = uFrame + sizeof(uintptr_t);
			uFrame = pFrame[0];
		}

		//Home-Brew Blue Screen of Death
		BSOD((const char *)gsISR_Msssages[r->int_no]);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

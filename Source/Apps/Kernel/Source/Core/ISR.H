////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ISR_H_
#define _ISR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Interrupt Service Routines installer and exceptions
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Source/Core/Startup.h"

#define INT_DEBUG 1 //After an instruction, with the trap flag.
#define INT_BREAKPOINT 3 //The instruction int 3.
#define INT_DEVICE_NOT_AVAILABLE 7 //An FPU instruction while CR0.TS is set.
#define INT_PAGE_FAULT 14

extern unsigned char *gsISR_Msssages[];

//The stubs in "Start.asm" for the interrupts 0 to 239: the exceptions, which Intel gave the first 32 numbers, then
//	those of the interrupt controller, and then those of the I/O APIC. See IRQ.H. The local APIC has the ones above.
#define INTERRUPT_STUBS		240
#define EXCEPTIONS			32
extern "C" const uintptr_t InterruptStubs[INTERRUPT_STUBS];

extern "C" void ISR_FaultHandler(struct regs *r);

void ISR_Install(BootStatusMsg bootStatusMsg);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SMP_H_
#define _SMP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    More than one CPU. See "Documentation/Kernel/Scheduler-Design.md", and Scheduler.h for how they share the work.

    The ACPI MADT table lists the CPUs. The first CPU starts each other one with an INIT and two STARTUP messages
        through its local APIC: the other CPU starts in real mode in "ApStart.asm", which takes it to protected mode with
        paging, and then becomes the idle thread of that CPU.

    Device interrupts still come from the 8259 PIC, and only to the first CPU. Each other CPU has the timer of its local
        APIC, for time slices. CPUs wake each other with an inter-processor interrupt when there is work.

    Without the table, or with one CPU, none of this is used, and the local APIC only passes on the PIC. Except in Hyper-V:
        its messages also come through the local APIC.

    The BIOS can have used the I/O APIC in place of the PIC. DropBiosInterrupts() turns that off.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APIC_TIMER_VECTOR		0xF0	//The timer of another CPU.
#define APIC_WAKE_VECTOR		0xF1	//Another CPU has work for it.
#define APIC_STOP_VECTOR		0xF2	//The blue screen: halt.
#define APIC_FLUSH_VECTOR		0xF3	//Forget the page table entries: the first CPU has removed some.
#define VMBUS_VECTOR			0xF4	//From Hyper-V, see "HyperV/VMBus.h".
#define APIC_SPURIOUS_VECTOR	0xFF

namespace Smp {
	void FindCpus(void);		//After Acpi::Initialize(), before paging.
	void DropBiosInterrupts(void);	//After FindCpus(), also before paging.
	bool EnableApic(void);		//Turns the local APIC of the first CPU on, if it is not yet. False if there is none.
	uint Start(void);			//Starts the other CPUs, before the first program. Returns how many CPUs run.
	uint FoundCpus(void);

	void HandleInterrupt(uint uVector); //APIC_*_VECTOR, from IRQ_Handler().
	void Wake(uint uApicId);
	void StopOthers(void);		//The blue screen.

	//The other CPUs read the page tables again. Waits until all of them did. Only on the first CPU.
	void FlushOthers(void);

	//The first CPU must not get an interrupt from another CPU while it is in real mode, which has other vectors.
	void HoldInterrupts(bool bHold);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SMP_H_
#define _SMP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    More than one CPU. See "Documentation/Kernel/Scheduler-Design.md", and Scheduler.h for how they share the work.

    The ACPI MADT table lists the CPUs. The first CPU starts each other one with an INIT and two STARTUP messages
        through its local APIC: the other CPU starts in real mode in "ApStart.asm", which takes it to protected mode with
        paging, and then becomes the idle thread of that CPU.

    Device interrupts come from the 8259 PIC, and only to the first CPU, except those that IoApic::Route() has moved to the I/O
        APIC: the timer and the keyboard. Each other CPU has the timer of its local APIC, for time slices. CPUs wake each other with an inter-processor interrupt when there is work.

    The timer of the local APIC of the first CPU is an alarm: it interrupts once, when the next thread must wake up. Also
        with one CPU.

    Without the table none of this is used, and the local APIC only passes on the PIC.

    The BIOS can have used the I/O APIC in place of the PIC. DropBiosInterrupts() turns that off.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../Source/Core/Startup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APIC_TIMER_VECTOR		0xF0	//The alarm of the first CPU, or the timer of another one.
#define APIC_WAKE_VECTOR		0xF1	//Another CPU has work for it.
#define APIC_STOP_VECTOR		0xF2	//The blue screen: halt.
#define APIC_FLUSH_VECTOR		0xF3	//Forget the page table entries: the first CPU has removed some.
#define VMBUS_VECTOR			0xF4	//From Hyper-V, see "HyperV/VMBus.h".
#define APIC_ALARM_VECTOR		0xF5	//To the first CPU: another CPU has set an alarm, SetAlarm() sets its timer.
#define APIC_SPURIOUS_VECTOR	0xFF

namespace Smp {
	bool FindCpus(BootStatusMsg bootStatusMsg);		//After Acpi::Initialize(), before paging.
	bool DropBiosInterrupts(BootStatusMsg bootStatusMsg);	//After FindCpus(), also before paging.
	bool EnableApic(void);		//Turns the local APIC of the first CPU on, if it is not yet. False if there is none.
	uint Start(BootStatusMsg bootStatusMsg);			//Starts the other CPUs, before the first process. Returns how many CPUs run.
	uint FoundCpus(void);

	//Calls Scheduler::Tick() once after this time, instead of the last alarm, on the first CPU. From another CPU it asks the first
	//	one. Nothing without an APIC: the timer chip still calls it.
	void SetAlarm(uint uMicroseconds);

	void HandleInterrupt(uint uVector); //APIC_*_VECTOR, from IRQ_Handler().

	//For the interrupts of the I/O APIC, see IoApic.h. IsApicEnabled() is false without a usable local APIC.
	bool IsApicEnabled(void);
	uint CurrentApicId(void);		//Of the CPU that calls it.
	void EndOfInterrupt(void);		//Of an interrupt that the I/O APIC delivered.
	void AllowDeviceInterrupts(void);	//Lowers the task priority, so that the vectors of the I/O APIC get through. The CPUs that start later too.
	void Wake(uint uApicId);
	void StopOthers(void);		//The blue screen.

	//The other CPUs read the page tables again. Waits until all of them did. Only on the first CPU.
	void FlushOthers(void);

	//The first CPU must not get an interrupt from another CPU while it is in real mode, which has other vectors.
	void HoldInterrupts(bool bHold);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

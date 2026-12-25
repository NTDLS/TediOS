////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SMP_CPP_
#define _SMP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Finds the CPUs in the ACPI tables and starts them, see Smp.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Acpi.h"
#include "Efi.h"
#include "GDT.H"
#include "IDT.H"
#include "Locks.h"
#include "Paging.H"
#include "Scheduler.h"
#include "Processor.h"
#include "SysCall.H"
#include "Smp.h"

#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//This must match "ApStart.asm". The video BIOS uses the memory below it, see BIOS.cpp.
#define AP_START_ADDRESS	0x9000u

//Registers of the local APIC, as offsets in bytes.
#define APIC_ID				0x020
#define APIC_TPR			0x080	//Task priority: interrupts at or below it wait.
#define APIC_EOI			0x0B0
#define APIC_SVR			0x0F0	//Spurious vector, and the bit that enables the APIC.
#define APIC_ICR_LOW		0x300	//Sends an interrupt to another CPU. One register of 64 bits in x2APIC mode.
#define APIC_ICR_HIGH		0x310
#define APIC_LVT_TIMER		0x320
#define APIC_LVT_LINT0		0x350
#define APIC_LVT_LINT1		0x360
#define APIC_TIMER_INITIAL	0x380
#define APIC_TIMER_CURRENT	0x390
#define APIC_TIMER_DIVIDE	0x3E0

#define APIC_ENABLED		0x100
#define APIC_MASKED			0x10000
#define APIC_PERIODIC		0x20000
#define APIC_FROM_PIC		0x700	//LINT0: the PIC says which vector it is.
#define ICR_PENDING			0x1000
#define ICR_ASSERT			0x4000
#define ICR_FIXED			0x000
#define ICR_INIT			0x500
#define ICR_STARTUP			0x600
#define ICR_OTHERS			0xC0000	//To all CPUs but this one.

//The task priority of the first CPU at the start: only vectors from 0xF0 come through, which are ours. The BIOS can leave others pending.
#define TPR_NORMAL			0xE0
#define TPR_HOLD			0xF0
#define TPR_DEVICES			0x20	//Vectors from 0x30 on get through, those of the exceptions and the PIC (which do not care) do not.

//The I/O APIC: a register is selected by its number, then read or written through the window. As offsets in bytes.
#define IOAPIC_SELECT		0x00
#define IOAPIC_WINDOW		0x10
#define IOAPIC_VERSION		0x01	//Register. Bits 16 to 23: the last input.
#define IOAPIC_INPUTS		0x10	//Register, two for each input.
#define IOAPIC_DEFAULT		0xFEC00000
#define IOAPIC_MAX			4
#define IOAPIC_MODE_MASK	0x700	//How an input arrives: 0 and 0x100 are normal interrupts with a vector.

#define MSR_APIC_BASE		0x1B
#define MSR_EFER			0xC0000080	//Turns on 64-bit mode, and more.
#define EFER_LONG_ACTIVE	0x400		//Set by the processor.
#define MSR_APIC_X2			0x400	//x2APIC mode: its registers are MSRs from MSR_X2APIC on, and not in memory.
#define MSR_X2APIC			0x800
#define MSR_APIC_ENABLED	0x800

#define TIMER_PERIOD		5		//Milliseconds between the timer interrupts of the other CPUs.
#define CALIBRATE_TIME		20		//Milliseconds to measure the speed of the timer.
#define TICK_TIME			1000	//Microseconds, see StartTicking().

typedef struct _tag_Ap_Start_Data {	//ApStartData in "ApStart.asm".
	ushort uGdtLimit;
	uintptr_t uGdtBase;
	ushort uIdtLimit;
	uintptr_t uIdtBase;
	uint uCr0;
	uint uCr3;				//Of the kernel, its page tables are below 4 GB: the CPU is still in 32-bit mode then.
	uint uCr4;
	uint uEfer;
	uintptr_t uStack;
	uintptr_t uEntry;
} __attribute__((packed)) APSTARTDATA;

extern "C" void ApStartCode(void);
extern "C" void ApStartData(void);
extern "C" void ApStartCodeEnd(void);

//The interrupt stubs in "Start.asm".
extern "C" void apic_timer(void);
extern "C" void apic_wake(void);
extern "C" void apic_stop(void);
extern "C" void apic_flush(void);
extern "C" void apic_alarm(void);
extern "C" void apic_spurious(void);

//The GDT and IDT pointers of the kernel.
struct table_ptr {
	ushort uLimit;
	uintptr_t uBase;
} __attribute__((packed));
extern struct table_ptr gp;
extern struct table_ptr idtp;

static uint gApicPhysical;
static volatile uint *gApic;		//NULL until EnableApic().
static bool gX2Apic;				//The firmware of some new PCs leaves it on, and it can be impossible to turn off.
static bool gTicking;				//See StartTicking().
static uint gApicIds[MAX_CPUS];
static uint gFound;
static uint gIoApics[IOAPIC_MAX];
static uint gIoApicCount;
static uint gTaskPriority = TPR_NORMAL;
static uint gCountsPerMs;			//Of the APIC timer. 0 until it is measured.
static volatile uint gStartingCpu;
static volatile uint gFlushesLeft;	//The CPUs that FlushOthers() and RunOnOthers() wait for.
static void (* volatile gForOthers)(void);	//Of RunOnOthers(), NULL for a flush.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint ReadMsr(uint uNumber, uint *pHigh)
{
	uint uLow;
	__asm__ __volatile__ ("rdmsr" : "=a" (uLow), "=d" (*pHigh) : "c" (uNumber));
	return uLow;
}

static void WriteMsr(uint uNumber, uint uLow, uint uHigh)
{
	__asm__ __volatile__ ("wrmsr" : : "a" (uLow), "d" (uHigh), "c" (uNumber) : "memory");
}

static uint ReadApic(uint uRegister)
{
	uint uHigh;
	return gX2Apic ? ReadMsr(MSR_X2APIC + uRegister / 16, &uHigh) : gApic[uRegister / 4];
}

static void WriteApic(uint uRegister, uint uValue)
{
	if(gX2Apic)
	{
		WriteMsr(MSR_X2APIC + uRegister / 16, uValue, 0);
	}
	else{
		gApic[uRegister / 4] = uValue;
	}
}

static uint OwnApicId(void)
{
	return gX2Apic ? ReadApic(APIC_ID) : ReadApic(APIC_ID) >> 24;
}

static void SendIpi(uint uApicId, uint uCommand)
{
	if(gX2Apic)
	{
		//Writing an MSR does not wait until the other CPUs can see what was written to memory before it.
		__asm__ __volatile__ ("mfence; lfence" : : : "memory");
		WriteMsr(MSR_X2APIC + APIC_ICR_LOW / 16, uCommand, uApicId);
		return;
	}
	const uint uFlags = Irq_Save();
	while(ReadApic(APIC_ICR_LOW) & ICR_PENDING)
	{
		__asm__ __volatile__ ("pause");
	}
	WriteApic(APIC_ICR_HIGH, uApicId << 24);
	WriteApic(APIC_ICR_LOW, uCommand);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Smp::FindCpus(BootStatusMsg bootStatusMsg)
{
	gFound = 0;

	uint uEax = 1, uEbx, uEcx, uEdx;
	__asm__ __volatile__ ("cpuid" : "+a" (uEax), "=b" (uEbx), "=c" (uEcx), "=d" (uEdx));
	if(!(uEdx & (1 << 9)))
	{
	    bootStatusMsg(BMS_FAIL, "Advanced Programmable Interrupt Controller in unavailable.");
		return false; //No local APIC.
	}

	const byte *pMadt = Acpi::FindTable("APIC");
	if(!pMadt)
	{
	    bootStatusMsg(BMS_FAIL, "Advanced Programmable Interrupt Controller not found.");
		return false;
	}
	const uint uLength = *(const uint *)(pMadt + 4);
	gApicPhysical = *(const uint *)(pMadt + 36);
	for(const byte *pEntry = pMadt + 44; pEntry + 2 <= pMadt + uLength && pEntry[1] >= 2; pEntry += pEntry[1])
	{
		if(pEntry[0] == 0 && pEntry[1] >= 8 && (*(const uint *)(pEntry + 4) & 1) && gFound < MAX_CPUS)
		{
			gApicIds[gFound++] = pEntry[3]; //A CPU that can be used.
		}
		else if(pEntry[0] == 9 && pEntry[1] >= 16 && (*(const uint *)(pEntry + 8) & 1) && gFound < MAX_CPUS)
		{
			//The same for x2APIC mode. Most tables only have CPUs like this with an id that does not fit in the other entry.
			const uint uId = *(const uint *)(pEntry + 4);
			uint uKnown = 0;
			while(uKnown < gFound && gApicIds[uKnown] != uId)
			{
				uKnown++;
			}
			if(uKnown == gFound)
			{
				gApicIds[gFound++] = uId;
			}
		}
		else if(pEntry[0] == 1 && pEntry[1] >= 12 && gIoApicCount < IOAPIC_MAX)
		{
			gIoApics[gIoApicCount++] = *(const uint *)(pEntry + 4);
		}
		else if(pEntry[0] == 5 && pEntry[1] >= 12 && *(const uint *)(pEntry + 8) == 0)
		{
			gApicPhysical = *(const uint *)(pEntry + 4); //The APIC is at another address, below 4 GB.
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The kernel uses the old interrupt controller (PIC). Some BIOSes use the I/O APIC instead and leave it on, then the timer
//	also arrives with a vector of the BIOS, which the kernel has no handler for.
bool Smp::DropBiosInterrupts(BootStatusMsg bootStatusMsg)
{
	uint uEax = 1, uEbx, uEcx, uEdx;
	__asm__ __volatile__ ("cpuid" : "+a" (uEax), "=b" (uEbx), "=c" (uEcx), "=d" (uEdx));
	if(!(uEdx & (1 << 9)))
	{
		bootStatusMsg(BMS_FAIL, "The CPU has no local APIC.");
		return false;
	}
	if(!(uEdx & (1 << 5)))
	{
		bootStatusMsg(BMS_FAIL, "The CPU has no model specific registers (MSRs).");
		return false;
	}
	uint uHigh;
	const uint uBase = ReadMsr(MSR_APIC_BASE, &uHigh);
	if(!(uBase & MSR_APIC_ENABLED))
	{
		bootStatusMsg(BMS_FAIL, "The local APIC is turned off.");
		return false;
	}
	gX2Apic = (uBase & MSR_APIC_X2) != 0;
	if(gX2Apic)
	{
		bootStatusMsg(BMS_VERBOSE, "The local APIC is in x2APIC mode.");
	}
	if(uHigh != 0 && !gX2Apic)
	{
		bootStatusMsg(BMS_FAIL, "The local APIC is above 4 GB, which is not supported.");
		return false;
	}

	if(gIoApicCount == 0)
	{
		gIoApics[gIoApicCount++] = IOAPIC_DEFAULT; //Without the ACPI tables. The version displays if it is there.
	}
	for(uint uIndex = 0; uIndex < gIoApicCount; uIndex++)
	{
		volatile uint *pSelect = (volatile uint *)PhysicalToPointer(gIoApics[uIndex] + IOAPIC_SELECT);
		volatile uint *pWindow = (volatile uint *)PhysicalToPointer(gIoApics[uIndex] + IOAPIC_WINDOW);
		*pSelect = IOAPIC_VERSION;
		const uint uVersion = *pWindow;
		if((uVersion & 0xFF) == 0 || (uVersion & 0xFF) == 0xFF)
		{
			continue;
		}
		const uint uLast = (uVersion >> 16) & 0xFF;
		for(uint uInput = 0; uInput <= uLast; uInput++)
		{
			*pSelect = IOAPIC_INPUTS + uInput * 2;
			const uint uEntry = *pWindow;
			if((uEntry & IOAPIC_MODE_MASK) <= 0x100) //The others can be how the PIC reaches the CPU, or for the BIOS.
			{
				*pWindow = uEntry | APIC_MASKED;
			}
		}
	}

	//One that came before this still waits in the local APIC, and there it stays. If it was already on its way to the CPU,
	//	the spurious vector comes in its place.
	gApic = (volatile uint *)PhysicalToPointer(uBase & 0xFFFFF000); //Only here: the page tables of the kernel do not have it yet.
	IDT_Set_Gate(APIC_SPURIOUS_VECTOR, (uintptr_t)apic_spurious, KERNEL_CODE_SELECTOR, 0x8E);
	WriteApic(APIC_SVR, (ReadApic(APIC_SVR) & ~0xFFu) | APIC_SPURIOUS_VECTOR);
	WriteApic(APIC_TPR, gTaskPriority);
	if(Efi::Info())
	{
		//UEFI does not use the PIC, but its own timer in the local APIC.
		WriteApic(APIC_LVT_TIMER, APIC_MASKED | APIC_TIMER_VECTOR);
		WriteApic(APIC_TIMER_INITIAL, 0);
		WriteApic(APIC_SVR, APIC_ENABLED | APIC_SPURIOUS_VECTOR);
		WriteApic(APIC_LVT_LINT0, APIC_FROM_PIC);
	}
	gApic = NULL;

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Smp::FoundCpus(void)
{
	return gFound > 0 ? gFound : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//How far the APIC timer counts in a millisecond. It counts at the same speed on every CPU.
static void CalibrateTimer(void)
{
	WriteApic(APIC_TIMER_DIVIDE, 0x3); //Divided by 16.
	WriteApic(APIC_LVT_TIMER, APIC_MASKED | APIC_TIMER_VECTOR);

	uint uStart = GetTickCount();
	while(GetTickCount() == uStart)
	{
		__asm__ __volatile__ ("pause");
	}
	WriteApic(APIC_TIMER_INITIAL, 0xFFFFFFFF);
	const ui64 uBegin = GetMicroseconds();
	while(GetMicroseconds() - uBegin < CALIBRATE_TIME * 1000)
	{
		__asm__ __volatile__ ("pause");
	}
	const uint uCounted = 0xFFFFFFFF - ReadApic(APIC_TIMER_CURRENT);
	const ui64 uPassed = GetMicroseconds() - uBegin; //A virtual machine can stand still meanwhile, so it can be more than that.
	WriteApic(APIC_TIMER_INITIAL, 0);

	gCountsPerMs = (uint)((ui64)uCounted * 1000 / uPassed);
	if(gCountsPerMs < 200)
	{
		gCountsPerMs = 200;
	}
}

void Smp::SetAlarm(uint uMicroseconds)
{
	if(Scheduler::Cpu()->uIndex != 0)
	{
		//The timer of the first CPU is the alarm. This CPU asks it to set it, from the time that the scheduler has.
		if(gApic)
		{
			SendIpi(Scheduler::GetCpu(0)->uApicId, ICR_FIXED | ICR_ASSERT | APIC_ALARM_VECTOR);
		}
		return;
	}
	if(gTicking)
	{
		//Every millisecond in any case. What comes sooner than that stays.
		uMicroseconds = (uMicroseconds < TICK_TIME) ? uMicroseconds : TICK_TIME;
		const uint uLeft = ReadApic(APIC_TIMER_CURRENT);
		if(uLeft && uLeft <= (ui64)uMicroseconds * gCountsPerMs / 1000)
		{
			return;
		}
	}
	if(gCountsPerMs)
	{
		WriteApic(APIC_TIMER_INITIAL, (uint)((ui64)uMicroseconds * gCountsPerMs / 1000) + 1); //Writing 0 would stop it.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where another CPU continues after "ApStart.asm", on the stack of its idle thread. Interrupts are off.
static void ApEntry(void)
{
	if(gX2Apic)
	{
		uint uHigh;
		const uint uBase = ReadMsr(MSR_APIC_BASE, &uHigh);
		WriteMsr(MSR_APIC_BASE, uBase | MSR_APIC_ENABLED | MSR_APIC_X2, uHigh);
	}
	GDT_InstallCpu(gStartingCpu); //From now on, Scheduler::Cpu() knows this CPU.
	SysCall_InstallCpu();
	CPU->EnableWriteCombining(); //All CPUs must agree on what the flags of a page mean.

	//The FPU starts clean, and TS is set: the first thread that uses it traps, see Scheduler::HandleFpuTrap().
	uintptr_t uCr0;
	__asm__ __volatile__ ("fninit; movq %%cr0, %0" : "=r" (uCr0));
	__asm__ __volatile__ ("movq %0, %%cr0" : : "r" (uCr0 | 0x08u));

	WriteApic(APIC_SVR, APIC_ENABLED | APIC_SPURIOUS_VECTOR);
	WriteApic(APIC_TPR, TPR_DEVICES); //The BIOS has left nothing waiting on this CPU.
	WriteApic(APIC_LVT_LINT0, APIC_MASKED); //The PIC only interrupts the first CPU.
	WriteApic(APIC_LVT_LINT1, APIC_MASKED);
	WriteApic(APIC_TIMER_DIVIDE, 0x3);
	WriteApic(APIC_LVT_TIMER, APIC_PERIODIC | APIC_TIMER_VECTOR);
	WriteApic(APIC_TIMER_INITIAL, gCountsPerMs * TIMER_PERIOD);

	Scheduler::RunCpu(); //Does not return.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Smp::EnableApic(void)
{
	if(gApic)
	{
		return true;
	}
	if(gFound == 0 || !(gApic = (volatile uint *)Paging_MapRegisters(gApicPhysical)))
	{
		return false;
	}

	IDT_Set_Gate(APIC_TIMER_VECTOR, (uintptr_t)apic_timer, KERNEL_CODE_SELECTOR, 0x8E);
	IDT_Set_Gate(APIC_WAKE_VECTOR, (uintptr_t)apic_wake, KERNEL_CODE_SELECTOR, 0x8E);
	IDT_Set_Gate(APIC_STOP_VECTOR, (uintptr_t)apic_stop, KERNEL_CODE_SELECTOR, 0x8E);
	IDT_Set_Gate(APIC_FLUSH_VECTOR, (uintptr_t)apic_flush, KERNEL_CODE_SELECTOR, 0x8E);
	IDT_Set_Gate(APIC_ALARM_VECTOR, (uintptr_t)apic_alarm, KERNEL_CODE_SELECTOR, 0x8E);
	IDT_Set_Gate(APIC_SPURIOUS_VECTOR, (uintptr_t)apic_spurious, KERNEL_CODE_SELECTOR, 0x8E); //DropBiosInterrupts() can have done nothing.

	//The first CPU keeps getting the interrupts of the PIC through LINT0, as the BIOS set it up.
	WriteApic(APIC_SVR, APIC_ENABLED | APIC_SPURIOUS_VECTOR);
	WriteApic(APIC_TPR, gTaskPriority);
	Scheduler::SetFirstApicId(OwnApicId());
	CalibrateTimer();
	WriteApic(APIC_LVT_TIMER, APIC_TIMER_VECTOR); //Once each time, see SetAlarm().
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Smp::StartTicking(void)
{
	if(!EnableApic())
	{
		return false;
	}
	const uint uFlags = Irq_Save();
	gTicking = true;
	SetAlarm(TICK_TIME);
	Irq_Restore(uFlags);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Smp::Start(BootStatusMsg bootStatusMsg)
{
    char sText[96];

	if(!EnableApic() || gFound < 2)
	{
        bootStatusMsg(BMS_VERBOSE, "1 CPU (non SMP).");
		return 1;
	}
	const uint uFirstId = OwnApicId();

	//Paging and the tables of the kernel, as this CPU has them. Only the stack differs per CPU.
	memcpy(PhysicalToPointer(AP_START_ADDRESS), (const void *)ApStartCode, (uintptr_t)ApStartCodeEnd - (uintptr_t)ApStartCode);
	APSTARTDATA *pData = (APSTARTDATA *)PhysicalToPointer(AP_START_ADDRESS + ((uintptr_t)ApStartData - (uintptr_t)ApStartCode));
	pData->uGdtLimit = gp.uLimit;
	pData->uGdtBase = gp.uBase;
	pData->uIdtLimit = idtp.uLimit;
	pData->uIdtBase = idtp.uBase;
	uintptr_t uControl;
	__asm__ __volatile__ ("movq %%cr0, %0" : "=r" (uControl));
	pData->uCr0 = (uint)uControl & ~0x08u; //TS
	__asm__ __volatile__ ("movq %%cr4, %0" : "=r" (uControl));
	pData->uCr4 = (uint)uControl;
	uint uEfer, uEferHigh;
	__asm__ __volatile__ ("rdmsr" : "=a" (uEfer), "=d" (uEferHigh) : "c" (MSR_EFER));
	pData->uEfer = uEfer & ~EFER_LONG_ACTIVE;
	pData->uCr3 = (uint)PointerToPhysical(Paging_KernelSpace());
	pData->uEntry = (uintptr_t)ApEntry;

	uint uIndex = 1;
	for(uint uCpu = 0; uCpu < gFound && uIndex < MAX_CPUS; uCpu++)
	{
		const uint uApicId = gApicIds[uCpu];
		if(uApicId == uFirstId)
		{
			continue;
		}
		if(!(pData->uStack = Scheduler::PrepareCpu(uIndex, uApicId)))
		{
			break;
		}
		gStartingCpu = uIndex;
		const PERCPU *pCpu = Scheduler::GetCpu(uIndex);

		SendIpi(uApicId, ICR_INIT | ICR_ASSERT);
		(void)Scheduler::Sleep(10, false);
		for(uint uTry = 0; uTry < 2 && !pCpu->bOnline; uTry++)
		{
			SendIpi(uApicId, ICR_STARTUP | ICR_ASSERT | (AP_START_ADDRESS >> 12));
			const uint uStart = GetTickCount();
			while(!pCpu->bOnline && GetTickCount() - uStart < 100)
			{
				(void)Scheduler::Sleep(1, false);
			}
		}
		if(!pCpu->bOnline)
		{
            snprintf(sText, sizeof(sText), "The CPU with APIC id %u did not start.", uApicId);
            bootStatusMsg(BMS_FAIL, sText);
			Serial->Log("%s", sText);
			break; //It could still start later, on the stack of the next one.
		}
		uIndex++;
	}

	const uint uRunning = Scheduler::CpuCount();

	snprintf(sText, sizeof(sText), "%u found CPUs, %u running.", gFound, uRunning);
	bootStatusMsg(BMS_VERBOSE, sText);
	Serial->Log("%s", sText);
	return uRunning;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Smp::HandleInterrupt(uint uVector)
{
	switch(uVector)
	{
		case APIC_TIMER_VECTOR:
			if(Scheduler::Cpu()->uIndex == 0)
			{
				Scheduler::AlarmRang();
				if(gTicking)
				{
					Timer_Tick();
					SetAlarm(TICK_TIME);
				}
			}
			else{
				Scheduler::TickCpu();
			}
			break;
		case APIC_ALARM_VECTOR:
			Scheduler::SetAlarmTimer();
			break;
		case APIC_FLUSH_VECTOR:
		{
			if(gForOthers)
			{
				gForOthers();
			}
			uintptr_t uDirectory;
			__asm__ __volatile__ ("movq %%cr3, %0; movq %0, %%cr3" : "=r" (uDirectory) : : "memory");
			__asm__ __volatile__ ("lock; decl %0" : "+m" (gFlushesLeft) : : "memory", "cc");
			break;
		}
		case APIC_STOP_VECTOR:
			for(;;)
			{
				__asm__ __volatile__ ("cli; hlt");
			}
		case APIC_SPURIOUS_VECTOR:
			return; //Gets no end of interrupt.
	}
	WriteApic(APIC_EOI, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Smp::IsApicEnabled(void)
{
	return gApic != NULL;
}

uint Smp::CurrentApicId(void)
{
	return gApic ? OwnApicId() : 0;
}

void Smp::EndOfInterrupt(void)
{
	if(gApic)
	{
		WriteApic(APIC_EOI, 0);
	}
}

//The task priority was 0xE0 until now: that keeps what the BIOS left waiting in the local APIC from arriving, and the PIC is not
//	held back by it. The stubs of the vectors that nobody uses end such an interrupt now.
void Smp::AllowDeviceInterrupts(void)
{
	if(gTaskPriority == TPR_DEVICES)
	{
		return;
	}
	Scheduler::PinToFirstCpu(); //The register is of the CPU that writes to it.
	const uint uFlags = Irq_Save();
	gTaskPriority = TPR_DEVICES;
	if(gApic)
	{
		WriteApic(APIC_TPR, gTaskPriority);
	}
	Irq_Restore(uFlags);
	Scheduler::UnpinFromFirstCpu();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Smp::Wake(uint uApicId)
{
	if(gApic)
	{
		SendIpi(uApicId, ICR_FIXED | ICR_ASSERT | APIC_WAKE_VECTOR);
	}
}

void Smp::StopOthers(void)
{
	if(gApic)
	{
		SendIpi(0, ICR_OTHERS | ICR_FIXED | ICR_ASSERT | APIC_STOP_VECTOR);
	}
	Locks_Panic(); //One of them can have a lock that this one needs for the blue screen.
}

void Smp::RunOnOthers(void (*pFunction)(void))
{
	Bkl::Enter();
	gForOthers = pFunction;
	FlushOthers();
	gForOthers = NULL;
	Bkl::Leave();
}

void Smp::FlushOthers(void)
{
	const uint uOthers = Scheduler::CpuCount() - 1;
	if(!gApic || uOthers == 0)
	{
		return;
	}
	//One at a time, and not while a CPU is in the BIOS, where it does not answer: CallBIOS() has this lock too. A CPU that waits for it answers.
	Bkl::Enter();
	gFlushesLeft = uOthers;
	SendIpi(0, ICR_OTHERS | ICR_FIXED | ICR_ASSERT | APIC_FLUSH_VECTOR);
	while(gFlushesLeft > 0)
	{
		__asm__ __volatile__ ("pause");
	}
	Bkl::Leave();
}

void Smp::HoldInterrupts(bool bHold)
{
	if(gApic)
	{
		WriteApic(APIC_TPR, bHold ? TPR_HOLD : gTaskPriority);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

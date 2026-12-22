////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The lock for kernel data that other CPUs use too, see Locks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "BSOD.h"
#include "GDT.H"
#include "Locks.h"
#include "Scheduler.h"
#include "Smp.h"

#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static KLOCK *gRegistry[KLOCK_REGISTRY_MAX];
static volatile uint gRegistered;
static char gFailure[160];	//The text of the blue screen, which needs it after this function is gone.
static volatile uint gPanicCpu;	//The CPU with the blue screen plus one, 0 if there is none.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Locks_Panic(void)
{
	gPanicCpu = GDT_CpuIndex() + 1;
}

bool Locks_InPanic(void)
{
	return gPanicCpu && gPanicCpu == GDT_CpuIndex() + 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void KLock_Init(KLOCK *pLock, const char *sName, uint uRank)
{
	pLock->uNext = 0;
	pLock->uServing = 0;
	pLock->uOwner = 0;
	pLock->pCaller = NULL;
	pLock->sName = sName;
	pLock->uRank = uRank;
	pLock->uAcquired = 0;
	pLock->uContended = 0;
	const uint uIndex = AtomicAdd(&gRegistered, 1);
	if(uIndex < KLOCK_REGISTRY_MAX)
	{
		gRegistry[uIndex] = pLock;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Stops the kernel for a lock that is used wrongly. The text says which lock, and the CPU's own list of held locks tells the rest.
static void Fail(const KLOCK *pLock, const char *sWhat, uint uCpu)
{
	Smp::StopOthers(); //First: the log below takes a lock too.
	const PERCPU *pCpu = Scheduler::GetCpu(uCpu);
	snprintf(gFailure, sizeof(gFailure), "Lock '%s' (rank %u): %s. CPU %u, owner CPU %d, taken at %p, %u locks held.", pLock->sName,
		pLock->uRank, sWhat, uCpu, (int)pLock->uOwner - 1, pLock->pCaller, pCpu->uLocksHeld);
	Serial->Log("%s", gFailure);
	BSOD(gFailure);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint KLock_Acquire(KLOCK *pLock)
{
	const uint uFlags = Irq_Save();
	if(Locks_InPanic())
	{
		return uFlags;
	}
	const uint uCpu = GDT_CpuIndex();
	PERCPU *pCpu = Scheduler::Cpu();

	if(pLock->uOwner == uCpu + 1)
	{
		Fail(pLock, "taken again by the CPU that has it", uCpu);
	}
	if(pCpu->uLocksHeld >= KLOCK_HELD_MAX)
	{
		Fail(pLock, "too many locks held at once", uCpu);
	}
	if(pCpu->uLocksHeld && ((const KLOCK *)pCpu->pLocks[pCpu->uLocksHeld - 1])->uRank >= pLock->uRank)
	{
		Fail(pLock, "taken in the wrong order, the CPU has a lock of the same or a higher rank", uCpu);
	}

	const uint uTicket = AtomicAdd(&pLock->uNext, 1);
	bool bWaited = false;
	for(uint uSpin = 0; AtomicLoad(&pLock->uServing) != uTicket; uSpin++)
	{
		bWaited = true;
		__asm__ __volatile__ ("pause" : : : "memory"); //Tells the CPU, and a hypervisor, that it spins.
		if(uSpin > KLOCK_SPIN_LIMIT)
		{
			Fail(pLock, "waited for too long", uCpu);
		}
	}

	pLock->uOwner = uCpu + 1;
	pLock->pCaller = __builtin_return_address(0);
	pLock->uAcquired++;
	pLock->uContended += bWaited ? 1 : 0;
	pCpu->pLocks[pCpu->uLocksHeld++] = pLock;
	return uFlags;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void KLock_Release(KLOCK *pLock, uint uFlags)
{
	if(Locks_InPanic())
	{
		Irq_Restore(uFlags);
		return;
	}
	const uint uCpu = GDT_CpuIndex();
	PERCPU *pCpu = Scheduler::Cpu();
	if(pLock->uOwner != uCpu + 1)
	{
		Fail(pLock, "given back by a CPU that does not have it", uCpu);
	}
	if(!pCpu->uLocksHeld || pCpu->pLocks[pCpu->uLocksHeld - 1] != pLock)
	{
		Fail(pLock, "not given back in the opposite order of taking", uCpu);
	}
	pCpu->uLocksHeld--;
	pLock->uOwner = 0;
	AtomicStore(&pLock->uServing, pLock->uServing + 1);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool KLock_IsHeld(const KLOCK *pLock)
{
	return pLock->uOwner == GDT_CpuIndex() + 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The big kernel lock, see Locks.h.

#define BKL_REPORT_SPINS	(1u << 26)	//Rounds of waiting before it says so in the log, and then after as many again.

static volatile uint gBklLocked;
static volatile uint gBklOwner;			//The CPU plus one, 0 for nobody.
static volatile uint gBklDepth;
static const void * volatile gBklCaller;	//Where the owner took it.

//Takes it for this CPU, which does not have it. The first of the tries with the interrupts as they were, then each of the
//	others with the interrupts let in for a moment.
static void Acquire(uint uCpu, const void *pCaller)
{
	if(Scheduler::Cpu()->uLocksHeld)
	{
		Fail((const KLOCK *)Scheduler::Cpu()->pLocks[0], "the CPU has it, and wants the kernel lock, which comes first", uCpu);
	}
	for(uint uSpin = 1; AtomicExchange(&gBklLocked, 1); uSpin++)
	{
		while(AtomicLoad(&gBklLocked))
		{
			__asm__ __volatile__ ("sti; pause; pause; pause; pause; cli" : : : "memory"); //An interrupt is taken after the sti.
			if(++uSpin % BKL_REPORT_SPINS == 0)
			{
				Scheduler::Cpu()->bReportsLock = true;
				Serial->Log("CPU %u waits for the kernel lock, which CPU %d has had since %p.", uCpu, (int)gBklOwner - 1, gBklCaller);
				Scheduler::Cpu()->bReportsLock = false;
			}
		}
	}
	gBklOwner = uCpu + 1;
	gBklCaller = pCaller;
}

//Is this CPU one that must not take the lock now? The blue screen, and the message above.
static bool Exempt(void)
{
	return Locks_InPanic() || Scheduler::Cpu()->bReportsLock;
}

void Bkl::Enter(void)
{
	const uint uFlags = Irq_Save();
	const uint uCpu = GDT_CpuIndex();
	if(Exempt())
	{
		//Nothing, and Leave() does nothing either.
	}
	else if(gBklOwner == uCpu + 1)
	{
		gBklDepth++;
	}
	else{
		Acquire(uCpu, __builtin_return_address(0));
		gBklDepth = 1;
	}
	Irq_Restore(uFlags);
}

void Bkl::Leave(void)
{
	const uint uFlags = Irq_Save();
	if(Exempt())
	{
		Irq_Restore(uFlags);
		return;
	}
	if(gBklOwner != GDT_CpuIndex() + 1 || gBklDepth == 0)
	{
		BSOD("The kernel lock was given back by a CPU that does not have it.");
	}
	if(--gBklDepth == 0)
	{
		gBklOwner = 0;
		AtomicStore(&gBklLocked, 0);
	}
	Irq_Restore(uFlags);
}

uint Bkl::ReleaseAll(void)
{
	const uint uFlags = Irq_Save();
	uint uDepth = 0;
	if(gBklOwner == GDT_CpuIndex() + 1)
	{
		uDepth = gBklDepth;
		gBklDepth = 0;
		gBklOwner = 0;
		AtomicStore(&gBklLocked, 0);
	}
	Irq_Restore(uFlags);
	return uDepth;
}

void Bkl::Reacquire(uint uDepth)
{
	if(uDepth && !Locks_InPanic())
	{
		const uint uFlags = Irq_Save();
		Acquire(GDT_CpuIndex(), __builtin_return_address(0));
		gBklDepth = uDepth;
		Irq_Restore(uFlags);
	}
}

void Bkl::AssertFree(const char *sWhere)
{
	if(gBklOwner == GDT_CpuIndex() + 1)
	{
		snprintf(gFailure, sizeof(gFailure), "A process was resumed with the kernel lock held (depth %u, since %p), at %s.", gBklDepth, gBklCaller, sWhere);
		BSOD(gFailure);
	}
}

bool Bkl::IsHeld(void)
{
	return gBklOwner == GDT_CpuIndex() + 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void KLock_Dump(void)
{
	const uint uCount = gRegistered < KLOCK_REGISTRY_MAX ? gRegistered : KLOCK_REGISTRY_MAX;
	Serial->Log("Locks: %u.", uCount);
	Serial->Log("  Kernel lock: CPU %d has it, depth %u, since %p.", (int)gBklOwner - 1, gBklDepth, gBklCaller);
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		const KLOCK *pLock = gRegistry[uIndex];
		Serial->Log("  %s (rank %u): taken %u times, %u of them had to wait.", pLock->sName, pLock->uRank, pLock->uAcquired,
			pLock->uContended);
	}
}

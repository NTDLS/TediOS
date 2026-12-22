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

void KLock_Dump(void)
{
	const uint uCount = gRegistered < KLOCK_REGISTRY_MAX ? gRegistered : KLOCK_REGISTRY_MAX;
	Serial->Log("Locks: %u.", uCount);
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		const KLOCK *pLock = gRegistry[uIndex];
		Serial->Log("  %s (rank %u): taken %u times, %u of them had to wait.", pLock->sName, pLock->uRank, pLock->uAcquired,
			pLock->uContended);
	}
}

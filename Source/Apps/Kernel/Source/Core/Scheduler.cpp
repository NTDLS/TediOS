////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_CPP_
#define _SCHEDULER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Threads, wait queues, time slices and the CPUs that run them, see Scheduler.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "BSOD.h"
#include "GDT.H"
#include "Loader.H"
#include "Locks.h"
#include "MemoryManager.h"
#include "Paging.H"
#include "Processor.h"
#include "Scheduler.h"
#include "Smp.h"
#include "SysCall.H"

#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STACK_GUARD			0x5AFE57ACu	//At the bottom of each stack, to catch an overflow.
#define IDLE_STACK_SIZE		8192
#define CPU_STACK_SIZE		16384			//The idle thread of another CPU, which also starts the CPU on it.

typedef struct _tag_Ready_Queue {
	THREAD * volatile pFirst;
	THREAD *pLast;
} READYQUEUE;

static PERCPU gCpus[MAX_CPUS];
static THREAD gBootThread;
static THREAD *gAllThreads;
static KLOCK gAllLock;
static bool gRunning;
static WAITQUEUE gSleepQueue;		//Nobody wakes it, only the timeouts.
static bool gAlarmSet;				//Smp::SetAlarm() was called for gAlarmTime, and that has not come yet.
static uint gAlarmTime;
static uint gNextThreadId = 1;

//The ready threads, see Scheduler.h. The lock also covers each switch: Schedule() takes it, and the thread that runs
//	next gives it back, so that no other CPU can take a thread from a queue before its registers are saved.
static SPINLOCK gReadyLock;
static READYQUEUE gKernelQueue;		//Only for the first CPU.
static READYQUEUE gProcessQueue;	//For every CPU.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Irq_Save(void)
{
	uintptr_t uFlags;
	__asm__ __volatile__ ("pushfq; popq %0; cli" : "=r" (uFlags) : : "memory");
	return (uint)uFlags; //The upper half is not used.
}

void Irq_Restore(uint uFlags)
{
	__asm__ __volatile__ ("pushq %0; popfq" : : "r" ((uintptr_t)uFlags) : "memory", "cc");
}

void Spin_Acquire(SPINLOCK *pLock)
{
	for(;;)
	{
		uint uWas = 1;
		__asm__ __volatile__ ("xchgl %0, %1" : "+r" (uWas), "+m" (pLock->uLocked) : : "memory");
		if(!uWas)
		{
			return;
		}
		while(pLock->uLocked)
		{
			__asm__ __volatile__ ("pause" : : : "memory"); //Tells the CPU, and a hypervisor, that it spins.
		}
	}
}

void Spin_Release(SPINLOCK *pLock)
{
	__asm__ __volatile__ ("" : : : "memory");
	pLock->uLocked = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PERCPU *Scheduler::Cpu(void)
{
	return &gCpus[GDT_CpuIndex()];
}

const PERCPU *Scheduler::GetCpu(uint uIndex)
{
	return &gCpus[uIndex < MAX_CPUS ? uIndex : 0];
}

THREAD *Scheduler::Current(void)
{
	return Cpu()->pCurrent;
}

bool Scheduler::IsRunning(void)
{
	return gRunning;
}

bool Scheduler::IsFirstCpu(void)
{
	return GDT_CpuIndex() == 0;
}

uint Scheduler::IdleTime(uint uIndex)
{
	//With the lock, so that the idle thread does not start or stop between the two parts of the sum.
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gReadyLock);
	const PERCPU *pCpu = &gCpus[uIndex];
	uint uTime = 0;
	if(pCpu->pIdle)
	{
		ui64 uMicroseconds = pCpu->pIdle->uCpuMicroseconds + ((pCpu->pCurrent == pCpu->pIdle) ? GetMicroseconds() - pCpu->pIdle->uRunStartMicroseconds : 0);
		uTime = (uint)(uMicroseconds / 1000);
	}
	Spin_Release(&gReadyLock);
	Irq_Restore(uFlags);
	return uTime;
}

uint Scheduler::CpuCount(void)
{
	uint uCount = 0;
	for(uint uCpu = 0; uCpu < MAX_CPUS; uCpu++)
	{
		uCount += gCpus[uCpu].bOnline ? 1 : 0;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Push(READYQUEUE *pQueue, THREAD *pThread, bool bFront)
{
	pThread->pNext = NULL;
	if(!pQueue->pFirst)
	{
		pQueue->pFirst = pQueue->pLast = pThread;
	}
	else if(bFront)
	{
		pThread->pNext = pQueue->pFirst;
		pQueue->pFirst = pThread;
	}
	else{
		pQueue->pLast->pNext = pThread;
		pQueue->pLast = pThread;
	}
}

static THREAD *Pop(READYQUEUE *pQueue)
{
	THREAD *pThread = pQueue->pFirst;
	if(pThread)
	{
		pQueue->pFirst = pThread->pNext;
		if(!pQueue->pFirst)
		{
			pQueue->pLast = NULL;
		}
	}
	return pThread;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A CPU other than pSkip that halts and was not woken yet. The other CPUs first, to keep the first one for the kernel.
static PERCPU *FindIdleCpu(PERCPU *pSkip)
{
	for(uint uCpu = MAX_CPUS; uCpu-- > 0;)
	{
		PERCPU *pCpu = &gCpus[uCpu];
		if(pCpu != pSkip && pCpu->bOnline && pCpu->pCurrent == pCpu->pIdle && !pCpu->bKicked)
		{
			return pCpu;
		}
	}
	return NULL;
}

//A process waits, and no CPU is free to take it: the current process should make way when its time is up.
static bool ProcessesWait(void)
{
	return gProcessQueue.pFirst && !FindIdleCpu(NULL);
}

static void Kick(PERCPU *pCpu)
{
	pCpu->bKicked = true;
	if(pCpu != Scheduler::Cpu())
	{
		Smp::Wake(pCpu->uApicId);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Puts a thread in its ready queue, and wakes a CPU for it. gReadyLock must be held.
static void Enqueue(THREAD *pThread, bool bFront)
{
	pThread->uState = THREAD_READY;
	if(!pThread->bPinned)
	{
		Push(&gProcessQueue, pThread, bFront);
		PERCPU *pIdle = FindIdleCpu(Scheduler::Cpu());
		if(pIdle)
		{
			Kick(pIdle);
		}
		else if(bFront)
		{
			//A thread that was woken must not wait for the end of a time slice of a process that spins: this CPU, which woke it, switches at its
			//	next safe point (the way back to a process) and puts the one that ran at the end of the queue.
			Scheduler::Cpu()->bSwitchWanted = true;
		}
	}
	else{
		Push(&gKernelQueue, pThread, bFront);
		PERCPU *pFirst = &gCpus[0];
		pFirst->bSwitchWanted = true;
		//Also when it runs a process: without the interrupt, the thread would wait for the next one of the timer. That is a
		//	millisecond, but in a virtual machine it can be 16.
		if(!pFirst->bKicked && (pFirst->pCurrent == pFirst->pIdle || pFirst != Scheduler::Cpu()))
		{
			Kick(pFirst);
		}
	}
}

//A woken thread goes to the front, so that waiting for the user or a device stays quick. Interrupts must be off.
static void MakeReady(THREAD *pThread, bool bFront)
{
	if(pThread->bIdle)
	{
		pThread->uState = THREAD_READY;
		return; //Runs when nothing else can.
	}
	Spin_Acquire(&gReadyLock);
	Enqueue(pThread, bFront);
	Spin_Release(&gReadyLock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The registers of the FPU and of SSE, which a thread keeps when another one runs.

static byte *FpuArea(THREAD *pThread)
{
	return (byte *)(((uintptr_t)pThread->Fpu + 15) & ~(uintptr_t)15);
}

static void SaveFpu(THREAD *pThread)
{
	__asm__ __volatile__ ("fxsave64 (%0)" : : "r" (FpuArea(pThread)) : "memory");
}

static void RestoreFpu(THREAD *pThread)
{
	__asm__ __volatile__ ("fxrstor64 (%0)" : : "r" (FpuArea(pThread)) : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Runs the next ready thread, or the idle thread. Interrupts must be off. The current thread keeps running if it can and
//	nothing else waits for this CPU, or it is blocked, or it goes to the back of its ready queue.
static void Schedule(void)
{
	PERCPU *pCpu = Scheduler::Cpu();
	THREAD *pCurrent = pCpu->pCurrent;

	if(pCurrent->pStack && *(uint *)pCurrent->pStack != STACK_GUARD)
	{
		BSOD("A kernel thread overflowed its stack.");
	}

	Spin_Acquire(&gReadyLock);

	THREAD *pNext = (pCpu->uIndex == 0) ? Pop(&gKernelQueue) : NULL;
	if(!pNext)
	{
		pNext = Pop(&gProcessQueue);
	}

	const bool bRunning = (pCurrent->uState == THREAD_RUNNING);
	if(!pNext)
	{
		//A thread that may only run on the first CPU waits for it, in the kernel queue.
		const bool bMayStay = bRunning && !(pCurrent->bPinned && pCpu->uIndex != 0);
		pNext = bMayStay ? pCurrent : pCpu->pIdle;
	}
	if(bRunning && pNext != pCurrent)
	{
		if(pCurrent->bIdle)
		{
			pCurrent->uState = THREAD_READY;
		}
		else{
			Enqueue(pCurrent, false);
		}
	}

	pCpu->bSwitchWanted = (pCpu->uIndex == 0 && gKernelQueue.pFirst);
	pCpu->bKicked = false;
	pNext->uState = THREAD_RUNNING;
	pNext->uCpu = pCpu->uIndex;

	uint uBkl = 0; //How often this thread had the kernel lock, which it gives back to the next thread. It takes it again below.
	if(pNext != pCurrent)
	{
		uBkl = Bkl::ReleaseAll();
		const uint uNow = GetTickCount();
		const ui64 uNowMicroseconds = GetMicroseconds();
		pCurrent->uCpuMicroseconds += uNowMicroseconds - pCurrent->uRunStartMicroseconds;
		pNext->uRunStartMicroseconds = uNowMicroseconds;
		pCpu->uSliceStart = uNow;

		//With TS clear, the thread used the FPU since it started running. Its state goes with it, to any CPU. With TS
		//	set, the next FPU instruction traps, see HandleFpuTrap().
		uintptr_t uCr0;
		__asm__ __volatile__ ("movq %%cr0, %0" : "=r" (uCr0));
		if(!(uCr0 & 0x08u))
		{
			SaveFpu(pCurrent);
			pCurrent->bFpuUsed = true;
			__asm__ __volatile__ ("movq %0, %%cr0" : : "r" (uCr0 | 0x08u));
		}

		pCpu->pCurrent = pNext;
		if(pNext->uCr3 != pCurrent->uCr3)
		{
			__asm__ __volatile__ ("movq %0, %%cr3" : : "r" (pNext->uCr3) : "memory");
		}
		if(pNext->uStackTop)
		{
			GDT_SetKernelStack(pNext->uStackTop);
		}

		SwitchTo(pCurrent, pNext);
		//pCurrent runs again, maybe on another CPU: pCpu is not valid anymore.
	}

	Spin_Release(&gReadyLock);
	Bkl::Reacquire(uBkl); //After the ready lock: the CPU that has the kernel lock may want it.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where every new thread starts, with interrupts off and gReadyLock held from Schedule().
static void ThreadStart(void)
{
	Spin_Release(&gReadyLock);
	THREAD *pThread = Scheduler::Current();
	if(!pThread->bIdle)
	{
		Bkl::Reacquire(1); //A thread starts in the kernel.
	}
	__asm__ __volatile__ ("sti");
	pThread->pEntry(pThread->pArgument);

	//Ended. Its stack stays, it is still in use until the switch.
	Irq_Save();
	pThread->uState = THREAD_DEAD;
	Schedule();
	for(;;);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void IdleThread(void *pArgument)
{
	PERCPU *pCpu = Scheduler::Cpu();
	for(;;)
	{
		__asm__ __volatile__ ("cli");
		pCpu->bKicked = false;
		if((pCpu->uIndex == 0 && gKernelQueue.pFirst) || gProcessQueue.pFirst)
		{
			Schedule();
			__asm__ __volatile__ ("sti");
		}
		else{
			//Interrupts only start after the next instruction, so a wake can not come between the check and the halt.
			__asm__ __volatile__ ("sti; hlt");
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void AddToAll(THREAD *pThread)
{
	const uint uFlags = KLock_Acquire(&gAllLock);
	pThread->pNextOfAll = gAllThreads;
	gAllThreads = pThread;
	KLock_Release(&gAllLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

THREAD *Scheduler::CreateThread(const char *sName, void (*pEntry)(void *pArgument), void *pArgument, uint uStackSize,
	struct _tag_Process *pProcess, PAGEENTRY *pDirectory)
{
	THREAD *pThread = (THREAD *)calloc(1, sizeof(THREAD));
	byte *pStack = (byte *)malloc(uStackSize);
	if(!pThread || !pStack)
	{
		if(pThread) free(pThread);
		if(pStack) free(pStack);
		return NULL;
	}
	pThread->sName = sName;
	pThread->pStack = pStack;
	pThread->uStackSize = uStackSize;
	pThread->pEntry = pEntry;
	pThread->uId = gNextThreadId++;
	pThread->pArgument = pArgument;
	pThread->uSysCall = NO_SYSCALL;
	pThread->pProcess = pProcess;
	pThread->uCr3 = PointerToPhysical(pDirectory ? pDirectory : Paging_KernelSpace());
	pThread->uStackTop = pProcess ? (uintptr_t)(pStack + uStackSize) : 0;
	pThread->bIdle = (pEntry == IdleThread);
	*(uint *)pStack = STACK_GUARD;

	//As if it had called SwitchTo(): the registers that SwitchTo() pops, then its return address.
	uintptr_t *pTop = (uintptr_t *)(pStack + uStackSize);
	*--pTop = 0;					//Never used: ThreadStart() does not return.
	*--pTop = (uintptr_t)ThreadStart;
	for(int iRegister = 0; iRegister < 6; iRegister++)
	{
		*--pTop = 0;				//rbp, rbx and r12 to r15.
	}
	*--pTop = 0x002;				//The flags, with interrupts off.
	pThread->uStack = (uintptr_t)pTop;

	AddToAll(pThread);
	if(!pThread->bIdle)
	{
		const uint uFlags = Irq_Save();
		MakeReady(pThread, false);
		Irq_Restore(uFlags);
	}
	return pThread;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Scheduler::Initialize(BootStatusMsg bootStatusMsg)
{
	memset(gCpus, 0, sizeof(gCpus));
	KLock_Init(&gAllLock, "threads", LOCK_RANK_THREADS);
	memset(&gBootThread, 0, sizeof(gBootThread));
	gBootThread.sName = "Boot";
	gBootThread.uId = gNextThreadId++;
	gBootThread.uState = THREAD_RUNNING;
	gBootThread.uCr3 = PointerToPhysical(Paging_KernelSpace());
	gBootThread.uSysCall = NO_SYSCALL;
	gBootThread.bFpuUsed = true; //Processor::Initialize() set the FPU up for it, and left TS clear.
	gAllThreads = &gBootThread;
	gCpus[0].pCurrent = &gBootThread;
	Bkl::Reacquire(1); //The thread that starts the kernel has the kernel lock.

	gCpus[0].pIdle = CreateThread("Idle", IdleThread, NULL, IDLE_STACK_SIZE);
	if(!gCpus[0].pIdle)
	{
	    bootStatusMsg(BMS_FAIL, "Not enough memory for the idle thread.");
		return false;
	}
	gCpus[0].pIdle->uState = THREAD_READY;
	gCpus[0].bOnline = true;
	gRunning = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Scheduler::PrepareCpu(uint uIndex, uint uApicId)
{
	if(uIndex < 1 || uIndex >= MAX_CPUS)
	{
		return 0;
	}
	PERCPU *pCpu = &gCpus[uIndex];
	if(!pCpu->pIdle) //Already there if an earlier CPU did not start.
	{
		THREAD *pThread = (THREAD *)calloc(1, sizeof(THREAD));
		byte *pStack = (byte *)malloc(CPU_STACK_SIZE);
		if(!pThread || !pStack)
		{
			if(pThread) free(pThread);
			if(pStack) free(pStack);
			return 0;
		}
		snprintf(pCpu->sIdleName, sizeof(pCpu->sIdleName), "Idle %u", uIndex);
		pThread->uId = gNextThreadId++;
		pThread->sName = pCpu->sIdleName;
		pThread->pStack = pStack;
		pThread->uStackSize = CPU_STACK_SIZE;
		pThread->uCr3 = PointerToPhysical(Paging_KernelSpace());
		pThread->uState = THREAD_RUNNING;
		pThread->uSysCall = NO_SYSCALL;
		pThread->bIdle = true;
		pThread->uCpu = uIndex;
		*(uint *)pStack = STACK_GUARD;
		AddToAll(pThread);
		pCpu->pIdle = pThread;
	}
	pCpu->uIndex = uIndex;
	pCpu->uApicId = uApicId;
	pCpu->pCurrent = pCpu->pIdle;
	return (uintptr_t)(pCpu->pIdle->pStack + pCpu->pIdle->uStackSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The new CPU becomes its idle thread, on the stack that PrepareCpu() gave it.
void Scheduler::RunCpu(void)
{
	PERCPU *pCpu = Cpu();
	pCpu->pIdle->uRunStartMicroseconds = GetMicroseconds();
	pCpu->uSliceStart = GetTickCount();
	pCpu->bOnline = true;
	IdleThread(NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Scheduler::CanWait(void)
{
	uintptr_t uFlags;
	__asm__ __volatile__ ("pushfq; popq %0" : "=r" (uFlags));
	PERCPU *pCpu = Cpu();
	return gRunning && (uFlags & 0x200) && pCpu->uInterruptDepth == 0
		&& pCpu->pCurrent != pCpu->pIdle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Wakes threads that were taken off a queue, from pThread on. Interrupts must be off.
static void MakeAllReady(THREAD *pThread)
{
	while(pThread)
	{
		THREAD *pNext = pThread->pNext;
		pThread->pWaitingOn = NULL;
		pThread->uWakeReason = WAKE_EVENT;
		MakeReady(pThread, true);
		pThread = pNext;
	}
}

//Takes a thread off the queue it waits on. Interrupts must be off.
static void Unwait(THREAD *pThread)
{
	WAITQUEUE *pQueue = pThread->pWaitingOn;
	if(!pQueue)
	{
		return;
	}
	Spin_Acquire(&pQueue->Lock);
	for(THREAD **ppLink = &pQueue->pFirst; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pThread)
		{
			*ppLink = pThread->pNext;
			break;
		}
	}
	Spin_Release(&pQueue->Lock);
	pThread->pWaitingOn = NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes sure that Tick() runs at this time, however few interrupts of the timer chip arrive. Interrupts must be off.
static void SetAlarm(uint uTime)
{
	if(!gAlarmSet || (int)(uTime - gAlarmTime) < 0)
	{
		gAlarmSet = true;
		gAlarmTime = uTime;
		Smp::SetAlarm(MicrosecondsUntil(uTime));
	}
}

uint Scheduler::Wait(WAITQUEUE *pQueue, uint uSeen, uint uTimeout, bool bInterruptible)
{
	if(!CanWait())
	{
		BSOD("A thread tried to wait where that is not possible.");
	}

	const uint uFlags = Irq_Save();
	THREAD *pThread = Current();

	Spin_Acquire(&pQueue->Lock);
	if(pQueue->uGeneration != uSeen)
	{
		Spin_Release(&pQueue->Lock);
		Irq_Restore(uFlags);
		return WAKE_EVENT;
	}
	if(uTimeout == 0)
	{
		Spin_Release(&pQueue->Lock);
		Irq_Restore(uFlags);
		return WAKE_TIMEOUT;
	}
	pThread->pNext = pQueue->pFirst;
	pQueue->pFirst = pThread;
	pThread->pWaitingOn = pQueue;
	Spin_Release(&pQueue->Lock);

	pThread->bTimed = (uTimeout != WAIT_FOREVER);
	pThread->uWakeTime = GetTickCount() + uTimeout;
	if(pThread->bTimed)
	{
		SetAlarm(pThread->uWakeTime);
	}
	pThread->bInterruptible = bInterruptible;
	pThread->uWakeReason = 0;
	pThread->uState = THREAD_BLOCKED;
	Schedule();

	const uint uReason = pThread->uWakeReason;
	Irq_Restore(uFlags);
	return uReason;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::WakeAddress(WAITQUEUE *pQueue, const struct _tag_Process *pProcess, uintptr_t uAddress)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pQueue->Lock);
	pQueue->uGeneration++;
	THREAD *pWoken = NULL;
	for(THREAD **ppLink = &pQueue->pFirst; *ppLink;)
	{
		THREAD *pThread = *ppLink;
		if(pThread->pProcess == pProcess && pThread->uWaitAddress == uAddress)
		{
			*ppLink = pThread->pNext;
			pThread->pNext = pWoken;
			pWoken = pThread;
		}
		else{
			ppLink = &pThread->pNext;
		}
	}
	Spin_Release(&pQueue->Lock);
	MakeAllReady(pWoken);
	Irq_Restore(uFlags);
}

void Scheduler::WakeAll(WAITQUEUE *pQueue)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pQueue->Lock);
	pQueue->uGeneration++;
	THREAD *pThread = pQueue->pFirst;
	pQueue->pFirst = NULL;
	Spin_Release(&pQueue->Lock);
	MakeAllReady(pThread);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Scheduler::Sleep(uint uMilliseconds, bool bInterruptible)
{
	const uint uStart = GetTickCount();
	while(GetTickCount() - uStart < uMilliseconds)
	{
		const uint uLeft = uMilliseconds - (GetTickCount() - uStart);
		if(Wait(&gSleepQueue, gSleepQueue.uGeneration, uLeft, bInterruptible) == WAKE_KILLED)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::Interrupt(THREAD *pThread)
{
	const uint uFlags = Irq_Save();
	if(gRunning && pThread && pThread->uState == THREAD_BLOCKED && pThread->bInterruptible)
	{
		Unwait(pThread);
		pThread->uWakeReason = WAKE_KILLED;
		MakeReady(pThread, true);
	}
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::Yield(void)
{
	Cpu()->bSwitchWanted = true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::ExitThread(void)
{
	Irq_Save();
	Current()->uState = THREAD_DEAD;
	Schedule();
	BSOD("A thread that ended was run again.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::FreeThread(THREAD *pThread)
{
	if(pThread->uState != THREAD_DEAD || pThread == Current() || !pThread->pStack)
	{
		BSOD("A thread was freed while it could still run.");
	}

	const uint uFlags = KLock_Acquire(&gAllLock);
	for(THREAD **ppLink = &gAllThreads; *ppLink; ppLink = &(*ppLink)->pNextOfAll)
	{
		if(*ppLink == pThread)
		{
			*ppLink = pThread->pNextOfAll;
			break;
		}
	}
	KLock_Release(&gAllLock, uFlags);

	free(pThread->pStack);
	free(pThread);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::DumpThreads(void)
{
	static const char *sStates[] = { "?", "ready", "running", "blocked", "dead" };
	const uint uFlags = Irq_Save();
	const uint uNow = GetTickCount();
	Serial->Log("Threads at %u ms, %u CPUs, current %s:", uNow, CpuCount(), Current()->sName);
	for(uint uCpu = 0; uCpu < MAX_CPUS; uCpu++)
	{
		if(gCpus[uCpu].bOnline)
		{
			Serial->Log("  CPU %u (APIC id %u): %u interrupts.", uCpu, gCpus[uCpu].uApicId, gCpus[uCpu].uInterruptTotal);
			char sVectors[200] = "";
			for(uint uVector = 0; uVector < 256; uVector++)
			{
				if(gCpus[uCpu].uVectors[uVector] && strlen(sVectors) < sizeof(sVectors) - 24)
				{
					char sOne[24];
					snprintf(sOne, sizeof(sOne), " %02X:%u", uVector, gCpus[uCpu].uVectors[uVector]);
					strcat(sVectors, sOne);
				}
			}
			Serial->Log("    vectors%s", sVectors);
		}
	}
	KLock_Dump();
	SysCall_DumpStats();
	for(THREAD *pThread = gAllThreads; pThread; pThread = pThread->pNextOfAll)
	{
		char sSysCall[16] = "-";
		if(pThread->uSysCall != NO_SYSCALL)
		{
			snprintf(sSysCall, sizeof(sSysCall), "%u", pThread->uSysCall);
		}
		char sWait[64] = "";
		if(pThread->uState == THREAD_BLOCKED)
		{
			snprintf(sWait, sizeof(sWait), ", on %p (generation %u)%s", pThread->pWaitingOn,
				pThread->pWaitingOn ? pThread->pWaitingOn->uGeneration : 0, pThread->bInterruptible ? ", CTRL+C ends it" : "");
			if(pThread->bTimed)
			{
				char sTime[24];
				snprintf(sTime, sizeof(sTime), ", %d ms left", (int)(pThread->uWakeTime - uNow));
				strcat(sWait, sTime);
			}
		}
		Serial->Log("  %u %s, process %u, %s on CPU %u, %u ms CPU, system call %s%s", pThread->uId, pThread->sName,
			pThread->pProcess ? pThread->pProcess->uId : 0, sStates[pThread->uState <= THREAD_DEAD ? pThread->uState : 0],
			pThread->uCpu, (uint)(pThread->uCpuMicroseconds / 1000), sSysCall, sWait);
	}
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The first FPU instruction since the thread started running. Brings back its state, which Schedule() saved when it
//	stopped running. Interrupts are off. The kernel does not use the FPU in interrupt handlers.
void Scheduler::HandleFpuTrap(void)
{
	__asm__ __volatile__ ("clts");
	THREAD *pThread = Current();
	if(pThread->bFpuUsed)
	{
		RestoreFpu(pThread);
	}
	else{
		__asm__ __volatile__ ("fninit");
		const uint uControl = 0x1F80u; //Like the FPU: nothing that goes wrong is an exception.
		__asm__ __volatile__ ("ldmxcsr %0" : : "m" (uControl));
		pThread->bFpuUsed = true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::EnterInterrupt(void)
{
	Cpu()->uInterruptDepth++;
}

void Scheduler::LeaveInterrupt(void)
{
	Cpu()->uInterruptDepth--;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Every millisecond, from the timer interrupt on the first CPU, and at each alarm: wakes the threads whose time is up. Only the first CPU
//	blocks threads and wakes them, so the other CPUs never change these.
void Scheduler::Tick(void)
{
	if(!gRunning)
	{
		return;
	}
	const uint uNow = GetTickCount();
	if((int)(uNow - gAlarmTime) >= 0)
	{
		gAlarmSet = false; //It was set before there was an APIC, or it is late.
	}
	bool bNext = false;
	uint uNext = 0;
	for(THREAD *pThread = gAllThreads; pThread; pThread = pThread->pNextOfAll)
	{
		if(pThread->uState != THREAD_BLOCKED || !pThread->bTimed)
		{
			continue;
		}
		if((int)(uNow - pThread->uWakeTime) >= 0)
		{
			Unwait(pThread);
			pThread->uWakeReason = WAKE_TIMEOUT;
			MakeReady(pThread, true);
		}
		else if(!bNext || (int)(pThread->uWakeTime - uNext) < 0)
		{
			bNext = true;
			uNext = pThread->uWakeTime;
		}
	}
	if(bNext)
	{
		SetAlarm(uNext);
	}

	//A process that used up its time makes way for the others, or for the kernel: it moves to an idle CPU, if there is
	//	one. That happens when the interrupt returns to it.
	PERCPU *pCpu = Cpu();
	if(pCpu->pCurrent->pProcess && uNow - pCpu->uSliceStart >= TIME_SLICE && (ProcessesWait() || FindIdleCpu(pCpu)))
	{
		pCpu->bSwitchWanted = true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The alarm can come a moment early, or after the longest time that it can wait. Then Tick() sets it again.
void Scheduler::AlarmRang(void)
{
	gAlarmSet = false;
	Tick();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Another CPU waits for a time, and asked the first one to set its timer. It has the kernel lock.
void Scheduler::SetAlarmTimer(void)
{
	if(gAlarmSet)
	{
		Smp::SetAlarm(MicrosecondsUntil(gAlarmTime));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//From the timer of another CPU.
void Scheduler::TickCpu(void)
{
	PERCPU *pCpu = Cpu();
	if(pCpu->pCurrent->pProcess && GetTickCount() - pCpu->uSliceStart >= TIME_SLICE && ProcessesWait())
	{
		pCpu->bSwitchWanted = true;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::Lock(MUTEX *pMutex)
{
	if(!CanWait())
	{
		return;
	}
	THREAD *pThread = Current();
	uint uSeen = pMutex->Queue.uGeneration;
	while(pMutex->pOwner && pMutex->pOwner != pThread)
	{
		(void)Wait(&pMutex->Queue, uSeen, WAIT_FOREVER, false);
		uSeen = pMutex->Queue.uGeneration;
	}
	pMutex->pOwner = pThread;
	pMutex->uDepth++;
}

void Scheduler::Abandon(MUTEX *pMutex)
{
	if(pMutex->pOwner == Current())
	{
		pMutex->uDepth = 1;
		Unlock(pMutex);
	}
}

void Scheduler::Unlock(MUTEX *pMutex)
{
	if(pMutex->pOwner == Current() && --pMutex->uDepth == 0)
	{
		pMutex->pOwner = NULL;
		WakeAll(&pMutex->Queue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Only on the way back to a process: from here on, the thread can continue on any CPU.
void Scheduler::ReturnToProcess(void)
{
	if(gRunning && Cpu()->bSwitchWanted)
	{
		const uint uFlags = Irq_Save();
		Schedule();
		Irq_Restore(uFlags);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Scheduler::PinToFirstCpu(void)
{
	if(!gRunning)
	{
		return; //Only the first CPU runs.
	}
	Current()->bPinned = true;
	if(GDT_CpuIndex() != 0)
	{
		if(Cpu()->uInterruptDepth)
		{
			BSOD("A BIOS call from an interrupt on a CPU that is not the first.");
		}
		//Pinned, so Schedule() puts it in the kernel queue, and this CPU runs something else.
		const uint uFlags = Irq_Save();
		Schedule();
		Irq_Restore(uFlags);
	}
}

void Scheduler::UnpinFromFirstCpu(void)
{
	if(gRunning)
	{
		Current()->bPinned = false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
